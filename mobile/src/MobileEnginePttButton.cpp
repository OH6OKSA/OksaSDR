// A Bluetooth push-to-talk button as PTT (roadmap 567, Sloan Davis N3UPS's
// PTT-Z; BlePttButton reads it). Setup › Transmit › PTT button: Find takes
// the button pressed next, Forget lets it go. The press keys through setPtt
// as Space and the learned PTT key do, so the transmit lock, the link's
// transmit block and Tap on / off hold it the same way, and it transmits
// only as long as it is held: a release, a lost link, a layout being edited
// or the app leaving the front of a phone or tablet ends it.
//
// Unlike a key it needs no window with the keyboard, so on a computer it
// keys while another program (a log) is in front.

#include "MobileEngine.h"

#include "BlePttButton.h"
#include "core/AppSettings.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QTimer>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kPttButtonKey = QStringLiteral("MobilePttButton");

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
                {QStringLiteral("battery"), -1}, {QStringLiteral("found"), false}, {QStringLiteral("pressed"), false}};
    }
    return {{QStringLiteral("state"), stateWord(m_pttButton->state())},
            {QStringLiteral("name"), m_pttButton->name()},
            {QStringLiteral("battery"), m_pttButton->battery()},
            {QStringLiteral("found"), m_pttButton->found()},
            {QStringLiteral("pressed"), m_pttButton->pressed()}};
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
    connect(m_pttButton, &BlePttButton::changed, this, &MobileEngine::pttButtonChanged);
    connect(m_pttButton, &BlePttButton::keptChanged, this, [this] {
        if (m_pttButton->kept().isEmpty()) {
            AppSettings::instance().remove(kPttButtonKey);
        } else {
            AppSettings::instance().setValue(kPttButtonKey, m_pttButton->kept());
        }
        AppSettings::instance().save();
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

void MobileEngine::findPttButton()
{
    if (BlePttButton::available()) {
        pttButtonObject()->find();
    }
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
        m_pttButton->forget();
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
