// Roadmap 468 (Ian Gilchrist VK1HF): JS8, through JS8Call-improved's modem
// and message layer (third_party/js8call, its README says what changed).

#include "Js8Engine.h"

#include "Ft8Engine.h"
#include "core/DecoderPcmAdapter.h"

#include "../../third_party/js8call/commons.h"
#include "../../third_party/js8call/DecodedText.h"
#include "../../third_party/js8call/JS8.h"
#include "../../third_party/js8call/JSC.h"
#include "../../third_party/js8call/Varicode.h"

#include <QDateTime>
#include <QTimeZone>
#include <QLoggingCategory>

#include <algorithm>
#include <cmath>
#include <cstring>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr qint64 kPeriodMs = qint64(Js8Engine::kPeriodSeconds * 1000);
// A period is decoded this long after it ends: the frame's last symbol is
// 13.1 s into it (0.5 s start delay + 79 x 0.16 s), the receive audio late.
constexpr qint64 kDecodeAfterMs = 700;
constexpr double kKeepSeconds = 40.0;
} // namespace

Js8Engine::Js8Engine(QObject* parent)
    : QObject(parent)
{
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &Js8Engine::tick);
}

Js8Engine::~Js8Engine()
{
    if (m_decoder) {
        m_decoder->quit();
    }
}

qint64 Js8Engine::periodStartMs(qint64 ms)
{
    return ms - (ms % kPeriodMs);
}

bool Js8Engine::dictionaryReady()
{
    return JSC::tablesLoaded();
}

void Js8Engine::setRunning(bool on)
{
    if (on == m_running) {
        return;
    }
    m_running = on;
    m_buf.clear();
    m_havePending = false;
    if (on) {
        if (!m_decoder) {
            m_decoder = std::make_unique<JS8::Decoder>();
            connect(m_decoder.get(), &JS8::Decoder::decodeEvent, this, [this](JS8::Event::Variant const& event) {
                if (auto const* d = std::get_if<JS8::Event::Decoded>(&event)) {
                    const DecodedText text(*d);
                    QVariantMap f;
                    f.insert(QStringLiteral("utc"), d->utc);
                    f.insert(QStringLiteral("snr"), d->snr);
                    f.insert(QStringLiteral("dt"), d->xdt);
                    f.insert(QStringLiteral("freq"), qRound(d->frequency));
                    f.insert(QStringLiteral("type"), d->type);
                    f.insert(QStringLiteral("frame"), QString::fromStdString(d->data));
                    f.insert(QStringLiteral("text"), text.message());
                    // The calls the frame carries (a directed message's
                    // from / to, a compound frame's call, a heartbeat).
                    const QStringList dir = text.directedMessage();
                    f.insert(QStringLiteral("from"), text.isDirectedMessage() ? dir.value(0) : text.compoundCall());
                    f.insert(QStringLiteral("to"), text.isDirectedMessage() ? dir.value(1) : QString());
                    f.insert(QStringLiteral("heartbeat"), text.isHeartbeat());
                    f.insert(QStringLiteral("periodMs"), m_decodingPeriod);
                    ++m_decodedInPeriod;
                    emit decoded(f);
                } else if (std::get_if<JS8::Event::DecodeFinished>(&event)) {
                    emit periodDecoded(m_decodingPeriod, m_decodedInPeriod);
                }
            });
            m_decoder->start(QThread::LowPriority);
        }
        m_lastDecodedPeriod = periodStartMs(Ft8Engine::nowMs());
        m_timer.start();
        qCInfo(lcMobile).noquote() << "JS8: receiving (Normal, 15 s periods); dictionary"
                                   << (JSC::tablesLoaded() ? "read" : "MISSING");
    } else {
        m_timer.stop();
        qCInfo(lcMobile).noquote() << "JS8: stopped";
    }
}

void Js8Engine::feed(const AetherSDR::DecoderPcmBlock& block)
{
    if (!m_running || block.samples.isEmpty()) {
        return;
    }
    if (block.discontinuity) {
        m_buf.clear();
        m_havePending = false;
    }
    // 24 kHz to 12 kHz: pairs averaged (the slice's filter keeps the audio
    // under 3 kHz, far below what folds back).
    std::vector<float> out;
    out.reserve(size_t(block.samples.size() / 2 + 1));
    for (float x : block.samples) {
        const float v = std::isfinite(x) ? x : 0.0f;
        if (!m_havePending) {
            m_pending = v;
            m_havePending = true;
        } else {
            out.push_back(0.5f * (m_pending + v));
            m_havePending = false;
        }
    }
    // On-air time of this block's first sample, as Ft8Engine reckons it.
    const double blockStart = Ft8Engine::nowMs() / 1000.0 - m_rxLatencyMs / 1000.0 - double(out.size()) / kRate;
    const double bufEnd = m_bufT0 + double(m_buf.size()) / kRate;
    const double diff = blockStart - bufEnd;
    if (m_buf.empty() || diff < -2.0 || diff > 5.0) {
        m_buf.clear();
        m_bufT0 = blockStart;
    } else if (diff > 0.05) {
        // Audio lost: silence in its place keeps the samples on their time.
        m_buf.insert(m_buf.end(), size_t(diff * kRate), 0.0f);
    }
    m_buf.insert(m_buf.end(), out.begin(), out.end());
    // Keep about 40 s.
    const size_t keep = size_t(kKeepSeconds * kRate);
    if (m_buf.size() > keep + kRate) {
        const size_t drop = m_buf.size() - keep;
        m_buf.erase(m_buf.begin(), m_buf.begin() + qsizetype(drop));
        m_bufT0 += double(drop) / kRate;
    }
}

void Js8Engine::tick()
{
    const qint64 now = Ft8Engine::nowMs();
    const qint64 current = periodStartMs(now);
    // The period before the current one, once its decode time has come.
    const qint64 previous = current - kPeriodMs;
    if (previous > m_lastDecodedPeriod && now - current >= kDecodeAfterMs) {
        m_lastDecodedPeriod = previous;
        decodePeriod(previous);
    }
}

void Js8Engine::decodePeriod(qint64 periodMs)
{
    if (!m_decoder || m_buf.empty()) {
        return;
    }
    // The period's samples from its start, to as far as the buffer goes (up
    // to the period and the decode delay).
    const double startT = periodMs / 1000.0;
    const qsizetype first = qsizetype(std::llround((startT - m_bufT0) * kRate));
    const qsizetype want = qsizetype((kPeriodSeconds + 0.6) * kRate);
    if (first < 0 || first >= qsizetype(m_buf.size())) {
        qCDebug(lcMobile).noquote() << "JS8: no audio for the period" << periodMs;
        return;
    }
    const qsizetype count = std::min<qsizetype>(want, qsizetype(m_buf.size()) - first);
    if (count < qsizetype(13.5 * kRate)) {
        return;  // most of the period missing
    }
    // Into the decoder's buffer from its start (int16, as JS8Call's sound
    // card input; a gain that keeps a receiver's level well inside it).
    float peak = 1e-6f;
    for (qsizetype i = 0; i < count; ++i) {
        peak = std::max(peak, std::abs(m_buf[size_t(first + i)]));
    }
    const float gain = std::min(20000.0f / peak, 32000.0f);
    for (qsizetype i = 0; i < count && i < JS8_RX_SAMPLE_SIZE; ++i) {
        dec_data.d2[i] = static_cast<std::int16_t>(std::lround(std::clamp(m_buf[size_t(first + i)] * gain, -32767.0f, 32767.0f)));
    }
    const QDateTime utc = QDateTime::fromMSecsSinceEpoch(periodMs, QTimeZone::UTC);
    dec_data.params.nutc = code_time(utc.time().hour(), utc.time().minute(), utc.time().second());
    dec_data.params.nfqso = 1500;
    dec_data.params.newdat = true;
    dec_data.params.nfa = 200;
    dec_data.params.nfb = 3000;
    dec_data.params.syncStats = false;
    dec_data.params.kin = int(count);
    dec_data.params.kposA = 0;
    dec_data.params.kszA = int(count);
    dec_data.params.kposB = dec_data.params.kszB = 0;
    dec_data.params.kposC = dec_data.params.kszC = 0;
    dec_data.params.kposE = dec_data.params.kszE = 0;
    dec_data.params.kposI = dec_data.params.kszI = 0;
    dec_data.params.nsubmodes = 1 << 0;  // Normal
    m_decodingPeriod = periodMs;
    m_decodedInPeriod = 0;
    m_decoder->decode();
}

QList<QPair<QString, int>> Js8Engine::frames(const QString& myCall, const QString& myGrid, const QString& selectedCall,
                                             const QString& text)
{
    return Varicode::buildMessageFrames(myCall.toUpper(), myGrid.left(4).toUpper(), selectedCall.toUpper(),
                                        text.toUpper(), false, false, Varicode::JS8CallNormal);
}

QByteArray Js8Engine::frameAudio(const QString& frame, int type, double audioHz)
{
    const QByteArray latin = frame.toLatin1();
    int tones[kSymbols] = {};
    JS8::encode(type, JS8::Costas::array(JS8::Costas::Type::ORIGINAL), latin.constData(), tones);
    constexpr int kOutRate = 24000;
    constexpr int kSamplesPerSymbol = 1920 * 2;  // 0.16 s at 24 kHz
    const int total = kSymbols * kSamplesPerSymbol;
    QByteArray out(total * int(sizeof(float)), Qt::Uninitialized);
    auto* s = reinterpret_cast<float*>(out.data());
    double phase = 0.0;
    const int ramp = kOutRate / 200;  // 5 ms
    for (int k = 0; k < kSymbols; ++k) {
        const double f = audioHz + tones[k] * kToneSpacingHz;
        const double dphi = 2.0 * M_PI * f / kOutRate;
        for (int n = 0; n < kSamplesPerSymbol; ++n) {
            const int i = k * kSamplesPerSymbol + n;
            float a = 0.9f;
            if (i < ramp) a *= float(i) / ramp;
            if (total - i < ramp) a *= float(total - i) / ramp;
            s[i] = a * float(std::sin(phase));
            phase += dphi;
            if (phase > 2.0 * M_PI) phase -= 2.0 * M_PI;
        }
    }
    return out;
}

} // namespace AetherSDR::mobile
