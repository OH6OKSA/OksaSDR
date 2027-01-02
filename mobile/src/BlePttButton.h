#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#ifdef HAVE_BLE_PTT
#include <QBluetoothDeviceInfo>
#include <QElapsedTimer>
#include <QHash>
#include <QTimer>

#include <functional>

QT_BEGIN_NAMESPACE
class QBluetoothDeviceDiscoveryAgent;
class QLowEnergyController;
class QLowEnergyService;
QT_END_NAMESPACE
#endif

namespace AetherSDR::mobile {

// A Bluetooth push-to-talk button that is not a keyboard (roadmap 567, Sloan
// Davis N3UPS's PTT-Z): a Bluetooth LE device with the service 0xFFE0, whose
// characteristic 0xFFE1 notifies 0x01 at the press and 0x00 at the release.
// The same goes for Focket PTT-Z01 and PRYME BT-PTT-Z. Qt Bluetooth on every
// platform; without it in the build, available() is false.
//
// Nothing runs until a button is looked for or has been found: no search,
// no Bluetooth permission question, no timer.
class BlePttButton : public QObject {
    Q_OBJECT
public:
    enum class State {
        None,       // no button
        Asking,     // the system asks for the Bluetooth permission
        Searching,  // find(): the next button pressed becomes PTT
        NotFound,   // the search ended without one
        Connecting, // a found button, its link being made
        Waiting,    // a found button, out of reach or asleep: tried again
        Connected,
        Denied,     // the Bluetooth permission was refused
        Off,        // Bluetooth is off, or there is none
    };
    Q_ENUM(State)

    explicit BlePttButton(QObject* parent = nullptr);
    ~BlePttButton() override;

    static bool available();

    // The button kept from the last time ("ADDRESS|NAME" or "{UUID}|NAME" on
    // Apple's systems, which give no address); empty is none.
    void setKept(const QString& kept);
    QString kept() const { return m_kept; }
    QString name() const { return m_name; }

    State state() const { return m_state; }
    bool found() const { return !m_kept.isEmpty(); }
    int battery() const { return m_battery; } // percent, -1 not told
    bool pressed() const { return m_pressed; }

    // Another kept button into use (or none, empty): the present one's link
    // is let go, nothing of it is forgotten by whoever keeps the two.
    void use(const QString& kept);
    // Looks for a button for 45 s: whatever device of the kind is near is
    // connected, and the one that is pressed is kept. The ones in skip
    // (identifiers, as a kept one begins) are kept already.
    void find(const QStringList& skip = {});
    void cancelFind();
    void forget();
    // The app in front or not: a lost button is looked for only in front.
    void setInFront(bool inFront);

    // A notification's bytes: 1 pressed, 0 let go, -1 something else.
    static int pressOf(const QByteArray& value);

signals:
    void changed();
    void keptChanged();
    void pressedChanged(bool pressed);
    // The link ended while the button was held.
    void lostWhilePressed();

private:
    void setState(State state);
    void setPressed(bool pressed);
#ifdef HAVE_BLE_PTT
    void withPermission(const std::function<void()>& then);
    void startSearch();
    void stopSearch();
    void endFind(State state);
    void onDevice(const QBluetoothDeviceInfo& info);
    void nextCandidate();
    void connectTo(const QBluetoothDeviceInfo& info);
    void connectKept();
    void onServices();
    bool listenToOthers();
    void onSubscribed();
    void onValue(const QByteArray& value);
    void onLinkEnded(const QString& why);
    void dropLink();
    void keep();
    void retryLater();
    bool looksLikeButton(const QBluetoothDeviceInfo& info) const;

    QBluetoothDeviceDiscoveryAgent* m_agent{nullptr};
    QLowEnergyController* m_link{nullptr};
    QLowEnergyService* m_service{nullptr};
    QLowEnergyService* m_batteryService{nullptr};
    QHash<QString, int> m_tried; // links tried in this search, by device
    QStringList m_skip;          // kept already, not looked for
    QBluetoothDeviceInfo m_current;
    QElapsedTimer m_sinceKept;
    bool m_subscribed{false};
    bool m_ignoreUntilUp{false}; // the press that found the button
    bool m_listeningOn{false};   // a lone candidate, past its own time
    int m_otherValues{0};        // not presses, written down since the link
    QTimer m_findTimer;      // the whole search
    QTimer m_candidateTimer; // one candidate without a press
    QTimer m_retryTimer;     // a kept button out of reach
    QTimer m_linkTimer;      // a kept button's link that does not come up
    int m_retries{0};
#endif
    bool m_finding{false};
    bool m_inFront{true};
    bool m_pressed{false};
    int m_battery{-1};
    State m_state{State::None};
    QString m_kept;
    QString m_name;
};

} // namespace AetherSDR::mobile
