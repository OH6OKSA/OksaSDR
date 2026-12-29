// A Bluetooth push-to-talk button as PTT (roadmap 567, Sloan Davis N3UPS's
// PTT-Z; BlePttButton reads it). Setup › Transmit › PTT button: Find takes
// the button pressed next, Forget lets it go. The press keys through setPtt
// as Space and the learned PTT key do, so the transmit lock, the link's
// transmit block and Tap on / off hold it the same way, and it transmits
// only as long as it is held: a release, a lost link, a layout being edited
// or the app leaving the front of a phone or tablet ends it.
//
// Two buttons can be kept (Sloan again: a PTT-Z and a hand microphone, one
// at a time): one is in use, a tap takes the other, and only the one in use
// is connected.
//
// Unlike a key it needs no window with the keyboard, so on a computer it
// keys while another program (a log) is in front.

#include "MobileEngine.h"

#include "BlePttButton.h"
#include "core/AppSettings.h"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QTimer>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kPttButtonKey = QStringLiteral("MobilePttButton");   // the one in use
const QString kPttButtonsKey = QStringLiteral("MobilePttButtons"); // the kept ones, a JSON list
constexpr int kPttButtonsKept = 2;

// What tells a kept button from another: the part before its name.
QString buttonId(const QString& kept)
{
    return kept.section(QLatin1Char('|'), 0, 0);
}

int placeOf(const QStringList& all, const QString& kept)
{
    for (int i = 0; i < all.size(); ++i) {
        if (buttonId(all.at(i)) == buttonId(kept)) {
            return i;
        }
    }
    return -1;
}

QStringList keptButtons()
{
    AppSettings& s = AppSettings::instance();
    QStringList all;
    const QJsonArray list = QJsonDocument::fromJson(s.value(kPttButtonsKey).toString().toUtf8()).array();
    for (const QJsonValue& v : list) {
        if (!v.toString().isEmpty() && placeOf(all, v.toString()) < 0) {
            all << v.toString();
        }
    }
    // One kept by a build that knew only one.
    const QString used = s.value(kPttButtonKey).toString();
    if (!used.isEmpty() && placeOf(all, used) < 0) {
        all.prepend(used);
    }
    return all;
}

void writeButtons(const QStringList& all, const QString& used)
{
    AppSettings& s = AppSettings::instance();
    if (all.isEmpty()) {
        s.remove(kPttButtonsKey);
    } else {
        s.setValue(kPttButtonsKey, QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(all)).toJson(QJsonDocument::Compact)));
    }
    if (used.isEmpty()) {
        s.remove(kPttButtonKey);
    } else {
        s.setValue(kPttButtonKey, used);
    }
    s.save();
}

// The kept ones for the page; two of the same make as "PTT-Z 1" and "PTT-Z 2".
QVariantList buttonRows()
{
    const QStringList all = keptButtons();
    const QString used = AppSettings::instance().value(kPttButtonKey).toString();
    QStringList names;
    for (const QString& kept : all) {
        names << kept.section(QLatin1Char('|'), 1);
    }
    QVariantList rows;
    for (int i = 0; i < all.size(); ++i) {
        const bool same = names.count(names.at(i)) > 1;
        rows.append(QVariantMap{{QStringLiteral("name"), same ? QStringLiteral("%1 %2").arg(names.at(i)).arg(i + 1) : names.at(i)},
                                {QStringLiteral("used"), !used.isEmpty() && buttonId(all.at(i)) == buttonId(used)}});
    }
    return rows;
}

// On a phone or tablet the app has to be in front; a desktop window need not.
bool frontNeeded()
{
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
    return true;
#else
    return false;
#endif
}

QString stateWord(BlePttButton::State state)
{
    switch (state) {
    case BlePttButton::State::None: return QStringLiteral("none");
    case BlePttButton::State::Asking: return QStringLiteral("asking");
    case BlePttButton::State::Searching: return QStringLiteral("searching");
    case BlePttButton::State::NotFound: return QStringLiteral("notFound");
    case BlePttButton::State::Connecting: return QStringLiteral("connecting");
    case BlePttButton::State::Waiting: return QStringLiteral("waiting");
    case BlePttButton::State::Connected: return QStringLiteral("connected");
    case BlePttButton::State::Denied: return QStringLiteral("denied");
    case BlePttButton::State::Off: return QStringLiteral("off");
    }
    return QStringLiteral("none");
}
} // namespace

bool MobileEngine::pttButtonAvailable() const
{
    return BlePttButton::available();
}

QVariantMap MobileEngine::pttButton() const
{
    if (!m_pttButton) {
        return {{QStringLiteral("state"), QStringLiteral("none")}, {QStringLiteral("name"), QString()},
                {QStringLiteral("battery"), -1}, {QStringLiteral("found"), false}, {QStringLiteral("pressed"), false},
                {QStringLiteral("note"), QString()}, {QStringLiteral("kept"), buttonRows()}};
    }
    return {{QStringLiteral("state"), stateWord(m_pttButton->state())},
            {QStringLiteral("name"), m_pttButton->name()},
            {QStringLiteral("battery"), m_pttButton->battery()},
            {QStringLiteral("found"), m_pttButton->found()},
            {QStringLiteral("pressed"), m_pttButton->pressed()},
            {QStringLiteral("note"), m_pttButtonNote},
            {QStringLiteral("kept"), buttonRows()}};
}

void MobileEngine::setupPttButton()
{
    if (!BlePttButton::available()) {
        return;
    }
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (!m_pttButton || !frontNeeded()) {
            return;
        }
        // Inactive is a system question or the app switcher over the app.
        if (state != Qt::ApplicationActive) {
            releasePttButton(QStringLiteral("app not in front"));
        }
        m_pttButton->setInFront(state == Qt::ApplicationActive || state == Qt::ApplicationInactive);
    });
    if (AppSettings::instance().value(kPttButtonKey).toString().isEmpty()) {
        return; // nothing of Bluetooth runs without a button
    }
    // After the first picture is up.
    QTimer::singleShot(1500, this, [this] { pttButtonObject(); });
}

BlePttButton* MobileEngine::pttButtonObject()
{
    if (m_pttButton) {
        return m_pttButton;
    }
    m_pttButton = new BlePttButton(this);
    connect(m_pttButton, &BlePttButton::changed, this, &MobileEngine::onPttButtonChanged);
    // One was found (a forgotten one is written in forgetPttButton).
    connect(m_pttButton, &BlePttButton::keptChanged, this, [this] {
        const QString kept = m_pttButton->kept();
        if (kept.isEmpty()) {
            return;
        }
        QStringList all = keptButtons();
        if (const int i = placeOf(all, kept); i >= 0) {
            all[i] = kept;
        } else {
            all << kept;
        }
        m_pttButtonBefore.clear();
        writeButtons(all, kept);
        emit pttButtonChanged();
    });
    connect(m_pttButton, &BlePttButton::pressedChanged, this, &MobileEngine::pttButtonPressed);
    connect(m_pttButton, &BlePttButton::lostWhilePressed, this, [this] {
        releasePttButton(QStringLiteral("link lost"));
        setLastError(tr("The PTT button's link was lost: the transmission ended."));
    });
    if (const QString kept = AppSettings::instance().value(kPttButtonKey).toString(); !kept.isEmpty()) {
        m_pttButton->setKept(kept);
    }
    return m_pttButton;
}

// The page follows the state; a search for another button that ended without
// one gives back the button that was in use.
void MobileEngine::onPttButtonChanged()
{
    const BlePttButton::State state = m_pttButton->state();
    const bool ended = state == BlePttButton::State::None || state == BlePttButton::State::NotFound
        || state == BlePttButton::State::Denied || state == BlePttButton::State::Off;
    if (!m_pttButtonBefore.isEmpty() && ended && !m_pttButton->found()) {
        const QString before = m_pttButtonBefore;
        m_pttButtonBefore.clear();
        if (state == BlePttButton::State::NotFound) {
            m_pttButtonNote = tr("No other button was found.");
            QTimer::singleShot(10000, this, [this] {
                m_pttButtonNote.clear();
                emit pttButtonChanged();
            });
        }
        // After the search has put itself away.
        QTimer::singleShot(0, this, [this, before] {
            if (!m_pttButton->found()) {
                m_pttButton->use(before);
            }
        });
        return;
    }
    emit pttButtonChanged();
}

// The first button, or a second one beside it.
void MobileEngine::findPttButton()
{
    if (!BlePttButton::available()) {
        return;
    }
    BlePttButton* button = pttButtonObject();
    const QStringList all = keptButtons();
    if (all.size() >= kPttButtonsKept) {
        return;
    }
    QStringList skip;
    for (const QString& kept : all) {
        skip << buttonId(kept);
    }
    const QString before = button->kept();
    m_pttButtonNote.clear();
    if (!before.isEmpty()) {
        releasePttButton(QStringLiteral("another button looked for"));
        button->use({});
    }
    m_pttButtonBefore = before;
    button->find(skip);
}

void MobileEngine::usePttButton(int index)
{
    const QStringList all = keptButtons();
    if (!BlePttButton::available() || index < 0 || index >= all.size()) {
        return;
    }
    BlePttButton* button = pttButtonObject();
    if (buttonId(button->kept()) == buttonId(all.at(index))) {
        return; // in use already
    }
    releasePttButton(QStringLiteral("another button into use"));
    qCInfo(lcMobile).noquote() << "PTT button: into use," << all.at(index).section(QLatin1Char('|'), 1);
    m_pttButtonBefore.clear();
    writeButtons(all, all.at(index));
    button->use(all.at(index));
    emit pttButtonChanged();
}

void MobileEngine::cancelPttButton()
{
    if (m_pttButton) {
        m_pttButton->cancelFind();
    }
}

void MobileEngine::forgetPttButton()
{
    if (m_pttButton) {
        releasePttButton(QStringLiteral("button forgotten"));
        QStringList all = keptButtons();
        if (const int i = placeOf(all, m_pttButton->kept()); i >= 0) {
            all.removeAt(i);
        }
        // The other one, when there is one, is in use from now on.
        const QString next = all.value(0);
        writeButtons(all, next);
        m_pttButton->forget();
        if (!next.isEmpty()) {
            m_pttButton->use(next);
        }
        emit pttButtonChanged();
    }
}

void MobileEngine::releasePttButton(const QString& why)
{
    if (!m_pttButtonHeld) {
        return;
    }
    m_pttButtonHeld = false;
    qCInfo(lcMobile).noquote() << "PTT button: up," << why;
    if (!pttToggle() || cwMode()) {
        setPtt(false, QStringLiteral("PTT button: ") + why);
    }
}

void MobileEngine::pttButtonPressed(bool pressed)
{
    emit pttButtonChanged();
    if (!pressed) {
        releasePttButton(QStringLiteral("released"));
        return;
    }
    if (m_layoutEditing || (frontNeeded() && qGuiApp->applicationState() != Qt::ApplicationActive)) {
        qCInfo(lcMobile) << "PTT button: down, ignored" << (m_layoutEditing ? "(layout editing)" : "(app not in front)");
        return;
    }
    qCInfo(lcMobile).noquote() << "PTT button: down," << m_pttButton->name();
    m_pttButtonHeld = true;
    if (pttToggle() && !cwMode()) {
        togglePtt();
    } else {
        setPtt(true, QStringLiteral("PTT button"));
    }
}

} // namespace AetherSDR::mobile
