// Roadmap 468 (Ian Gilchrist VK1HF; "468 Joulubuildiin", the user
// 2026-12-22): JS8 on the Digi tab, through Js8Engine (JS8Call-improved's
// modem and message layer). Receive: each period's frames, grouped by their
// audio frequency into the band activity (a station's frames follow on in
// its row until the frame marked last), and the calls heard. Transmit: a
// message's frames from the next period's start + 0.5 s (JS8Call's start
// delay), one a period, on the text modes' transmit path (PTT, the speech
// processor off, Stop).
#include "MobileEngine.h"

#include "Ft8Engine.h"
#include "Js8Engine.h"
#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QDateTime>
#include <QLoggingCategory>
#include <QTimeZone>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr int kJs8MaxLines = 150;
constexpr int kJs8MaxHeard = 40;
constexpr int kJs8SameFreqHz = 12;
constexpr qint64 kJs8PeriodMs = 15000;
const QString kJs8TxHzKey = QStringLiteral("MobileJs8TxHz");
const QString kJs8ToKey = QStringLiteral("MobileJs8To");
// JS8Call's frame type bits.
constexpr int kJs8Last = 2;
} // namespace

bool MobileEngine::js8Active() const
{
    if (!m_slice || textMode() != QLatin1String("JS8") || m_digiOn || radeActive()) {
        return false;
    }
    return m_slice->mode() == QLatin1String("DIGU");
}

QVariantList MobileEngine::js8Lines() const
{
    QVariantList out;
    for (const Js8Line& l : m_js8Lines) {
        out.append(QVariantMap{{QStringLiteral("utc"), QDateTime::fromMSecsSinceEpoch(l.firstMs, QTimeZone::UTC).toString(QStringLiteral("HH:mm"))},
                               {QStringLiteral("freq"), l.freq},
                               {QStringLiteral("snr"), l.snr},
                               {QStringLiteral("text"), l.text.trimmed()},
                               {QStringLiteral("from"), l.from},
                               {QStringLiteral("tx"), l.tx},
                               {QStringLiteral("open"), !l.closed}});
    }
    return out;
}

QVariantList MobileEngine::js8Heard() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    QVariantList out;
    for (const Js8Heard& h : m_js8Heard) {
        out.append(QVariantMap{{QStringLiteral("call"), h.call},
                               {QStringLiteral("snr"), h.snr},
                               {QStringLiteral("freq"), h.freq},
                               {QStringLiteral("age"), int((now - h.ms) / 60000)}});
    }
    return out;
}

void MobileEngine::setJs8TxHz(int hz)
{
    hz = std::clamp(hz, 500, 2500);
    if (hz == m_js8TxHz) {
        return;
    }
    m_js8TxHz = hz;
    AppSettings::instance().setValue(kJs8TxHzKey, QString::number(hz));
    AppSettings::instance().save();
    emit js8Changed();
}

QString MobileEngine::js8To() const
{
    return AppSettings::instance().value(kJs8ToKey, QStringLiteral("@ALLCALL")).toString();
}

void MobileEngine::setJs8To(const QString& to)
{
    const QString v = to.trimmed().toUpper().isEmpty() ? QStringLiteral("@ALLCALL") : to.trimmed().toUpper();
    if (v == js8To()) {
        return;
    }
    AppSettings::instance().setValue(kJs8ToKey, v);
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "JS8: to" << v;
    emit js8Changed();
}

void MobileEngine::js8Heartbeat()
{
    // JS8Call's heartbeat: "@HB HEARTBEAT KP32" from this station.
    const QString saved = js8To();
    AppSettings::instance().setValue(kJs8ToKey, QStringLiteral("@ALLCALL"));
    sendText(QStringLiteral("@HB HEARTBEAT %1").arg(myGrid().left(4).toUpper()).trimmed());
    AppSettings::instance().setValue(kJs8ToKey, saved);
}

void MobileEngine::js8Cq()
{
    const QString saved = js8To();
    AppSettings::instance().setValue(kJs8ToKey, QStringLiteral("@ALLCALL"));
    sendText(QStringLiteral("@ALLCALL CQ CQ CQ %1").arg(myGrid().left(4).toUpper()).trimmed());
    AppSettings::instance().setValue(kJs8ToKey, saved);
}

void MobileEngine::js8ClearActivity()
{
    m_js8Lines.clear();
    emit js8Changed();
}

void MobileEngine::onJs8Decoded(const QVariantMap& f)
{
    const qint64 period = f.value(QStringLiteral("periodMs")).toLongLong();
    const int freq = f.value(QStringLiteral("freq")).toInt();
    const int snr = f.value(QStringLiteral("snr")).toInt();
    const int type = f.value(QStringLiteral("type")).toInt();
    const QString text = f.value(QStringLiteral("text")).toString();
    const QString from = f.value(QStringLiteral("from")).toString().trimmed().toUpper();
    // A station's next frame follows on in its row: the same audio
    // frequency, the period after the row's last, the row not ended.
    Js8Line* row = nullptr;
    for (qsizetype i = m_js8Lines.size() - 1; i >= 0; --i) {
        Js8Line& l = m_js8Lines[i];
        if (!l.tx && !l.closed && std::abs(l.freq - freq) <= kJs8SameFreqHz && period - l.ms <= 2 * kJs8PeriodMs && period > l.ms) {
            row = &l;
            break;
        }
    }
    if (!row) {
        Js8Line l;
        l.firstMs = period;
        l.freq = freq;
        m_js8Lines.append(l);
        row = &m_js8Lines.last();
    }
    row->ms = period;
    row->snr = std::max(row->snr, snr);
    row->text += text;
    if (!from.isEmpty() && row->from.isEmpty()) {
        row->from = from;
    }
    if (type & kJs8Last) {
        row->closed = true;
    }
    // Rows with nothing for two periods end too.
    for (Js8Line& l : m_js8Lines) {
        if (!l.closed && period - l.ms > 2 * kJs8PeriodMs) {
            l.closed = true;
        }
    }
    while (m_js8Lines.size() > kJs8MaxLines) {
        m_js8Lines.removeFirst();
    }
    // The calls heard, newest first.
    if (!from.isEmpty() && from != digiMyCall()) {
        for (qsizetype i = 0; i < m_js8Heard.size(); ++i) {
            if (m_js8Heard[i].call == from) {
                m_js8Heard.removeAt(i);
                break;
            }
        }
        m_js8Heard.prepend(Js8Heard{from, snr, freq, QDateTime::currentMSecsSinceEpoch()});
        while (m_js8Heard.size() > kJs8MaxHeard) {
            m_js8Heard.removeLast();
        }
    }
    emit js8Changed();
}

void MobileEngine::js8Demo()
{
    const qint64 p = Js8Engine::periodStartMs(Ft8Engine::nowMs()) - 8 * kJs8PeriodMs;
    struct F { int dp; int freq; int snr; int type; const char* text; const char* from; };
    static const F frames[] = {
        {0, 1210, -9, 3, "QQ1AAA: @HB HEARTBEAT KP20 ", "QQ1AAA"},
        {1, 1890, 5, 1, "QQ2BBB: QQ3CCC ", "QQ2BBB"},
        {2, 1890, 5, 0, "40M IF COPY ? ", ""},
        {3, 1890, 5, 2, "SK ", ""},
        {4, 1640, -21, 1, "QQ3CCC: QQ2BBB ", "QQ3CCC"},
        {5, 1640, -22, 0, "COPY OK ! I MEAN IN FUTURE, ", ""},
        {6, 1640, -23, 0, "NOT NOW. WOULD LIKE TO TRY ", ""},
        {7, 1640, -22, 0, "OLIVIA ON 20M IN DAYTIME ", ""},
        {7, 980, -14, 3, "QQ4DDD: @ALLCALL CQ CQ CQ JO65 ", "QQ4DDD"},
    };
    for (const F& f : frames) {
        onJs8Decoded(QVariantMap{{QStringLiteral("periodMs"), p + f.dp * kJs8PeriodMs},
                                 {QStringLiteral("freq"), f.freq},
                                 {QStringLiteral("snr"), f.snr},
                                 {QStringLiteral("type"), f.type},
                                 {QStringLiteral("text"), QString::fromLatin1(f.text)},
                                 {QStringLiteral("from"), QString::fromLatin1(f.from)}});
    }
}

void MobileEngine::js8StartTx()
{
    const QList<QPair<QString, int>> frames = m_js8TxFrames;
    m_js8TxFrames.clear();
    if (frames.isEmpty() || !m_connected || !m_slice || !js8Active()) {
        emit js8Changed();
        return;
    }
    if (!m_slice->isTxSlice() || txLocked() || !txElsewhere().isEmpty() || (m_pttHeld && !m_textTransmitting) || m_digiTransmitting) {
        setLastError(tr("JS8 not sent: transmit is not free now."));
        emit js8Changed();
        return;
    }
    // The first frame's tones from the period's start + 0.5 s, the next ones
    // a period apart; silence between them.
    const qint64 now = Ft8Engine::nowMs();
    const qint64 start = Js8Engine::periodStartMs(now + 1000);
    const qint64 leadMs = std::max<qint64>(0, start + 500 - now);
    const double amplitude = std::pow(10.0, m_digiTxLevelDb / 20.0);
    constexpr int rate = 24000;
    QByteArray audio(int(leadMs * rate / 1000) * int(sizeof(float)), '\0');
    for (int i = 0; i < frames.size(); ++i) {
        QByteArray frame = Js8Engine::frameAudio(frames[i].first, frames[i].second, m_js8TxHz);
        auto* s = reinterpret_cast<float*>(frame.data());
        const int n = frame.size() / int(sizeof(float));
        for (int k = 0; k < n; ++k) {
            s[k] *= float(amplitude);
        }
        audio.append(frame);
        if (i + 1 < frames.size()) {
            const int gap = int(kJs8PeriodMs * rate / 1000) - n;
            audio.append(QByteArray(std::max(0, gap) * int(sizeof(float)), '\0'));
        }
    }
    RadioModel& rm = m_session.radioModel();
    rm.setDigitalVoiceTxSlice(m_slice->sliceId());
    if (procEnabled()) {
        m_textProcRestore = true;
        setProcEnabled(false);
    }
    m_digiKeying = true;
    setPtt(true, QStringLiteral("JS8 transmit"));
    m_digiKeying = false;
    if (!m_pttHeld) {
        rm.setDigitalVoiceTxSlice(-1);
        if (m_textProcRestore) {
            m_textProcRestore = false;
            setProcEnabled(true);
        }
        setLastError(tr("Transmit refused."));
        emit js8Changed();
        return;
    }
    m_textTransmitting = true;
    emit textTxChanged();
    AudioEngine* engine = m_audio;
    QMetaObject::invokeMethod(engine, [engine, audio] { engine->playTxDigital(audio); }, Qt::QueuedConnection);
    const int durationMs = int(qint64(audio.size() / int(sizeof(float))) * 1000 / rate);
    const int seq = ++m_textTxSeq;
    QTimer::singleShot(durationMs + 2000, this, [this, seq] {
        if (m_textTransmitting && seq == m_textTxSeq) {
            qCWarning(lcMobile) << "JS8 TX: the audio did not end in time; unkeying";
            stopTextTx();
        }
    });
    qCInfo(lcMobile).noquote() << QStringLiteral("JS8 TX: keyed, %1 frame(s), tones from %2 UTC + 0.5 s, %3 Hz, %4 s, TX level %5 dB")
                                      .arg(frames.size())
                                      .arg(QDateTime::fromMSecsSinceEpoch(start, QTimeZone::UTC).toString(QStringLiteral("HH:mm:ss")))
                                      .arg(m_js8TxHz)
                                      .arg(durationMs / 1000.0, 0, 'f', 1)
                                      .arg(m_digiTxLevelDb);
    emit js8Changed();
}

} // namespace AetherSDR::mobile
