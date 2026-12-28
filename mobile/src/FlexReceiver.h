#pragma once

#include "core/PcmFrame.h"

#include <QElapsedTimer>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector>

#include <functional>

class QThread;

namespace AetherSDR {
class PanadapterStream;
class RadioConnection;
class SmartLinkClient;
class WanConnection;
struct ParsedMessage;
struct WanRadioInfo;
struct SpectrumDecodeScale;
}

namespace AetherSDR::mobile {

// Roadmap 413 (d): another FlexRadio of the operator's own as a receive
// antenna of a slice, the way a KiwiSDR is one (roadmap 50, KiwiSdrClient).
// It is a client of that radio with one panadapter and one slice, asks for the
// receive audio and the display only, and follows the slice it serves.
//
// It CANNOT transmit: it is no RadioModel, which opens a transmit audio stream
// and a CW stream at every radio it joins. Every command goes through send(),
// which lets through only the few this receiver needs (ReceiveOnlyCommands.h); its slice has the
// radio's transmit taken off.
class FlexReceiver : public QObject {
    Q_OBJECT

public:
    enum class State { Off, Connecting, Receiving, Failed };
    Q_ENUM(State)

    // What the served slice and its panadapter show now.
    struct Follow {
        double mhz{0.0};
        QString mode;
        int filterLow{0};
        int filterHigh{0};
        double centerMhz{0.0};
        double bandwidthMhz{0.0};
        bool operator==(const Follow&) const = default;
    };

    explicit FlexReceiver(QObject* parent = nullptr);
    ~FlexReceiver() override;

    void open(const QString& address, bool compressed);
    // Over SmartLink, by the server the app is signed in to.
    void openRemote(SmartLinkClient* server, const WanRadioInfo& radio);
    void close();
    void follow(const Follow& now);
    // The app is in the background: nobody sees the display, and the radio is
    // asked for the slowest spectrum and waterfall (as roadmap 538).
    void setAway(bool away);
    State state() const { return m_state; }

signals:
    void stateChanged(AetherSDR::mobile::FlexReceiver::State state, const QString& detail);
    void pcm(const AetherSDR::PcmFrame& frame);
    void spectrum(const QVector<float>& binsDbm);
    void waterfallRow(const QVector<float>& bins, double lowMhz, double highMhz);
    void meterDbm(double dbm);

private:
    using Reply = std::function<void(int code, const QString& body)>;
    void send(const QString& command, Reply reply = {});
    void startStream();
    void joined();
    void registerStation();
    void gather();
    void settle(bool mayMakePan);
    void makePan();
    void makeSlice();
    void listen();
    void apply(bool all);
    void sendRates(bool slow);
    void fail(const QString& why);
    void linkFailed(const QString& systemWords);
    void onStatus(const QString& object, const QMap<QString, QString>& kvs);
    void onMessage(const ParsedMessage& msg);
    void onSpeaker(const PcmFrame& frame);
    void onMeters(const QVector<quint16>& ids, const QVector<qint16>& values);

    RadioConnection* m_connection{nullptr};
    WanConnection* m_wan{nullptr};
    PanadapterStream* m_stream{nullptr};
    QThread* m_connectionThread{nullptr};
    QThread* m_streamThread{nullptr};
    QHash<quint32, Reply> m_replies;
    quint32 m_seq{0};
    State m_state{State::Off};
    bool m_compressed{true};
    QMap<quint32, quint32> m_ownPans;   // panadapter and its waterfall
    QMap<int, quint32> m_ownSlices;     // slice and its panadapter
    quint32 m_panId{0};
    quint32 m_waterfallId{0};
    int m_slice{-1};
    int m_levelMeter{-1};
    bool m_away{false};
    bool m_slowed{false};       // the radio was asked for the slowest
    int m_bandRate{0};          // the band's own waterfall rate
    Follow m_want;
    Follow m_sent;
    QTimer m_followTimer;   // a turn of the dial is many changes: one command at a time
    QTimer m_joinTimer;
    QTimer m_pingTimer;
    QElapsedTimer m_alive;      // since the radio last answered
    QElapsedTimer m_pinged;     // since it was last asked
    PcmProducer m_pcm;
};

} // namespace AetherSDR::mobile
