// The antenna rotators in the engine (roadmap 184): up to four set up in
// Radio Setup › Amp › Rotator, one of them chosen (Rotator.h turns it), and
// the offer to turn it after a spot is tapped. Nothing here turns an antenna:
// that is always the operator's press on a button that says where to
// (RotatorPanel, RotatorOffer, SpotBox).

#include "MobileEngine.h"
#include "Rotator.h"

#include "core/AppSettings.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QTimer>

#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kRotatorsKey = QStringLiteral("MobileRotators");
const QString kRotatorNowKey = QStringLiteral("MobileRotatorNow");
constexpr int kMaxRotators = 4;
constexpr int kOfferMs = 30000;
// Nearer than this the antenna already points there.
constexpr double kNearEnough = 10.0;
const QStringList kKinds{QStringLiteral("web"), QStringLiteral("pst"), QStringLiteral("hamlib"), QStringLiteral("greenheron")};
} // namespace

void MobileEngine::setupRotator()
{
    if (m_first) {   // one for both radios (413 a)
        connect(m_first, &MobileEngine::rotatorChanged, this, &MobileEngine::rotatorChanged);
        connect(m_first, &MobileEngine::rotatorsChanged, this, &MobileEngine::rotatorsChanged);
        connect(m_first, &MobileEngine::rotatorsChanged, this, &MobileEngine::meterSelectionChanged);
        connect(m_first, &MobileEngine::rotatorOfferChanged, this, &MobileEngine::rotatorOfferChanged);
        return;
    }
    m_rotator = new Rotator(this);
    connect(m_rotator, &Rotator::changed, this, [this] {
        emit rotatorChanged();
        if (!m_connected && !m_rotator->turning()) {
            readRotator();   // the turn that kept it read is over
        }
    });
    m_rotatorOfferTimer = new QTimer(this);
    m_rotatorOfferTimer->setSingleShot(true);
    m_rotatorOfferTimer->setInterval(kOfferMs);
    connect(m_rotatorOfferTimer, &QTimer::timeout, this, &MobileEngine::forgetRotatorOffer);
    const QJsonArray saved = QJsonDocument::fromJson(AppSettings::instance().value(kRotatorsKey).toString().toUtf8()).array();
    for (const QJsonValue& v : saved) {
        const QJsonObject o = v.toObject();
        if (kKinds.contains(o.value(QStringLiteral("kind")).toString()) && m_rotators.size() < kMaxRotators) {
            m_rotators.append(o.toVariantMap());
        }
    }
    m_rotatorNow = qBound(0, AppSettings::instance().value(kRotatorNowKey, 0).toInt(), qMax(0, int(m_rotators.size()) - 1));
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &MobileEngine::readRotator);
    connect(this, &MobileEngine::connectionStateChanged, this, &MobileEngine::readRotator);
    readRotator();
    openRotator();
}

// Read only with a radio connected and the app on screen (behind other apps
// on a phone or a tablet nothing is read), but never let go in the middle of
// a turn because the radio's connection broke: STOP must stay in reach when
// the radio comes back.
void MobileEngine::readRotator()
{
    const Qt::ApplicationState state = QGuiApplication::applicationState();
    const bool onScreen = state != Qt::ApplicationSuspended && state != Qt::ApplicationHidden;
    m_rotator->setActive(onScreen && (m_connected || m_rotator->turning()));
}

void MobileEngine::openRotator()
{
    const QVariantMap r = m_rotators.value(m_rotatorNow).toMap();
    m_rotator->setSetup({r.value(QStringLiteral("kind")).toString(), r.value(QStringLiteral("name")).toString(),
                         r.value(QStringLiteral("address")).toString(), r.value(QStringLiteral("device")).toString()});
    emit rotatorsChanged();
    // The heading comes to the meters' choices with the first rotator and
    // leaves with the last one.
    emit meterSelectionChanged();
}

void MobileEngine::saveRotators()
{
    AppSettings::instance().setValue(kRotatorsKey, QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(m_rotators)).toJson(QJsonDocument::Compact)));
    AppSettings::instance().setValue(kRotatorNowKey, m_rotatorNow);
    AppSettings::instance().save();
}

QVariantMap MobileEngine::rotator() const
{
    if (m_first) {
        return m_first->rotator();
    }
    return m_rotator ? m_rotator->state() : QVariantMap{{QStringLiteral("set"), false}};
}

QVariantList MobileEngine::rotators() const
{
    return m_first ? m_first->rotators() : m_rotators;
}

int MobileEngine::rotatorNow() const
{
    return m_first ? m_first->rotatorNow() : m_rotatorNow;
}

QVariantMap MobileEngine::rotatorOffer() const
{
    return m_first ? m_first->rotatorOffer() : m_rotatorOffer;
}

QVariantMap MobileEngine::rotatorStation() const
{
    return m_first ? m_first->rotatorStation() : m_rotatorStation;
}

// index = the number of rotators: a new one.
void MobileEngine::setRotator(int index, const QVariantMap& changes)
{
    if (m_first) {
        m_first->setRotator(index, changes);
        return;
    }
    if (index < 0 || index > m_rotators.size() || index >= kMaxRotators) {
        return;
    }
    QVariantMap r = m_rotators.value(index).toMap();
    if (index == m_rotators.size()) {
        r = {{QStringLiteral("kind"), kKinds.constFirst()}, {QStringLiteral("name"), tr("Rotator %1").arg(index + 1)},
             {QStringLiteral("address"), QString()}, {QStringLiteral("device"), QString()}};
        m_rotators.append(r);
        m_rotatorNow = index;
    }
    for (auto it = changes.cbegin(); it != changes.cend(); ++it) {
        if (r.contains(it.key())) {
            r[it.key()] = it.value().toString().trimmed().left(200);
        }
    }
    if (!kKinds.contains(r.value(QStringLiteral("kind")).toString())) {
        return;
    }
    m_rotators[index] = r;
    saveRotators();
    openRotator();
}

void MobileEngine::setRotatorFavourites(int index, const QVariantList& favourites)
{
    if (m_first) {
        m_first->setRotatorFavourites(index, favourites);
        return;
    }
    if (index < 0 || index >= m_rotators.size()) {
        return;
    }
    QVariantList kept;
    for (const QVariant& v : favourites) {
        const QVariantMap f = v.toMap();
        const QString name = f.value(QStringLiteral("name")).toString().trimmed().left(14);
        const int az = f.value(QStringLiteral("az"), -1).toInt();
        if (!name.isEmpty() && az >= 0 && az < 360 && kept.size() < 8) {
            kept.append(QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("az"), az}});
        }
    }
    QVariantMap r = m_rotators.at(index).toMap();
    r[QStringLiteral("favourites")] = kept;
    m_rotators[index] = r;
    saveRotators();
    emit rotatorsChanged();   // the link stays as it is: it may be turning
}

void MobileEngine::removeRotator(int index)
{
    if (m_first) {
        m_first->removeRotator(index);
        return;
    }
    if (index < 0 || index >= m_rotators.size()) {
        return;
    }
    m_rotators.removeAt(index);
    m_rotatorNow = qBound(0, m_rotatorNow > index ? m_rotatorNow - 1 : m_rotatorNow, qMax(0, int(m_rotators.size()) - 1));
    saveRotators();
    openRotator();
    forgetRotatorOffer();
}

void MobileEngine::chooseRotator(int index)
{
    if (m_first) {
        m_first->chooseRotator(index);
        return;
    }
    if (index < 0 || index >= m_rotators.size() || index == m_rotatorNow) {
        return;
    }
    // One that is turning on our renewals stops as its link closes.
    m_rotatorNow = index;
    saveRotators();
    openRotator();
}

bool MobileEngine::turnRotator(double azimuth)
{
    if (m_first) {
        return m_first->turnRotator(azimuth);
    }
    const bool taken = m_rotator && m_rotator->turnTo(azimuth);
    if (taken) {
        forgetRotatorOffer();
    }
    return taken;
}

void MobileEngine::stopRotator()
{
    if (m_first) {
        m_first->stopRotator();
        return;
    }
    if (m_rotator) {
        m_rotator->stop();
    }
}

// After a tap on a spot: only an offer, for a while, and only where turning
// would change something.
void MobileEngine::offerRotator(const QString& call)
{
    if (m_first) {
        m_first->offerRotator(call);
        return;
    }
    const QVariantMap now = rotator();
    const int bearing = bearingToCall(call);
    if (bearing < 0 || !now.value(QStringLiteral("known")).toBool() || now.value(QStringLiteral("link")).toString() != QLatin1String("on")) {
        forgetRotatorOffer();
        return;
    }
    m_rotatorStation = {{QStringLiteral("call"), call.trimmed().toUpper()}, {QStringLiteral("short"), bearing},
                        {QStringLiteral("long"), (bearing + 180) % 360}};
    const double off = std::fabs(std::remainder(now.value(QStringLiteral("heading")).toDouble() - bearing, 360.0));
    m_rotatorOffer = off > kNearEnough ? m_rotatorStation : QVariantMap();
    if (!m_rotatorOffer.isEmpty()) {
        m_rotatorOfferTimer->start();
    }
    emit rotatorOfferChanged();
}

void MobileEngine::forgetRotatorOffer()
{
    if (m_first) {
        m_first->forgetRotatorOffer();
        return;
    }
    m_rotatorOfferTimer->stop();
    if (!m_rotatorOffer.isEmpty()) {
        m_rotatorOffer.clear();
        emit rotatorOfferChanged();
    }
}

} // namespace AetherSDR::mobile
