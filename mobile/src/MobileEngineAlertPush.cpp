// Roadmap 563, OksaSDR Alert when the app is closed: this device's rules at
// the sender (AlertPush, mobile/alertd) and its pushes back (PushNotes).
//
// Nothing goes to the sender until the operator chooses "Also when closed"
// in Setup › Alert, and turning it off takes everything of this device away
// from it.

#include "MobileEngine.h"

#include "AdifDxcc.h"
#include "AlertPush.h"
#include "DeskNotes.h"
#include "DeskWatch.h"
#include "PushNotes.h"
#include "core/AppSettings.h"
#include "core/CtyDatParser.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QLoggingCategory>
#include <QTimeZone>
#include <QUrlQuery>

#include <algorithm>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kClosedKey = QStringLiteral("MobileSpotAlertClosed");
constexpr int kSettleMs = 1500;
} // namespace

bool MobileEngine::alertClosedPossible() const
{
    return AlertPush::possible() || deskWatchPossible();
}

// Windows and Linux: this computer watches by itself with the app closed,
// without the sender.
bool MobileEngine::alertClosedHere() const
{
    return deskWatchPossible() && !AlertPush::possible();
}

bool MobileEngine::alertClosed() const
{
    return alertClosedPossible() && AppSettings::instance().value(kClosedKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setAlertClosed(bool on)
{
    AppSettings& settings = AppSettings::instance();
    settings.setValue(kClosedKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    settings.save();
    m_alertPushTimer.start(0);
}

void MobileEngine::setupAlertPush()
{
    // Notifications of the app's own work without the sender too.
    setPushHandlers({
        .address = [this](const QString& platform, const QString& token, const QString& why) {
            if (m_alertPush) {
                m_alertPush->setAddress(platform, token, why);
            }
        },
        .arrived = [this](const QString& title, const QString& body, const QUrl& link) { pushArrived(title, body, link); },
        .tapped = [this](const QUrl& link) {
            qCInfo(lcMobile) << "alert: a notification tapped";
            openLink(link);
        },
        .muted = [this](qint64 untilMs) {
            qCInfo(lcMobile) << "alerts: muted from a notification";
            muteAlertsUntil(untilMs);
        },
    });
    if (!alertClosedPossible()) {
        return;
    }
    if (!alertClosedHere()) {
        m_alertPush = new AlertPush(this);
        connect(m_alertPush, &AlertPush::stateChanged, this, &MobileEngine::alertStatusChanged);
        connect(m_alertPush, &AlertPush::addressWanted, this, [] { askPushAddress(); });
    }
    m_alertPushTimer.setSingleShot(true);
    connect(&m_alertPushTimer, &QTimer::timeout, this, &MobileEngine::updateAlertPush);
    const auto later = [this] { m_alertPushTimer.start(kSettleMs); };
    for (const auto change : {&MobileEngine::alertRulesChanged, &MobileEngine::spotAlertSettingsChanged, &MobileEngine::qsoLogChanged,
                              &MobileEngine::huntedParksChanged, &MobileEngine::callsignChanged}) {
        connect(this, change, this, later);
    }
    // To the front: the day's word that the device is still there. Away from
    // it: the last changes, at once.
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        m_alertPushTimer.start(state == Qt::ApplicationActive ? kSettleMs : 0);
    });
    later();
}

void MobileEngine::updateAlertPush()
{
    const bool wanted = spotAlertsActive() && alertClosed();
    // The countries worked only once the log is in memory: at the start it is
    // still being read, and every country would look needed until it is.
    if (wanted && logReading()
        && std::any_of(m_alertRules.begin(), m_alertRules.end(),
                       [](const SpotRule& r) { return r.on && r.what == SpotRule::What::Needed; })) {
        m_alertPushTimer.start(kSettleMs);
        return;
    }
    if (alertClosedHere()) {
        QJsonObject wishes;
        if (wanted) {
            wishes = alertPushBody();
            const SpotWatch::Feeds feeds = alertFeeds();
            wishes.insert(QStringLiteral("cluster"),
                          QJsonObject{{QStringLiteral("login"), feeds.login},
                                      {QStringLiteral("host"), feeds.host},
                                      {QStringLiteral("port"), feeds.port},
                                      {QStringLiteral("after"), QJsonArray::fromStringList(feeds.afterLogin)}});
        }
        deskWatchKeep(wishes);
        emit alertStatusChanged();
        return;
    }
    if (wanted) {
        m_alertPush->setBody(alertPushBody());
    }
    m_alertPush->setWanted(wanted);
}

// The rules that are on, and only what they need: the countries worked for a
// needed DXCC, the hunted parks' marks for a new park. The sender has no
// use for a callsign, so it gets none.
QJsonObject MobileEngine::alertPushBody()
{
    QList<SpotRule> rules;
    bool worked = false;
    bool parks = false;
    for (const SpotRule& r : m_alertRules) {
        if (!r.on || !spotRuleComplete(r)) {
            continue;
        }
        rules.append(r);
        // The sender does not know the radio: All goes to it by name (583).
        if (r.bands.isEmpty()) {
            rules.last().bands = spotRuleAllBands(m_alertReach);
        }
        worked = worked || r.what == SpotRule::What::Needed;
        parks = parks || r.what == SpotRule::What::NewPark;
    }
    const QVariantMap own = ownPlace();
    const QDateTime now = QDateTime::currentDateTime();
    QJsonObject body{
        {QStringLiteral("rules"), spotRulesToJson(rules)},
        {QStringLiteral("quiet"), QJsonObject{{QStringLiteral("on"), m_alertQuiet.on},
                                              {QStringLiteral("from"), m_alertQuiet.fromMinute},
                                              {QStringLiteral("to"), m_alertQuiet.toMinute}}},
        {QStringLiteral("zone"), QString::fromLatin1(QTimeZone::systemTimeZoneId())},
        {QStringLiteral("offset"), now.offsetFromUtc()},
        {QStringLiteral("place"), QJsonObject{{QStringLiteral("country"), own.value(QStringLiteral("prefix")).toString()},
                                              {QStringLiteral("continent"), own.value(QStringLiteral("continent")).toString()}}}};
    if (alertsMuted()) {
        body.insert(QStringLiteral("mutedUntil"), m_alertMutedUntilMs / 1000);
    }
    if ((worked || parks) && m_wkDirty) {
        rebuildWorked();
    }
    if (worked) {
        body.insert(QStringLiteral("worked"), workedByPrefix());
    }
    if (parks) {
        // In order, so that the same parks are the same text.
        QList<quint32> marks;
        for (const QString& ref : std::as_const(m_wkParks)) {
            marks.append(parkMark(ref));
        }
        std::sort(marks.begin(), marks.end());
        QByteArray bytes;
        bytes.reserve(marks.size() * 4);
        for (const quint32 m : std::as_const(marks)) {
            bytes.append(char(m >> 24)).append(char(m >> 16)).append(char(m >> 8)).append(char(m));
        }
        body.insert(QStringLiteral("parks"), QString::fromLatin1(bytes.toBase64()));
    }
    return body;
}

// The bands worked (or confirmed, by the New DXCC choice of the log) of each
// country under cty.dat's own prefix, which the sender's copy knows too.
QJsonObject MobileEngine::workedByPrefix() const
{
    const bool confirmed = newDxccConfirmed();
    const QSet<QString>& all = confirmed ? m_cfmDxcc : m_wkDxcc;
    QHash<QString, QStringList> bands;
    for (const QString& entry : confirmed ? m_cfmDxccBand : m_wkDxccBand) {
        const qsizetype cut = entry.indexOf(QLatin1Char('|'));
        bands[entry.left(cut)].append(entry.mid(cut + 1));
    }
    QJsonObject out;
    for (const AdifDxcc& known : kAdifDxcc) {
        // cty.dat's own areas inside a DXCC entity have a star: *IT9.
        for (const QString& prefix : {QString::fromLatin1(known.prefix), QLatin1Char('*') + QLatin1String(known.prefix)}) {
            const DxccEntity* e = m_cty ? m_cty->entityByPrefix(prefix) : nullptr;
            const QString key = dxccKey(e);
            if (key.isEmpty() || !all.contains(key)) {
                continue;
            }
            QStringList list = bands.value(key);
            list.sort();
            // As the sender's cty.dat reader spells it (3Y/B; the table has 3Y/b).
            out.insert(e->primaryPrefix, QJsonArray::fromStringList(list));
        }
    }
    return out;
}

// The app is in front: it shows the alert itself, unless its own watch was
// quicker.
void MobileEngine::pushArrived(const QString& title, const QString& body, const QUrl& link)
{
    const QUrlQuery q(link);
    // Decoded: CT8/DM9EE comes as CT8%2FDM9EE.
    const QString call = q.queryItemValue(QStringLiteral("call"), QUrl::FullyDecoded).toUpper();
    const double mhz = q.queryItemValue(QStringLiteral("freq")).toDouble();
    qCInfo(lcMobile).noquote() << "alert push:" << title;
    if (call.isEmpty() || mhz <= 0.0 || alertsMuted() || !spotAlertNews(call, mhz)) {
        return;
    }
    // "WWFF VKFF-1945. On your list, Australia" or "20m. A new DXCC: Bouvet";
    // a sender from before 2026-12-30 had the frequency first and ended with
    // ". Spotted by OH2BH."
    // Only the first ". " divides: St. Lucia is a country.
    const qsizetype cut = body.indexOf(QStringLiteral(". "));
    const QString first = cut < 0 ? body : body.left(cut);
    QString why = cut < 0 ? QString() : body.mid(cut + 2);
    QString by;
    if (const qsizetype at = why.lastIndexOf(QStringLiteral(". Spotted by ")); at >= 0) {
        by = why.mid(at + 13).chopped(1);
        why.truncate(at);
    }
    if (const qsizetype at = why.indexOf(QStringLiteral(". That is ")); at >= 0) {
        why.truncate(at);
    }
    WatchedSpot spot{.call = call, .mhz = mhz, .mode = q.queryItemValue(QStringLiteral("mode"), QUrl::FullyDecoded), .spotter = by};
    for (const QString& item : first.split(QStringLiteral(", "))) {
        if (item.startsWith(QLatin1String("WWFF ")) || item.startsWith(QLatin1String("POTA "))) {
            spot.park = item.mid(5);
        } else if (item.startsWith(QLatin1String("SOTA "))) {
            spot.summit = item.mid(5);
        }
    }
    raiseAlert(spot, why, -1);
}

// The one notification for an alert while the app is behind others: the
// sender's when it is at work, else the app's own.
void MobileEngine::notifyAlert(const QString& title, const QString& body, const QUrl& link)
{
    if (m_alertPush && m_alertPush->on()) {
        m_alertPush->ask([title, body, link](bool atWork) {
            if (!atWork) {
                postNotification(title, body, link);
            }
        });
        return;
    }
    postNotification(title, body, link);
}

QString MobileEngine::alertPushStatus() const
{
    if (alertClosedHere() && spotAlertsActive() && alertClosed()) {
        return tr("With the app closed: on, by this computer.");
    }
    if (!m_alertPush || !m_alertPush->wanted()) {
        return {};
    }
    switch (m_alertPush->state()) {
    case AlertPush::State::On:
        return tr("With the app closed: on.");
    case AlertPush::State::NoAddress:
#ifdef Q_OS_ANDROID
        return tr("With the app closed: not yet, Google gave no push address (%1). Trying again.")
            .arg(m_alertPush->addressError().isEmpty() ? tr("no answer: no network, or a VPN or an ad blocker keeps Google's push service away")
                                                       : m_alertPush->addressError().left(80));
#else
        return tr("With the app closed: not yet, Apple gave no push address%1. Are notifications allowed for OksaSDR? Trying again.")
            .arg(m_alertPush->addressError().isEmpty() ? QString() : QStringLiteral(" (%1)").arg(m_alertPush->addressError().left(80)));
#endif
    case AlertPush::State::NoSender:
        return tr("With the app closed: the sender does not answer, trying again.");
    case AlertPush::State::Refused:
        return tr("With the app closed: the sender refused the rules. Please send the log (Setup › App › Send to the developer).");
    case AlertPush::State::Asking:
    case AlertPush::State::Off:
        break;
    }
    return tr("With the app closed: starting…");
}

} // namespace AetherSDR::mobile
