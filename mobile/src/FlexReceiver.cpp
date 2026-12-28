#include "FlexReceiver.h"

#include "ReceiveOnlyCommands.h"

#include "core/SpectrumDecodeScale.h"
#include "core/backends/flex/PanadapterStream.h"
#include "core/backends/flex/RadioConnection.h"
#include "core/backends/flex/SmartLinkClient.h"
#include "core/backends/flex/WanConnection.h"

#include <QHostAddress>
#include <QLoggingCategory>
#include <QPointer>
#include <QThread>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr int kAwayFps = 1;        // the display while nobody sees it
constexpr int kAwayRate = 1;
constexpr int kUsualFps = 25;
constexpr int kUsualRate = 80;
constexpr int kJoinMs = 12000;     // the radio did not answer: said in words
constexpr int kRemoteJoinMs = 25000;
constexpr quint16 kWanUdpPort = 4993;
constexpr int kPingMs = 5000;
constexpr int kSilentMs = 25000;   // nothing answered: the link is gone, though no one closed it
constexpr int kFollowMs = 60;
constexpr int kSettleMs = 800;     // the radio's word of what this station has
constexpr int kXPixels = 1024;
constexpr int kYPixels = 700;

QString hexId(quint32 id)
{
    return QStringLiteral("0x%1").arg(id, 8, 16, QLatin1Char('0')).toUpper().replace(QLatin1String("0X"), QLatin1String("0x"));
}

quint32 idOf(const QString& text)
{
    bool ok = false;
    const quint32 id = text.trimmed().toUInt(&ok, 0);
    return ok ? id : text.trimmed().toUInt(nullptr, 16);
}

QString mhzText(double mhz)
{
    return QString::number(mhz, 'f', 6);
}
} // namespace

FlexReceiver::FlexReceiver(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<AetherSDR::PcmFrame>();
    m_followTimer.setSingleShot(true);
    m_followTimer.setInterval(kFollowMs);
    connect(&m_followTimer, &QTimer::timeout, this, [this] { apply(false); });
    m_joinTimer.setSingleShot(true);
    m_joinTimer.setInterval(kJoinMs);
    connect(&m_joinTimer, &QTimer::timeout, this, [this] { fail(tr("The radio did not answer.")); });
    connect(&m_pingTimer, &QTimer::timeout, this, [this] {
        // The device slept meanwhile: the radio had no chance to answer.
        if (m_pinged.isValid() && m_pinged.elapsed() > 3 * kPingMs) {
            m_alive.start();
        }
        m_pinged.start();
        if (m_alive.elapsed() > kSilentMs) {
            fail(tr("The connection to the radio ended."));
            return;
        }
        if (m_connection) {
            send(QStringLiteral("ping"));
        }
    });
}

FlexReceiver::~FlexReceiver()
{
    close();
}

void FlexReceiver::open(const QString& address, bool compressed)
{
    close();
    m_compressed = compressed;
    m_state = State::Connecting;
    // As FlexBackend: each on its own thread, the stream first.
    startStream();
    m_connectionThread = new QThread(this);
    m_connectionThread->setObjectName(QStringLiteral("FlexReceiver"));
    m_connection = new RadioConnection;
    m_connection->moveToThread(m_connectionThread);
    connect(m_connectionThread, &QThread::started, m_connection, &RadioConnection::init);
    m_connectionThread->start();

    connect(m_connection, &RadioConnection::connected, this, &FlexReceiver::joined);
    connect(m_connection, &RadioConnection::disconnected, this, [this] {
        if (m_state != State::Off && m_state != State::Failed) {
            fail(tr("The connection to the radio ended."));
        }
    });
    connect(m_connection, &RadioConnection::errorOccurred, this, &FlexReceiver::linkFailed);
    connect(m_connection, &RadioConnection::commandResponse, this, [this](quint32 seq, int code, const QString& body) {
        if (const Reply reply = m_replies.take(seq)) {
            reply(code, body);
        }
    });
    connect(m_connection, &RadioConnection::statusReceived, this, &FlexReceiver::onStatus);
    connect(m_connection, &RadioConnection::messageReceived, this, &FlexReceiver::onMessage);
    connect(m_connection, &RadioConnection::pingRttMeasured, this, [this] { m_alive.start(); });

    m_joinTimer.start(kJoinMs);
    emit stateChanged(m_state, {});
    const QHostAddress host(address);
    QMetaObject::invokeMethod(m_connection, [c = m_connection, host] { c->connectToHost(host); });
}

void FlexReceiver::openRemote(SmartLinkClient* server, const WanRadioInfo& radio)
{
    close();
    m_compressed = true;
    m_state = State::Connecting;
    m_joinTimer.start(kRemoteJoinMs);
    emit stateChanged(m_state, {});
    startStream();
    // The stream's port first: SmartLink hands it to the radio.
    const QHostAddress ip(radio.publicIp);
    const quint16 udpPort = radio.publicUdpPort > 0 ? static_cast<quint16>(radio.publicUdpPort) : kWanUdpPort;
    const auto bind = [this, udpPort](const QHostAddress& to) {
        bool ok = false;
        QMetaObject::invokeMethod(m_stream, [this, &ok, to, udpPort] { ok = m_stream->startWan(to, udpPort); },
                                  Qt::BlockingQueuedConnection);
        return ok;
    };
    if (!bind(ip)) {
        fail(tr("No way for the radio's audio to this device."));
        return;
    }
    m_wan = new WanConnection(this);
    connect(m_wan, &WanConnection::connected, this, [this, bind, ip] {
        const QHostAddress to = PanadapterStream::wanUdpTarget(ip, m_wan->radioAddress());
        if (to != ip) {
            bind(to);
        }
        joined();
    });
    connect(m_wan, &WanConnection::disconnected, this, [this] { fail(tr("The connection to the radio ended.")); });
    connect(m_wan, &WanConnection::errorOccurred, this, &FlexReceiver::linkFailed);
    // Whether to trust a changed certificate is asked on the start page only.
    connect(m_wan, &WanConnection::certFingerprintMismatch, this, [this] {
        m_wan->rejectPresentedCert();
        fail(tr("The radio's certificate has changed: connect to it once from the start page."));
    });
    connect(m_wan, &WanConnection::statusReceived, this, &FlexReceiver::onStatus);
    connect(m_wan, &WanConnection::messageReceived, this, &FlexReceiver::onMessage);
    connect(m_wan, &WanConnection::pingRttMeasured, this, [this] { m_alive.start(); });
    connect(server, &SmartLinkClient::connectReady, m_wan,
            [w = m_wan, radio](const QString& handle, const QString& serial) {
        if (serial == radio.serial && !w->isConnected() && w->isSocketIdle()) {
            w->connectToRadio(radio.publicIp, static_cast<quint16>(radio.publicTlsPort), handle);
        }
    });
    server->requestConnect(radio.serial, m_stream->localPort());
}

void FlexReceiver::onMessage(const ParsedMessage& msg)
{
    // "S<handle>|meter 7.src=SLC#7.num=0#7.nam=LEVEL#...": this slice's
    // signal level.
    const qsizetype at = msg.raw.indexOf(QLatin1String("|meter "));
    if (at < 0 || m_slice < 0) {
        return;
    }
    QHash<QString, QHash<QString, QString>> meters;
    for (const QString& part : msg.raw.mid(at + 7).split(QLatin1Char('#'), Qt::SkipEmptyParts)) {
        const qsizetype dot = part.indexOf(QLatin1Char('.'));
        const qsizetype eq = part.indexOf(QLatin1Char('='));
        if (dot > 0 && eq > dot) {
            meters[part.left(dot)].insert(part.mid(dot + 1, eq - dot - 1), part.mid(eq + 1));
        }
    }
    for (auto it = meters.cbegin(); it != meters.cend(); ++it) {
        if (it->value(QStringLiteral("src")) == QLatin1String("SLC") && it->value(QStringLiteral("nam")) == QLatin1String("LEVEL")
            && it->value(QStringLiteral("num")).toInt() == m_slice) {
            m_levelMeter = it.key().toInt();
        }
    }
}

void FlexReceiver::startStream()
{
    m_pcm.start(PcmPurpose::Auxiliary);
    m_streamThread = new QThread(this);
    m_streamThread->setObjectName(QStringLiteral("FlexReceiverStream"));
    m_stream = new PanadapterStream;
    m_stream->moveToThread(m_streamThread);
    connect(m_streamThread, &QThread::started, m_stream, &PanadapterStream::init);
    m_streamThread->start();
    connect(m_stream, &PanadapterStream::pcmFrameReady, this, &FlexReceiver::onSpeaker);
    connect(m_stream, &PanadapterStream::meterDataReady, this, &FlexReceiver::onMeters);
    connect(m_stream, &PanadapterStream::spectrumReady, this,
            [this](quint32 id, const QVector<float>& bins, qint64, const SpectrumDecodeScale&) {
        if (id == m_panId) {
            emit spectrum(bins);
        }
    });
    connect(m_stream, &PanadapterStream::waterfallRowReady, this,
            [this](quint32 id, const QVector<float>& bins, double low, double high, quint32, qint64) {
        if (id == m_waterfallId) {
            emit waterfallRow(bins, low, high);
        }
    });
}

// The radio takes the panadapter, the slice and the streams of a client that
// has gone by itself.
// The radio keeps the waterfall's rate with the band (roadmap 581): the band
// gets its own rate back when the app is seen again or leaves the radio, and a
// band left slow by an ended app gets the usual one at the next visit.
void FlexReceiver::sendRates(bool slow)
{
    if (m_panId == 0) {
        return;
    }
    m_slowed = slow;
    send(QStringLiteral("display pan set %1 fps=%2").arg(hexId(m_panId)).arg(slow ? kAwayFps : kUsualFps));
    send(QStringLiteral("display panafall set %1 line_duration=%2")
             .arg(hexId(m_waterfallId)).arg(slow ? kAwayRate : m_bandRate > kAwayRate ? m_bandRate : kUsualRate));
    qCInfo(lcMobile) << "flex receiver: display" << (slow ? "slowest while away" : "at its own rates");
}

void FlexReceiver::setAway(bool away)
{
    m_away = away;
    if (m_slowed != away) {
        sendRates(away);
    }
}

void FlexReceiver::close()
{
    if (m_slowed) {
        sendRates(false);
        m_slowed = false;
    }
    m_state = State::Off;   // an answer that still comes changes nothing
    m_joinTimer.stop();
    m_followTimer.stop();
    m_pingTimer.stop();
    m_pcm.invalidate();
    m_replies.clear();
    m_ownPans.clear();
    m_ownSlices.clear();
    if (m_wan) {
        disconnect(m_wan, nullptr, this, nullptr);
        m_wan->disconnectFromRadio();
        m_wan->deleteLater();
        m_wan = nullptr;
    }
    if (m_connection) {
        disconnect(m_connection, nullptr, this, nullptr);
        QMetaObject::invokeMethod(m_connection, &RadioConnection::disconnectFromRadio, Qt::BlockingQueuedConnection);
        m_connection->deleteLater();
        m_connectionThread->quit();
        m_connectionThread->wait(3000);
        m_connectionThread->deleteLater();
    }
    if (m_stream) {
        disconnect(m_stream, nullptr, this, nullptr);
        QMetaObject::invokeMethod(m_stream, &PanadapterStream::stop, Qt::BlockingQueuedConnection);
        m_stream->deleteLater();
        m_streamThread->quit();
        m_streamThread->wait(3000);
        m_streamThread->deleteLater();
    }
    m_connection = nullptr;
    m_stream = nullptr;
    m_connectionThread = nullptr;
    m_streamThread = nullptr;
    m_panId = m_waterfallId = 0;
    m_bandRate = 0;
    m_slice = m_levelMeter = -1;
    m_sent = {};
}

// The system words its network errors in the device's own language: they go
// to the log, and the app says it in its own words.
void FlexReceiver::linkFailed(const QString& systemWords)
{
    if (m_state == State::Failed || m_state == State::Off) {
        return;
    }
    qCInfo(lcMobile).noquote() << "flex receiver: the link:" << systemWords;
    fail(m_state == State::Receiving ? tr("The connection to the radio ended.") : tr("The radio did not answer."));
}

void FlexReceiver::fail(const QString& why)
{
    if (m_state == State::Failed || m_state == State::Off) {
        return;
    }
    m_joinTimer.stop();
    m_pingTimer.stop();
    m_state = State::Failed;
    qCInfo(lcMobile).noquote() << "flex receiver: ended:" << why;
    emit stateChanged(m_state, why);
}

void FlexReceiver::send(const QString& command, Reply reply)
{
    if (!m_connection && !m_wan) {
        return;
    }
    if (!receiveOnlyCommand(command)) {
        qCWarning(lcMobile).noquote() << "flex receiver: not sent, a receiver never says" << command.section(QLatin1Char(' '), 0, 1);
        return;
    }
    if (m_wan) {
        // An answer that comes after the connection was let go is not ours.
        m_wan->sendCommand(command, !reply ? Reply{} : [this, w = m_wan, reply = std::move(reply)](int code, const QString& body) {
            if (m_wan == w) {
                reply(code, body);
            }
        });
        return;
    }
    const quint32 seq = ++m_seq;
    if (reply) {
        m_replies.insert(seq, std::move(reply));
    }
    QMetaObject::invokeMethod(m_connection, [c = m_connection, seq, command] { c->writeCommand(seq, command); });
}

void FlexReceiver::joined()
{
    if (m_wan) {
        // A radio reached over SmartLink takes a station only after it has
        // answered this.
        send(QStringLiteral("client ip"), [this](int, const QString&) { registerStation(); });
    } else {
        registerStation();
    }
}

void FlexReceiver::registerStation()
{
    send(QStringLiteral("client program OksaSDR"));
    send(QStringLiteral("client gui"), [this](int code, const QString&) {
        if (code != 0) {
            fail(tr("The radio takes no more stations now."));
            return;
        }
        send(QStringLiteral("client set enforce_network_mtu=1 network_mtu=1450"));
        send(QStringLiteral("keepalive enable"));
        // The radio lets a station go that does not ask after it. Over
        // SmartLink the connection does this by itself.
        m_alive.start();
        m_pinged.start();
        m_pingTimer.start(kPingMs);
        send(QStringLiteral("sub slice all"));
        send(QStringLiteral("sub pan all"));
        send(QStringLiteral("sub meter all"));
        if (m_wan) {
            // Remote: the way for the audio is asked for by UDP itself.
            QMetaObject::invokeMethod(m_stream, [s = m_stream, h = m_wan->clientHandle()] { s->startWanUdpRegister(h); });
            gather();
            return;
        }
        bool ok = false;
        QMetaObject::invokeMethod(m_stream, [this, &ok] { ok = m_stream->start(m_connection); }, Qt::BlockingQueuedConnection);
        if (!ok) {
            fail(tr("No way for the radio's audio to this device."));
            return;
        }
        send(QStringLiteral("client udpport %1").arg(m_stream->localPort()), [this](int udp, const QString&) {
            if (udp != 0) {
                fail(tr("No way for the radio's audio to this device."));
                return;
            }
            gather();
        });
    });
}

// A radio gives a joining station what it had the last time, or a panadapter
// and a slice of its own choice: those are used.
void FlexReceiver::gather()
{
    QTimer::singleShot(m_wan ? 2 * kSettleMs : kSettleMs, this, [this, s = m_stream] {
        if (m_stream == s) {
            settle(true);
        }
    });
}

// One panadapter and one slice, and no more: every slice of a station is
// heard in its audio, and the other radio may have few to spare.
void FlexReceiver::settle(bool mayMakePan)
{
    if (m_state != State::Connecting) {
        return;
    }
    if (m_ownPans.isEmpty()) {
        if (mayMakePan) {
            makePan();
        } else {
            fail(tr("The radio has no free panadapter."));
        }
        return;
    }
    m_panId = m_ownPans.firstKey();
    m_waterfallId = m_ownPans.first();
    m_slice = -1;
    for (auto it = m_ownSlices.cbegin(); it != m_ownSlices.cend(); ++it) {
        if (m_slice < 0 && it.value() == m_panId) {
            m_slice = it.key();
        } else {
            send(QStringLiteral("slice remove %1").arg(it.key()));
        }
    }
    for (auto it = m_ownPans.cbegin(); it != m_ownPans.cend(); ++it) {
        if (it.key() != m_panId) {
            send(QStringLiteral("display pan remove %1").arg(hexId(it.key())));
        }
    }
    m_stream->registerPanStream(m_panId);
    m_stream->setYPixels(m_panId, kYPixels);
    m_stream->registerWfStream(m_waterfallId);
    send(QStringLiteral("display pan set %1 xpixels=%2 ypixels=%3").arg(hexId(m_panId)).arg(kXPixels).arg(kYPixels));
    send(QStringLiteral("display pan set %1 min_dbm=-130 max_dbm=-40").arg(hexId(m_panId)));
    if (m_away) {
        sendRates(true);
    }
    if (m_slice < 0) {
        makeSlice();
    } else {
        listen();
    }
}

void FlexReceiver::makePan()
{
    send(QStringLiteral("display panafall create x=100 y=100"), [this](int code, const QString&) {
        if (code != 0) {
            fail(tr("The radio has no free panadapter."));
            return;
        }
        QTimer::singleShot(m_wan ? 2 * kSettleMs : kSettleMs, this, [this, s = m_stream] {
            if (m_stream == s) {
                settle(false);
            }
        });
    });
}

void FlexReceiver::makeSlice()
{
    send(QStringLiteral("slice create pan=%1 freq=%2").arg(hexId(m_panId), mhzText(m_want.mhz)), [this](int code, const QString& body) {
        bool ok = false;
        m_slice = body.trimmed().toInt(&ok);
        if (code != 0 || !ok) {
            m_slice = -1;
            fail(tr("The radio has no free slice."));
            return;
        }
        listen();
    });
}

void FlexReceiver::listen()
{
    // First of all: this slice is never the one that transmits.
    send(QStringLiteral("slice set %1 tx=0").arg(m_slice));
    apply(true);
    send(QStringLiteral("stream create type=remote_audio_rx compression=%1")
             .arg(m_compressed ? QStringLiteral("OPUS") : QStringLiteral("NONE")),
         [this](int audio, const QString&) {
        if (audio != 0) {
            fail(tr("The radio gave no audio."));
            return;
        }
        m_joinTimer.stop();
        m_state = State::Receiving;
        qCInfo(lcMobile) << "flex receiver: receiving, slice" << m_slice;
        emit stateChanged(m_state, {});
    });
}

void FlexReceiver::follow(const Follow& now)
{
    if (now == m_want) {
        return;
    }
    m_want = now;
    if (m_slice >= 0 && !m_followTimer.isActive()) {
        m_followTimer.start();
    }
}

void FlexReceiver::apply(bool all)
{
    if (m_slice < 0) {
        return;
    }
    const Follow was = m_sent;
    m_sent = m_want;
    // The mode before the filter: a mode brings its own filter.
    const bool mode = !m_want.mode.isEmpty() && (all || was.mode != m_want.mode);
    if (all || was.mhz != m_want.mhz) {
        send(QStringLiteral("slice tune %1 %2 autopan=0").arg(m_slice).arg(mhzText(m_want.mhz)));
    }
    if (mode) {
        send(QStringLiteral("slice set %1 mode=%2").arg(m_slice).arg(m_want.mode));
    }
    if (m_want.filterHigh > m_want.filterLow
        && (all || mode || was.filterLow != m_want.filterLow || was.filterHigh != m_want.filterHigh)) {
        send(QStringLiteral("filt %1 %2 %3").arg(m_slice).arg(m_want.filterLow).arg(m_want.filterHigh));
    }
    if (m_want.bandwidthMhz > 0.0
        && (all || was.centerMhz != m_want.centerMhz || was.bandwidthMhz != m_want.bandwidthMhz)) {
        send(QStringLiteral("display pan set %1 center=%2 bandwidth=%3").arg(hexId(m_panId), mhzText(m_want.centerMhz), mhzText(m_want.bandwidthMhz)));
    }
}

void FlexReceiver::onStatus(const QString& object, const QMap<QString, QString>& kvs)
{
    // What this station has: its panadapters with their waterfalls, its slices.
    const quint32 handle = m_wan ? m_wan->clientHandle() : m_connection ? m_connection->clientHandle() : 0;
    const bool own = handle != 0 && idOf(kvs.value(QStringLiteral("client_handle"))) == handle;
    if (own && object.startsWith(QLatin1String("display pan "))) {
        m_ownPans.insert(idOf(object.section(QLatin1Char(' '), 2, 2)), idOf(kvs.value(QStringLiteral("waterfall"))));
    } else if (object.startsWith(QLatin1String("slice "))) {
        const int id = object.section(QLatin1Char(' '), 1, 1).toInt();
        if (kvs.value(QStringLiteral("in_use")) == QLatin1String("0")) {
            m_ownSlices.remove(id);
        } else if (own && kvs.contains(QStringLiteral("pan"))) {
            m_ownSlices.insert(id, idOf(kvs.value(QStringLiteral("pan"))));
        }
    }
    // The display's dBm range, for the spectrum's scale.
    if (m_panId != 0 && object.startsWith(QLatin1String("display pan ")) && idOf(object.section(QLatin1Char(' '), 2, 2)) == m_panId) {
        if (kvs.contains(QStringLiteral("min_dbm")) && kvs.contains(QStringLiteral("max_dbm"))) {
            m_stream->setDbmRange(m_panId, kvs.value(QStringLiteral("min_dbm")).toFloat(), kvs.value(QStringLiteral("max_dbm")).toFloat());
        }
        return;
    }
    // The waterfall's rate comes with every band.
    if (m_panId != 0 && object.startsWith(QLatin1String("display waterfall ")) && kvs.contains(QStringLiteral("line_duration"))
        && idOf(object.section(QLatin1Char(' '), 2, 2)) == m_waterfallId) {
        const int rate = kvs.value(QStringLiteral("line_duration")).toInt();
        if (rate > kAwayRate) {
            m_bandRate = rate;
        }
        if (rate > 0 && (rate > kAwayRate) == m_away) {
            sendRates(m_away);
        }
        return;
    }
    if (m_slice < 0 || object != QStringLiteral("slice %1").arg(m_slice)) {
        return;
    }
    if (kvs.value(QStringLiteral("in_use")) == QLatin1String("0")) {
        fail(tr("The radio took its slice back."));
        return;
    }
    // Someone gave the transmit to this slice (or the radio did, as it does
    // for a station's first slice): off again.
    if (kvs.value(QStringLiteral("tx")) == QLatin1String("1")) {
        send(QStringLiteral("slice set %1 tx=0").arg(m_slice));
    }
}

void FlexReceiver::onSpeaker(const PcmFrame& frame)
{
    if (m_state != State::Receiving || !frame.current()) {
        return;
    }
    if (const auto own = m_pcm.produce(frame.samples())) {
        emit pcm(*own);
    }
}

void FlexReceiver::onMeters(const QVector<quint16>& ids, const QVector<qint16>& values)
{
    for (qsizetype i = 0; m_levelMeter >= 0 && i < ids.size() && i < values.size(); ++i) {
        if (ids.at(i) == m_levelMeter) {
            emit meterDbm(values.at(i) / 128.0);
        }
    }
}

} // namespace AetherSDR::mobile
