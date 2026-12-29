// The Digi tab: FT8 and FT4 on this device (Ft8Engine), and the QSO
// sequence WSJT-X runs: CQ or an answer, reports, RR73 / 73, then the log.

#include "MobileEngine.h"

#include "AdifDxcc.h"

#include "Ft8Engine.h"
#include "NtpClock.h"
#include "PskReporterUpload.h"
#include "QsoLog.h"
#include "WatchedSpot.h"

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/CtyDatParser.h"
#include "core/DecoderPcmAdapter.h"
#include "core/LogManager.h"
#include "models/DecoderAudioModel.h"
#include "models/PanadapterModel.h"
#include "models/BandSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QSet>
#include <QLoggingCategory>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTimeZone>
#include <QGuiApplication>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

using namespace AetherSDR;

namespace AetherSDR::mobile {

namespace {

constexpr int kMaxDecodes = 80;
// The same message this many times without the reply it waits for ends
// the QSO (WSJT-X's Tx watchdog does the same in time).
constexpr int kMaxTries = 6;
constexpr int kMaxCqCalls = 10;
// Hound: calls to the Fox before the operator must tap it again (WSJT-X
// asks for Enable Tx again every two minutes in Hound mode: four calls),
// and how long after our last call a report from the Fox's queue is still
// answered (its QSO timeout, three minutes).
constexpr int kHoundCalls = 4;
constexpr qint64 kHoundLateMs = 3 * 60 * 1000;
// Answer CQ: calls to one station before it moves on to another (Kurt
// DL5EAG; the operator's choice since roadmap 102, MobileDigiAnswerCalls),
// and how long a station called is left alone after that.
constexpr int kAutoAnswerCallsMin = 2;
constexpr int kAutoAnswerCallsMax = 20;
constexpr qint64 kAutoRetryMs = 30 * 60 * 1000;
// A spotted station heard this lately is called at once from that
// transmission (roadmap 224): eight FT8 periods, in which a station keeps
// its period; older than that, its next transmission is waited for.
constexpr qint64 kSpotCallHeardMs = 2 * 60 * 1000;
// How often FT8 / FT4 ask the time server again while running.
constexpr int kNtpResyncMs = 30 * 60 * 1000;
// Roadmap 488 (Vesa Laulumaa OH6HPS): how long after a QSO ends in idle (it
// started from our answer, not our CQ) the station just logged sending its
// R-report again still gets RR73 again: four FT8 cycles.
constexpr qint64 kDigiIdleRepeatWindowMs = 2 * 60 * 1000;
// Keying and the audio path to the radio, so the tones reach the air at the
// nominal 0.5 s into the slot.
constexpr double kTxLatencyS = 0.25;
// A tapped decode starts TX in the slot of ours already running while less
// than this share of it has gone by, as WSJT-X's "Allow late starts"
// (guiUpdate: fTR < 0.75): the decode shows only as the other station's
// slot ends, so waiting for the next slot of ours answered a whole cycle
// late (George Molnar KF2T). The part of the message already past is left
// out, as WSJT-X's Modulator does, so the tones keep their time (DT right,
// the start cut).
constexpr double kLateStartShare = 0.75;

struct BandFreq {
    const char* band;
    double ft8;
    double ft4;
};
// WSJT-X's default frequency list (models/FrequencyList.cpp): FT4 has 60 m
// on FT8's own 5.357 and 2 m on 144.170, none on 160 m (roadmap 351, Dean
// Landis II N7VBN: the FT4 band buttons missed 60 m and 2 m).
constexpr BandFreq kBandFreqs[] = {
    {"160m", 1.840, 0.0},     {"80m", 3.573, 3.575},    {"60m", 5.357, 5.357},
    {"40m", 7.074, 7.0475},   {"30m", 10.136, 10.140},  {"20m", 14.074, 14.080},
    {"17m", 18.100, 18.104},  {"15m", 21.074, 21.140},  {"12m", 24.915, 24.919},
    {"10m", 28.074, 28.180},  {"6m", 50.313, 50.318},   {"2m", 144.174, 144.170},
};

// A compound call's base (KH1/KH7Z -> KH7Z, K1ABC/P -> K1ABC): the longer
// part, as WSJT-X's Radio::base_callsign. Hounds call the Fox by it.
QString baseCall(const QString& call)
{
    const qsizetype slash = call.indexOf(QLatin1Char('/'));
    if (slash < 0) {
        return call;
    }
    const QString left = call.left(slash);
    const QString right = call.mid(slash + 1).section(QLatin1Char('/'), 0, 0);
    return right.size() >= left.size() ? right : left;
}

}  // namespace

struct MobileEngine::DigiDecoder {
    QPointer<SliceModel> slice;
    std::unique_ptr<Ft8Engine> ft8;
    std::unique_ptr<DecoderAudioModel> audio;
    bool assignedDax{false};
    int savedDax{0};
    // The slice's band, and the watch that clears the list when it changes.
    QString band;
    QMetaObject::Connection bandWatch;
    // The slice's receive filter, handed to the decoder (roadmap 195).
    QMetaObject::Connection filterWatch;
    QMetaObject::Connection sidebandWatch;
    ~DigiDecoder()
    {
        QObject::disconnect(bandWatch);
        QObject::disconnect(filterWatch);
        QObject::disconnect(sidebandWatch);
    }
};

// The FTx tab's Clear (roadmap 369): the list empties, decoding goes on.
void MobileEngine::clearDigiDecodes()
{
    if (m_digiDecodes.isEmpty()) {
        return;
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: the decode list cleared by hand (%1 decodes)").arg(m_digiDecodes.size());
    m_digiDecodes.clear();
    emit digiDecodesChanged();
}

// The FT8 / FT4 choices kept in the settings: at start, and again when an
// app setup is applied (roadmap 17).
void MobileEngine::loadDigiSettings()
{
    const AppSettings& settings = AppSettings::instance();
    m_ft8->setProtocol(settings.value(QStringLiteral("MobileDigiProtocol"), QStringLiteral("FT8")).toString()
                               == QLatin1String("FT4")
                           ? Ft8Engine::Protocol::Ft4
                           : Ft8Engine::Protocol::Ft8);
    m_digiTxHz = std::clamp(settings.value(QStringLiteral("MobileDigiTxHz"), 1200).toInt(), 200, 3000);
    m_pskReporterOn = settings.value(QStringLiteral("MobilePskReporter"), QStringLiteral("0")).toString() == QLatin1String("1");
    m_digiAutoCq = settings.value(QStringLiteral("MobileDigiAutoCq"), QStringLiteral("0")).toString() == QLatin1String("1");
    m_digiPresenceMin = std::clamp(settings.value(QStringLiteral("MobileDigiPresenceMin"), 10).toInt(), 1, 60);
    m_digiAnswerCalls = std::clamp(settings.value(QStringLiteral("MobileDigiAnswerCalls"), 5).toInt(),
                                   kAutoAnswerCallsMin, kAutoAnswerCallsMax);
    m_digiSkipTx1 = settings.value(QStringLiteral("MobileDigiSkipTx1"), QStringLiteral("0")).toString() == QLatin1String("1");
    m_digiCqParity = settings.value(QStringLiteral("MobileDigiCqParity"), QStringLiteral("auto")).toString();
    m_digiCqTargets = settings.value(QStringLiteral("MobileDigiCqTargets"), QStringLiteral("DX,NA,EU"))
                          .toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    m_digiCqTarget = settings.value(QStringLiteral("MobileDigiCqTarget"), QString()).toString();
    if (!m_digiCqTargets.contains(m_digiCqTarget)) {
        m_digiCqTarget.clear();
    }
    m_digiTxLevelDb = std::clamp(settings.value(QStringLiteral("MobileDigiTxLevelDb"), 0).toInt(), -20, 0);
    m_digiFilter = settings.value(QStringLiteral("MobileDigiFilter"), QStringLiteral("all")).toString();
}

void MobileEngine::setupDigi()
{
    m_ft8 = std::make_unique<Ft8Engine>();
    loadDigiSettings();
    m_psk = new PskReporterUpload(this);
    // Roadmap 507: the rig's name follows the radio's model, which comes with
    // the radio's info after the connection.
    connect(&m_session.radioModel(), &RadioModel::infoChanged, this, &MobileEngine::pskReporterRigChanged);
    connect(this, &MobileEngine::connectionStateChanged, this, &MobileEngine::pskReporterRigChanged);
    // Closing in the middle of a transmission: PROC back on, and what PSK
    // Reporter has queued goes.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        if (m_digiProcRestore) {
            m_digiProcRestore = false;
            setProcEnabled(true);
        }
        if (m_psk) {
            m_psk->flush();
        }
    });
    connect(m_psk, &PskReporterUpload::changed, this, &MobileEngine::digiChanged);
    // Its status names what is missing (the radio's callsign, a grid): it
    // follows them.
    connect(&m_session.radioModel(), &RadioModel::infoChanged, this, &MobileEngine::digiChanged);
    connect(this, &MobileEngine::qrzChanged, this, &MobileEngine::digiChanged);
    m_operatorMs = QDateTime::currentMSecsSinceEpoch();
    connect(m_ft8.get(), &Ft8Engine::slotStarted, this, &MobileEngine::onDigiSlot);
    // Roadmap 317: how long a QSO waits for the app to come back in front
    // (two FT8 periods: one slot of ours left out at most twice).
    m_ftxMomentTimer.setSingleShot(true);
    m_ftxMomentTimer.setInterval(30000);
    connect(&m_ftxMomentTimer, &QTimer::timeout, this, &MobileEngine::ftxMomentOver);
    connect(this, &MobileEngine::qsoLogChanged, this, [this] { m_wkDirty = true; });
    // FT8 / FT4 on a time server's time: asked when decoding starts and every
    // 30 minutes while it runs (Kurt DL5EAG: a tablet whose clock drifts).
    m_ntp = new NtpClock(this);
    connect(m_ntp, &NtpClock::synced, this, [this](double offsetMs, double delayMs, const QString& server) {
        const qint64 correction = std::llround(offsetMs);
        Ft8Engine::setClockCorrectionMs(correction);
        m_digiClockServer = server;
        m_ntpSynced.start();
        // The decodes' DT is measured on the corrected time from now on.
        m_digiClockKnown = false;
        m_digiClockOffset = 0.0;
        qCInfo(lcMobile).noquote() << QStringLiteral("digi: FT8 / FT4 on %1's time: the device clock is %2 s off (round trip %3 ms)")
                                          .arg(server)
                                          .arg(-correction / 1000.0, 0, 'f', 2)
                                          .arg(delayMs, 0, 'f', 0);
        emit digiChanged();
    });
    connect(m_ntp, &NtpClock::failed, this, [](const QString& reason) {
        qCWarning(lcMobile).noquote() << "digi: time server:" << reason << "- FT8 / FT4 stay on the time they had";
    });
    m_ntpTimer.setInterval(kNtpResyncMs);
    connect(&m_ntpTimer, &QTimer::timeout, this, [this] {
        if (m_digiOn) {
            m_ntp->sync();
        }
    });
}

bool MobileEngine::digiRunning() const
{
    return m_digiOn;
}

bool MobileEngine::digiOwnsTx() const
{
    if (!m_digiOn) {
        return false;
    }
    // No slice known yet (decoding just turned on): as before, theirs.
    const SliceModel* slice = digiSlice();
    return !slice || slice->mode() == QLatin1String("DIGU") || slice->mode() == QLatin1String("DIGL");
}

void MobileEngine::setDigiRunning(bool on)
{
    if (!m_ft8 || on == m_digiOn) {
        return;
    }
    if (!on) {
        digiHalt();
        m_ntpTimer.stop();
        if (m_psk) {
            m_psk->flush();
        }
        if (m_digiProcRestore) {
            m_digiProcRestore = false;
            setProcEnabled(true);
            qCInfo(lcMobile) << "digi: speech processor back on";
        }
    }
    if (on) {
        if (radeActive()) {
            stopRadeBeforeLeaving("FT8 / FT4 decoding");
            QTimer::singleShot(700, this, [this] { widenDigiFilter(); });
        }
        // The TX slice; none yet: the active slice takes TX.
        if (!m_session.radioModel().txSlice() && m_slice) {
            m_slice->setTxSlice(true);
        }
        bindDigiSlice(m_session.radioModel().txSlice() ? m_session.radioModel().txSlice() : m_slice.data());
        // FT8 / FT4 are DIGU / DIGL modes, and a decoder goes with its mode
        // (the user, 2026-11-24: "decodaukset liittyvät aina tiettyihin mode
        // valintoihin muulloin ne eivät voi jäädä päälle"). Decode pressed on
        // a slice in another mode takes that slice to DIGU where it is, as a
        // band button does on its dial frequency; leaving DIGU / DIGL ends
        // decoding again (bindDigiSlice's guard). Before, decoding started
        // on a slice in LSB and stayed there: no decodes, and no PTT.
        if (SliceModel* slice = digiSlice();
            slice && slice->mode() != QLatin1String("DIGU") && slice->mode() != QLatin1String("DIGL")) {
            qCInfo(lcMobile) << "digi: slice" << slice->letter() << "to DIGU for decoding, it was in" << slice->mode();
            const bool active = slice == m_slice.data();
            if (active) {
                armModeAgc();
            }
            slice->setMode(QStringLiteral("DIGU"));
            if (active) {
                applyModeAgc();
            }
            QTimer::singleShot(700, this, [this] { widenDigiFilter(); });
        } else if (digiSlice()) {
            // Already in DIGU / DIGL: a filter left narrow is opened at the
            // start of decoding too (roadmap 173). FreeDV works in DIGU with
            // 750..2250 Hz, the radio keeps that as DIGU's own filter, and
            // DIGU chosen by hand later came up with it: FT8 then heard
            // little outside that part (and its reports came out some 30 dB
            // too high until the decoder measured its noise inside the
            // filter, roadmap 195). Only the start opens it; a filter
            // narrowed while decoding runs is the operator's.
            widenDigiFilter();
        }
        if (!m_ntpSynced.isValid() || m_ntpSynced.elapsed() > kNtpResyncMs) {
            m_ntp->sync();
        }
        m_ntpTimer.start();
    }
    m_digiOn = on;
    // FT8 / FT4 take DIGU / DIGL back from RTTY and PSK.
    if (on) {
        AppSettings::instance().setValue(QStringLiteral("MobileRttyDigital"), QStringLiteral("False"));
        AppSettings::instance().setValue(QStringLiteral("MobileDigiTextMode"), QStringLiteral("RTTY"));
        AppSettings::instance().save();
    }
    updateRttyDecoder();
    qCInfo(lcMobile) << "digi:" << (on ? "decoding on" : "decoding off") << digiProtocol()
                     << "slice" << (digiSlice() ? digiSlice()->letter() : QString());
    if (!on) {
        bindDigiSlice(nullptr);
    }
    syncDigiAudio();
    emit digiChanged();
}

void MobileEngine::syncDigiAudio()
{
    RadioModel& rm = m_session.radioModel();
    const bool run = m_connected && m_digiOn && m_ft8;
    // Which slices decode: every DIGU / DIGL slice, and the TX slice.
    QSet<int> want;
    if (run) {
        for (SliceModel* s : rm.slices()) {
            if (s && (s->mode() == QLatin1String("DIGU") || s->mode() == QLatin1String("DIGL") || s == digiSlice())) {
                want.insert(s->sliceId());
            }
        }
    }
    for (auto it = m_digiDecoders.begin(); it != m_digiDecoders.end();) {
        const std::shared_ptr<DigiDecoder>& d = it->second;
        if (!d->slice || !want.contains(it->first)) {
            d->audio->setEnabled(false);
            d->audio->setSlice(nullptr);
            if (d->slice && d->assignedDax) {
                d->slice->setDaxChannel(d->savedDax);
            }
            qCInfo(lcMobile) << "digi: decoder off for slice" << it->first;
            it = m_digiDecoders.erase(it);
        } else {
            ++it;
        }
    }
    for (int id : std::as_const(want)) {
        if (m_digiDecoders.count(id)) {
            continue;
        }
        SliceModel* slice = rm.slice(id);
        if (!slice) {
            continue;
        }
        auto d = std::make_shared<DigiDecoder>();
        d->slice = slice;
        d->band = QsoLog::bandOf(slice->frequency());
        // A decoder started afresh on another band (a band button restarts
        // decoding: roadmap 271, Ranjith VU2OY; the frequency watch below
        // never sees that change): this slice's decodes from other bands go
        // from the list, as when the band changes under a running decoder.
        {
            const QString band = d->band;
            const qsizetype before = m_digiDecodes.size();
            m_digiDecodes.erase(std::remove_if(m_digiDecodes.begin(), m_digiDecodes.end(),
                                               [id, &band](const QVariant& v) {
                                                   const QVariantMap m = v.toMap();
                                                   return m.value(QStringLiteral("sliceId")).toInt() == id
                                                          && m.value(QStringLiteral("band")).toString() != band;
                                               }),
                                m_digiDecodes.end());
            if (m_digiDecodes.size() != before) {
                qCInfo(lcMobile).noquote() << QStringLiteral("digi: slice %1 decoding on %2: %3 decodes from another band cleared")
                                                  .arg(slice->letter(), band.isEmpty() ? QStringLiteral("no band") : band)
                                                  .arg(before - m_digiDecodes.size());
                emit digiDecodesChanged();
            }
        }
        // Another band: the decodes this slice heard on the old one go from
        // the list (the user: they are from the old band), and the slot being
        // heard is dropped, so audio from the old band is not decoded under
        // the new band's name. The other slices' decodes stay.
        d->bandWatch = connect(slice, &SliceModel::frequencyChanged, this, [this, id] {
            const auto it = m_digiDecoders.find(id);
            if (it == m_digiDecoders.end() || !it->second->slice) {
                return;
            }
            DigiDecoder& dec = *it->second;
            const QString band = QsoLog::bandOf(dec.slice->frequency());
            if (band == dec.band) {
                return;
            }
            dec.band = band;
            dec.ft8->resetAudio();
            // Hound belongs to the Fox's frequency: another band ends it.
            if (m_digiHound && dec.slice == digiSlice()) {
                setDigiHound(false);
                setDigiStatus(tr("Hound off: the band changed"));
            }
            // A station waited for is waited for on its spot's band.
            if (!m_digiWaitCalls.isEmpty() && dec.slice == digiSlice() && band != m_digiWaitBand) {
                digiEndWait(tr("%1 no longer waited for: the band changed").arg(m_digiWaitCalls.join(QStringLiteral(", "))));
            }
            const qsizetype before = m_digiDecodes.size();
            m_digiDecodes.erase(std::remove_if(m_digiDecodes.begin(), m_digiDecodes.end(),
                                               [id, &band](const QVariant& v) {
                                                   const QVariantMap m = v.toMap();
                                                   return m.value(QStringLiteral("sliceId")).toInt() == id
                                                          && m.value(QStringLiteral("band")).toString() != band;
                                               }),
                                m_digiDecodes.end());
            qCInfo(lcMobile).noquote() << QStringLiteral("digi: slice %1 to %2: %3 decodes from the old band cleared")
                                              .arg(dec.slice->letter(), band.isEmpty() ? QStringLiteral("no band") : band)
                                              .arg(before - m_digiDecodes.size());
            if (m_digiDecodes.size() != before) {
                emit digiDecodesChanged();
            }
        });
        // Its own DAX channel, so the other slices' audio is not mixed in
        // (without one the decoder hears every audible slice; a new slice
        // can come with the channel of the slice it was made from, and two
        // slices on one channel are mixed too). The old one comes back when
        // the decoder goes.
        QSet<int> used;
        for (SliceModel* other : rm.slices()) {
            if (other && other != slice) {
                used.insert(other->daxChannel());
            }
        }
        if (slice->daxChannel() < 1 || slice->daxChannel() > 8 || used.contains(slice->daxChannel())) {
            for (int ch = 1; ch <= 8; ++ch) {
                if (!used.contains(ch)) {
                    d->savedDax = slice->daxChannel();
                    slice->setDaxChannel(ch);
                    d->assignedDax = true;
                    break;
                }
            }
        }
        d->ft8 = std::make_unique<Ft8Engine>();
        d->ft8->setProtocol(digiSliceIsFt4(slice) ? Ft8Engine::Protocol::Ft4 : Ft8Engine::Protocol::Ft8);
        d->ft8->setRunning(true);
        d->audio = std::make_unique<DecoderAudioModel>(rm, DecoderAudioModel::Consumer::Rtty);
        connect(d->audio.get(), &DecoderAudioModel::pcmReady, d->ft8.get(), &Ft8Engine::feed);
        connect(d->audio.get(), &DecoderAudioModel::sourceReset, d->ft8.get(), &Ft8Engine::resetAudio);
        connect(d->ft8.get(), &Ft8Engine::decoded, this, [this, id](const QVector<Ft8Engine::Decode>& decodes, qint64 slotMs) {
            SliceModel* sl = m_session.radioModel().slice(id);
            const QString my = digiMyCall();
            // This slice's own protocol (roadmap 96), not the TX's.
            const auto dit = m_digiDecoders.find(id);
            const Ft8Engine* engine = dit != m_digiDecoders.end() && dit->second->ft8 ? dit->second->ft8.get() : m_ft8.get();
            const qint64 slotLen = qint64(engine->slotSeconds() * 1000);
            const QString utc = QDateTime::fromMSecsSinceEpoch(slotMs, QTimeZone::UTC).toString(QStringLiteral("HHmmss"));
            const QString band = sl ? QsoLog::bandOf(sl->frequency()) : QString();
            const QString modeKey = engine->protocol() == Ft8Engine::Protocol::Ft4 ? QStringLiteral("FT4") : QStringLiteral("FT8");
            QVariantList list;
            for (const Ft8Engine::Decode& dec : decodes) {
                const Ft8Engine::Parsed p = Ft8Engine::parse(dec.text);
                // A Fox's DXpedition message is to two Hounds: the report's
                // and the RR73's.
                const bool toMe = !my.isEmpty() && (p.to == my || p.rr73To == my);
                list.append(QVariantMap{{QStringLiteral("utc"), utc},
                                        {QStringLiteral("snr"), dec.snr},
                                        {QStringLiteral("dt"), QString::number(dec.dt, 'f', 1)},
                                        {QStringLiteral("freq"), int(std::lround(dec.freq))},
                                        {QStringLiteral("text"), dec.text},
                                        {QStringLiteral("call"), p.de},
                                        {QStringLiteral("cq"), p.cq},
                                        {QStringLiteral("toMe"), toMe},
                                        {QStringLiteral("hl"), digiHighlight(p.de, p.cq, toMe, band, modeKey)},
                                        {QStringLiteral("hls"), digiHighlightChain(p.de, p.cq, toMe, band, modeKey)},
                                        {QStringLiteral("newDxcc"), digiNewDxcc(p.de, p.cq, band)},
                                        {QStringLiteral("newCall"), digiNewCall(p.de, p.cq, band)},
                                        {QStringLiteral("sliceId"), id},
                                        {QStringLiteral("slice"), sl ? sl->letter() : QString()},
                                        {QStringLiteral("band"), band},
                                        {QStringLiteral("protocol"), modeKey},
                                        {QStringLiteral("slotOdd"), (slotMs / slotLen) % 2 == 1},
                                        {QStringLiteral("slotMs"), slotMs}});
            }
            // The device clock: a busy slot's median DT, smoothed.
            if (decodes.size() >= 4) {
                std::vector<double> dts;
                for (const Ft8Engine::Decode& dec : decodes) {
                    dts.push_back(dec.dt);
                }
                std::nth_element(dts.begin(), dts.begin() + dts.size() / 2, dts.end());
                const double median = dts[dts.size() / 2];
                const bool wasWarn = m_digiClockKnown && std::abs(m_digiClockOffset) > 0.8;
                m_digiClockOffset = m_digiClockKnown ? 0.7 * m_digiClockOffset + 0.3 * median : median;
                m_digiClockKnown = true;
                const bool warn = std::abs(m_digiClockOffset) > 0.8;
                if (warn != wasWarn) {
                    qCInfo(lcMobile).noquote() << QStringLiteral("digi: clock offset %1 s").arg(m_digiClockOffset, 0, 'f', 2);
                    emit digiChanged();
                }
            }
            qCInfo(lcMobile).noquote() << QStringLiteral("digi: %1 %2 decodes").arg(utc).arg(list.size())
                                       << "slice" << (sl ? sl->letter() : QString::number(id));
            for (const QVariant& v : std::as_const(list)) {
                const QVariantMap m = v.toMap();
                qCDebug(lcMobile).noquote() << QStringLiteral("digi: %1 %2 %3 %4 %5")
                                                   .arg(utc)
                                                   .arg(m.value(QStringLiteral("snr")).toInt(), 3)
                                                   .arg(m.value(QStringLiteral("dt")).toString())
                                                   .arg(m.value(QStringLiteral("freq")).toInt(), 4)
                                                   .arg(m.value(QStringLiteral("text")).toString());
            }
            // PSK Reporter: every station heard by its own call (not <hashed>),
            // at the dial frequency plus the audio offset.
            if (m_pskReporterOn && m_psk && sl && !my.isEmpty() && myGrid().size() >= 4) {
                // The rig (the connected radio's model) and the antenna
                // typed in Setup › FTx (roadmap 507).
                m_psk->setReceiver(my, myGrid(), QStringLiteral("OksaSDR %1").arg(appVersion()), pskReporterRig(),
                                   pskReporterAntenna());
                const double sign = sl->mode() == QLatin1String("DIGL") ? -1.0 : 1.0;
                for (const Ft8Engine::Decode& dec : decodes) {
                    const Ft8Engine::Parsed p = Ft8Engine::parse(dec.text);
                    // A hashed call known here was heard in full before; a
                    // Fox's DXpedition message names it by a 10-bit hash only,
                    // which may be another station's.
                    if (p.de.isEmpty() || p.dxped || p.de == my) {
                        continue;
                    }
                    const qint64 hz = qint64(std::llround(sl->frequency() * 1e6 + sign * dec.freq));
                    m_psk->addSpot(p.de, Ft8Engine::isGrid(p.extra) ? p.extra : QString(), hz, dec.snr, modeKey);
                }
            }
            handleDigiDecodes(list, slotMs);
            digiSwapMessage();
        });
        d->audio->setSlice(slice);
        d->audio->setEnabled(true);
        // A member function: Qt::UniqueConnection refuses a lambda (this was
        // never connected).
        connect(slice, &SliceModel::modeChanged, this, &MobileEngine::syncDigiAudioLater, Qt::UniqueConnection);
        connect(slice, &QObject::destroyed, this, [this] { QTimer::singleShot(0, this, &MobileEngine::syncDigiAudio); });
        d->ft8->setTag(QStringLiteral("%1 ch%2").arg(slice->letter()).arg(slice->daxChannel()));
        qCInfo(lcMobile) << "digi: decoder on for slice" << slice->letter() << "DAX channel" << slice->daxChannel();
        m_digiDecoders.emplace(id, d);
        // The decoder counts its reports against the noise inside this
        // slice's receive filter (roadmap 195), now and as the filter or the
        // sideband changes.
        d->filterWatch = connect(slice, &SliceModel::filterChanged, this, [this, id] { digiPassband(id); });
        d->sidebandWatch = connect(slice, &SliceModel::modeChanged, this, [this, id] { digiPassband(id); });
        digiPassband(id);
    }
}

// The slice's receive filter as the decoder hears it: the passband in the
// audio, Hz above the carrier in DIGU and below it in DIGL.
void MobileEngine::digiPassband(int sliceId)
{
    const auto it = m_digiDecoders.find(sliceId);
    if (it == m_digiDecoders.end() || !it->second->slice || !it->second->ft8) {
        return;
    }
    const SliceModel* slice = it->second->slice;
    const bool lower = slice->mode() == QLatin1String("DIGL");
    it->second->ft8->setPassband(lower ? -slice->filterHigh() : slice->filterLow(),
                                 lower ? -slice->filterLow() : slice->filterHigh());
}

QString MobileEngine::dxccKey(const DxccEntity* e)
{
    if (!e) {
        return {};
    }
    // cty.dat marks its WAE-only areas with '*' (Sicily, Shetland ...): no
    // DXCC entities of their own, the code table has them under theirs.
    const QString prefix = e->primaryPrefix.startsWith(QLatin1Char('*')) ? e->primaryPrefix.mid(1) : e->primaryPrefix;
    const int code = adifDxccForPrefix(prefix);
    return code > 0 ? QString::number(code) : QStringLiteral("p:") + prefix;
}

int MobileEngine::confirmedDxccCount(int* notCurrent) const
{
    if (m_wkDirty) {
        const_cast<MobileEngine*>(this)->rebuildWorked();
    }
    // The codes of today's entities: the table's (made from cty.dat).
    static const QSet<int> current = [] {
        QSet<int> codes;
        for (const AdifDxcc& e : kAdifDxcc) {
            codes.insert(e.code);
        }
        return codes;
    }();
    int now = 0, other = 0;
    for (const QString& key : m_cfmDxcc) {
        bool isCode = false;
        const int code = key.toInt(&isCode);
        (!isCode || current.contains(code) ? now : other) += 1;
    }
    if (notCurrent) {
        *notCurrent = other;
    }
    return now;
}

void MobileEngine::rebuildWorked()
{
    // The logs read back are the first radio's engine's (413 a).
    const MobileEngine& logs = m_first ? *m_first : *this;
    m_wkCallBandMode.clear();
    m_wkCall.clear();
    m_wkCallBand.clear();
    m_wkDxcc.clear();
    m_wkDxccBand.clear();
    m_cfmDxcc.clear();
    m_cfmDxccBand.clear();
    m_wkCallGroup.clear();
    m_wkDxccGroup.clear();
    m_cfmCallGroup.clear();
    m_cfmDxccGroup.clear();
    m_cfmCallBandMode.clear();
    m_cfmCall.clear();
    m_wkCont.clear();
    m_wkContBand.clear();
    m_wkZone.clear();
    m_wkZoneBand.clear();
    m_wkParks.clear();
    // The app's own log and the logbook's QSOs read back (sets: a contact
    // in both counts once).
    const auto add = [this](const QsoEntry& q) {
        const QString& call = q.call;
        const QString& band = q.band;
        const QString& mode = q.submode.isEmpty() ? q.mode : q.submode;
        m_wkCallBandMode.insert(call + QLatin1Char('|') + band + QLatin1Char('|') + mode);
        if (q.confirmed) {
            m_cfmCallBandMode.insert(call + QLatin1Char('|') + band + QLatin1Char('|') + mode);
            m_cfmCall.insert(call);
            m_cfmCall.insert(call + QLatin1Char('|') + band);
        }
        m_wkCall.insert(call);
        // Roadmap 274: the parks hunted, from any band and mode.
        if (!q.parks.isEmpty()) {
            for (const QString& ref : q.parks.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                m_wkParks.insert(ref);
            }
        }
        m_wkCallBand.insert(call + QLatin1Char('|') + band);
        const DxccEntity* e = m_cty ? m_cty->entityForCallsign(call) : nullptr;
        // Roadmap 320: the entity by the source's own DXCC code where the
        // QSO has one (LoTW gives it for every confirmation), else by the
        // callsign.
        const QString dxcc = q.dxcc > 0 ? QString::number(q.dxcc) : dxccKey(e);
        // Issue 43: by CW, phone and digital. A contact whose mode is not
        // known counts for all three, so that it never makes a DXCC look new.
        QString group = knownModeGroup(q.mode);
        if (group.isEmpty()) {
            group = knownModeGroup(q.submode);
        }
        static const QStringList kGroups = {QStringLiteral("CW"), QStringLiteral("PHONE"), QStringLiteral("DATA")};
        for (const QString& g : group.isEmpty() ? kGroups : QStringList{group}) {
            const QString rest = QLatin1Char('|') + band + QLatin1Char('|') + g;
            m_wkCallGroup.insert(call + rest);
            if (q.confirmed) {
                m_cfmCallGroup.insert(call + rest);
            }
            if (!dxcc.isEmpty()) {
                m_wkDxccGroup.insert(dxcc + rest);
                if (q.confirmed) {
                    m_cfmDxccGroup.insert(dxcc + rest);
                }
            }
        }
        if (!dxcc.isEmpty()) {
            m_wkDxcc.insert(dxcc);
            m_wkDxccBand.insert(dxcc + QLatin1Char('|') + band);
            // Roadmap 5: confirmed (LoTW or a card) for New DXCC's other meaning.
            if (q.confirmed) {
                m_cfmDxcc.insert(dxcc);
                m_cfmDxccBand.insert(dxcc + QLatin1Char('|') + band);
            }
        }
        if (!e) {
            return;
        }
        const int zone = q.cqz > 0 ? q.cqz : e->cqZone;
        m_wkCont.insert(e->continent);
        m_wkContBand.insert(e->continent + QLatin1Char('|') + band);
        m_wkZone.insert(QString::number(zone));
        m_wkZoneBand.insert(QString::number(zone) + QLatin1Char('|') + band);
    };
    for (const QsoEntry& q : m_qsoLog->entries()) {
        add(q);
    }
    for (const QsoEntry& q : logs.m_knownQsos) {
        add(q);
    }
    for (const QsoEntry& q : logs.m_qrzKnown) {
        add(q);
    }
    for (const QsoEntry& q : logs.m_fileKnown) {
        add(q);
    }
    // The logs filed away by New log (roadmap 244): worked before still.
    for (const QsoEntry& q : logs.m_pastKnown) {
        add(q);
    }
    // Roadmap 5: LoTW's confirmations (worked as well).
    for (const QsoEntry& q : logs.m_lotwKnown) {
        add(q);
    }
    m_wkLogParks = int(m_wkParks.size());
    m_wkParks.unite(m_hunterLogParks);
    m_wkParks.unite(m_potaHuntedParks);
    m_wkDirty = false;
}

QString MobileEngine::workedAudit(const QString& call, const QString& band, const QString& modeKey)
{
    const QVariantMap info = workedInfo(call);
    return QStringLiteral("%1 %2 %3: highlight %4 (colours: %10), newcall %5, worked %6, dupe %7 (own log %8, read back %9)")
        .arg(call.toUpper(), band, modeKey, digiHighlight(call, true, false, band, modeKey))
        .arg(digiNewCall(call, true, band))
        .arg(info.value(QStringLiteral("worked")).toInt())
        .arg(info.value(QStringLiteral("dupe")).toBool() ? QStringLiteral("yes") : QStringLiteral("no"))
        .arg(m_qsoLog->count())
        .arg(m_knownQsos.size() + m_qrzKnown.size() + m_fileKnown.size() + m_pastKnown.size() + m_lotwKnown.size())
        .arg(digiHighlightChain(call, true, false, band, modeKey).join(QLatin1Char(' ')));
}

QString MobileEngine::digiHighlight(const QString& call, bool cq, bool toMe, const QString& band, const QString& modeKey)
{
    // The decode's kind for the app's own logic (Auto's picks, the Show
    // filter): the first of the chain, leaving out the colour-only kinds
    // (roadmap 389) so a worked-before CQ stays "b4" and a new mode "cq".
    for (const QString& k : digiHighlightChain(call, cq, toMe, band, modeKey)) {
        if (k != QLatin1String("newmode") && k != QLatin1String("confirmed")) {
            return k;
        }
    }
    return {};
}

QStringList MobileEngine::digiHighlightChain(const QString& call, bool cq, bool toMe, const QString& band, const QString& modeKey)
{
    // Every kind the decode is, in WSJT-X's order of priority (its
    // DecodeHighlightingModel): my call; for a CQ a new continent, CQ zone
    // or DXCC (overall, then on the band), a new call (overall, then on the
    // band); the kinds WSJT-X has not (roadmap 389, Eddie K3CU): a new mode
    // (worked on this band in another mode), confirmed (worked in this band
    // and mode, confirmed by LoTW or a card), worked before (this band and
    // mode); last any CQ. The list takes the colour of the first kind that
    // has one, as WSJT-X skips a kind switched off.
    if (toMe) {
        return {QStringLiteral("mycall")};
    }
    if (!cq || call.isEmpty()) {
        return {};
    }
    if (m_wkDirty) {
        rebuildWorked();
    }
    QStringList out;
    const QString b = band.toLower();
    if (const DxccEntity* e = m_cty ? m_cty->entityForCallsign(call) : nullptr) {
        const QString zone = QString::number(e->cqZone);
        if (!m_wkCont.contains(e->continent)) {
            out << QStringLiteral("continent");
        }
        if (!m_wkContBand.contains(e->continent + QLatin1Char('|') + b)) {
            out << QStringLiteral("continentBand");
        }
        if (!m_wkZone.contains(zone)) {
            out << QStringLiteral("cqzone");
        }
        if (!m_wkZoneBand.contains(zone + QLatin1Char('|') + b)) {
            out << QStringLiteral("cqzoneBand");
        }
        // Roadmap 5: New DXCC can mean not confirmed (LoTW or a card).
        const bool cfm = newDxccConfirmed();
        const QString dxcc = dxccKey(e);
        if (!(cfm ? m_cfmDxcc : m_wkDxcc).contains(dxcc)) {
            out << QStringLiteral("dxcc");
        }
        if (!(cfm ? m_cfmDxccBand : m_wkDxccBand).contains(dxcc + QLatin1Char('|') + b)) {
            out << QStringLiteral("dxccBand");
        }
    }
    const QString c = call.toUpper();
    if (!m_wkCall.contains(c)) {
        out << QStringLiteral("newcall");
    }
    if (!m_wkCallBand.contains(c + QLatin1Char('|') + b)) {
        out << QStringLiteral("newcallBand");
    } else if (!m_wkCallBandMode.contains(c + QLatin1Char('|') + b + QLatin1Char('|') + modeKey)) {
        out << QStringLiteral("newmode");
    } else {
        if (m_cfmCallBandMode.contains(c + QLatin1Char('|') + b + QLatin1Char('|') + modeKey)) {
            out << QStringLiteral("confirmed");
        }
        out << QStringLiteral("b4");
    }
    out << QStringLiteral("cq");
    return out;
}

int MobileEngine::digiNewCall(const QString& call, bool cq, const QString& band)
{
    // Apart from the highlight, which a new DXCC, continent or zone outranks.
    if (!cq || call.isEmpty()) {
        return 0;
    }
    if (m_wkDirty) {
        rebuildWorked();
    }
    const QString c = call.toUpper();
    if (!m_wkCall.contains(c)) {
        return 2;
    }
    return m_wkCallBand.contains(c + QLatin1Char('|') + band.toLower()) ? 0 : 1;
}

int MobileEngine::digiNewDxcc(const QString& call, bool cq, const QString& band)
{
    // Apart from the highlight, which a new continent or zone outranks.
    if (!cq || call.isEmpty() || !m_cty) {
        return 0;
    }
    if (m_wkDirty) {
        rebuildWorked();
    }
    const DxccEntity* e = m_cty->entityForCallsign(call);
    if (!e) {
        return 0;
    }
    const bool cfm = newDxccConfirmed();   // roadmap 5
    const QString dxcc = dxccKey(e);
    if (!(cfm ? m_cfmDxcc : m_wkDxcc).contains(dxcc)) {
        return 2;
    }
    return (cfm ? m_cfmDxccBand : m_wkDxccBand).contains(dxcc + QLatin1Char('|') + band.toLower()) ? 0 : 1;
}

void MobileEngine::setDigiFilter(const QString& filter)
{
    static const QStringList known{QStringLiteral("all"), QStringLiteral("cq"), QStringLiteral("pota"), QStringLiteral("new"), QStringLiteral("dxcc"),
                                   QStringLiteral("newcall")};
    if (filter == m_digiFilter || !known.contains(filter)) {
        return;
    }
    m_digiFilter = filter;
    AppSettings::instance().setValue(QStringLiteral("MobileDigiFilter"), filter);
    AppSettings::instance().save();
    emit digiFilterChanged();
}

bool MobileEngine::digiListScroll() const
{
    return AppSettings::instance().value(QStringLiteral("MobileDigiListScroll"), QStringLiteral("False")).toString()
        == QLatin1String("True");
}

bool MobileEngine::digiListScrollChosen() const
{
    return AppSettings::instance().contains(QStringLiteral("MobileDigiListScroll"));
}

void MobileEngine::setDigiListScroll(bool on)
{
    // Saved also when it is the stored value's default: the choice made
    // stands over the phone's default (roadmap 193).
    if (on == digiListScroll() && digiListScrollChosen()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileDigiListScroll"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    emit digiListScrollChanged();
}

void MobileEngine::bindDigiSlice(SliceModel* slice)
{
    if (slice == m_digiSlice.data()) {
        return;
    }
    for (const QMetaObject::Connection& c : std::as_const(m_digiSliceConnections)) {
        disconnect(c);
    }
    m_digiSliceConnections.clear();
    m_digiSlice = slice;
    // The TX in the TX slice's own protocol (roadmap 96).
    if (slice && m_ft8) {
        const Ft8Engine::Protocol p = digiSliceIsFt4(slice) ? Ft8Engine::Protocol::Ft4 : Ft8Engine::Protocol::Ft8;
        if (m_ft8->protocol() != p) {
            if (m_digiState != QLatin1String("idle")) {
                digiHalt();
            }
            if (m_digiHound && p == Ft8Engine::Protocol::Ft4) {
                setDigiHound(false);
            }
            m_ft8->setProtocol(p);
            qCInfo(lcMobile).noquote() << "digi: TX in" << digiTxProtocol() << "(slice" << slice->letter() << ")";
        }
    }
    if (slice) {
        m_digiSliceConnections.append(connect(slice, &SliceModel::frequencyChanged, this, &MobileEngine::digiChanged));
        m_digiSliceConnections.append(connect(slice, &SliceModel::modeChanged, this, &MobileEngine::digiChanged));
        // The slice out of DIGU / DIGL (a band the radio remembers in LSB, the
        // mode picked by hand) leaves FT8 / FT4: decoding ends, so PTT and
        // the display come back (a tester in LSB found no PTT).
        m_digiSliceConnections.append(connect(slice, &SliceModel::modeChanged, this, [this, slice] {
            const QString mode = slice->mode();
            if (mode == QLatin1String("DIGU") || mode == QLatin1String("DIGL") || !digiRunning() || radeActive()) {
                return;
            }
            // Once settled: RADE's end restores LSB just before an FTx band
            // button sets DIGU, and the radio's echoes come in that order.
            QTimer::singleShot(1200, this, [this, slice = QPointer<SliceModel>(slice), mode] {
                if (slice && slice == m_digiSlice && digiRunning() && slice->mode() == mode) {
                    qCInfo(lcMobile) << "digi: decoding off: slice" << slice->letter() << "left DIGU / DIGL for" << mode;
                    setDigiRunning(false);
                    // Out of the 4 kHz FT8 view (a voice filter sat mostly
                    // off its edge), once a band change has settled.
                    const double width = std::exchange(m_digiPrevPanBw, 0.0);
                    QTimer::singleShot(500, this, [this, slice, width] {
                        if (slice && m_pan && width > 0.0 && m_pan->bandwidthMhz() <= 0.0045) {
                            m_session.radioModel().requestPanCenter(m_pan->panId(), slice->frequency(), width);
                            qCInfo(lcMobile) << "digi: pan back to" << width * 1000.0 << "kHz";
                        }
                    });
                }
            });
        }));
        m_digiSliceConnections.append(connect(slice, &QObject::destroyed, this, [this] {
            m_digiSliceConnections.clear();
            digiHalt();
            QTimer::singleShot(0, this, &MobileEngine::updateDigiSlice);
            // Roadmap 337: the slice in its place may be in another mode.
            QTimer::singleShot(1500, this, &MobileEngine::endDigiOffDigitalMode);
        }));
        qCInfo(lcMobile) << "digi: TX slice" << slice->letter();
    }
    syncDigiAudio();
    emit digiChanged();
}

void MobileEngine::digiBindActiveSlice()
{
    if (!m_slice || m_slice.data() == m_digiSlice.data()) {
        return;
    }
    // FT8 follows TX: the active slice takes it, and updateDigiSlice binds
    // it when the radio confirms. Bound now too, so a tone set right after
    // lands on this slice.
    digiHalt();
    m_slice->setTxSlice(true);
    bindDigiSlice(m_slice.data());
}

void MobileEngine::updateDigiSlice()
{
    if (!digiRunning()) {
        return;
    }
    SliceModel* tx = m_session.radioModel().txSlice();
    if (!tx || tx == m_digiSlice.data()) {
        // Roadmap 346: the slices made again (back from the background, a
        // profile): the old one is gone before the new one comes, and the new
        // one may come as the TX slice already, with no change to signal it.
        // Looked at again once it is in (onSliceAdded asks too).
        if (!tx && !m_digiSlice) {
            QTimer::singleShot(1500, this, [this] {
                if (digiRunning() && !m_digiSlice && m_session.radioModel().txSlice()) {
                    updateDigiSlice();
                }
            });
        }
        return;
    }
    // TX moved (the badge, another client, a profile): FT8 goes with it,
    // and a QSO under way on the old slice ends.
    if (m_digiState != QLatin1String("idle") || m_digiTransmitting) {
        digiHalt();
    }
    bindDigiSlice(tx);
    // Roadmap 337: a slice of another mode here ends decoding (once settled).
    QTimer::singleShot(1200, this, &MobileEngine::endDigiOffDigitalMode);
}

// Roadmap 337 (Larry Averbeck W9FLA): decoding goes with its slice to another
// one (TX moved to a voice slice; a Global profile, which gives the radio new
// slices: the old one goes, a new one comes up in the profile's mode). A
// slice that arrives in another mode ends decoding, as leaving DIGU / DIGL
// does: bindDigiSlice's watch acts only on a change, so FT4 had cycled on
// through a whole CW session. Called once settled: a profile's slices get
// their modes in the radio's next status lines.
void MobileEngine::endDigiOffDigitalMode()
{
    if (!digiRunning() || radeActive()) {
        return;
    }
    SliceModel* slice = digiSlice();
    if (!slice) {
        return;
    }
    const QString mode = slice->mode();
    if (mode.isEmpty() || mode == QLatin1String("DIGU") || mode == QLatin1String("DIGL")) {
        return;
    }
    qCInfo(lcMobile) << "digi: decoding off: slice" << slice->letter() << "arrived in" << mode;
    setDigiRunning(false);
}

bool MobileEngine::digiSliceIsFt4(const SliceModel* slice) const
{
    if (!slice) {
        return m_ft8 && m_ft8->protocol() == Ft8Engine::Protocol::Ft4;
    }
    if (const auto it = m_sliceFt4.constFind(slice->sliceId()); it != m_sliceFt4.cend()) {
        return it.value();
    }
    // On a protocol's dial frequency (within 200 Hz, the nearer one): that
    // protocol (7.0475 FT4, 7.074 FT8); elsewhere the last one chosen.
    // Roadmap 504 (Vesa OH6HPS): within 1 kHz, 80 m's band memory at 3.5745
    // CW (500 Hz under FT4's 3.575, 1.5 kHz over FT8's 3.573) turned FT8
    // decoding into FT4 at a band button; a dial is an exact frequency.
    const double mhz = slice->frequency();
    double nearest = 0.0002;
    int found = -1;
    for (const BandFreq& b : kBandFreqs) {
        if (b.ft8 > 0.0 && std::abs(mhz - b.ft8) < nearest) {
            nearest = std::abs(mhz - b.ft8);
            found = 0;
        }
        if (b.ft4 > 0.0 && std::abs(mhz - b.ft4) < nearest) {
            nearest = std::abs(mhz - b.ft4);
            found = 1;
        }
    }
    if (found >= 0) {
        return found == 1;
    }
    return AppSettings::instance().value(QStringLiteral("MobileDigiProtocol"), QStringLiteral("FT8")).toString()
        == QLatin1String("FT4");
}

QString MobileEngine::digiProtocol() const
{
    return digiSliceIsFt4(m_slice ? m_slice.data() : digiSlice()) ? QStringLiteral("FT4") : QStringLiteral("FT8");
}

QString MobileEngine::digiTxProtocol() const
{
    return m_ft8 && m_ft8->protocol() == Ft8Engine::Protocol::Ft4 ? QStringLiteral("FT4") : QStringLiteral("FT8");
}

// FT8 / FT4 for the active slice (roadmap 96: FT8 on one slice and FT4 on
// another at once); the TX follows it when that slice is the TX slice.
void MobileEngine::setDigiProtocol(const QString& protocol)
{
    if (!m_ft8) {
        return;
    }
    const bool ft4 = protocol == QLatin1String("FT4");
    SliceModel* target = m_slice ? m_slice.data() : digiSlice();
    if (target && digiSliceIsFt4(target) == ft4 && m_sliceFt4.contains(target->sliceId())) {
        return;
    }
    const Ft8Engine::Protocol p = ft4 ? Ft8Engine::Protocol::Ft4 : Ft8Engine::Protocol::Ft8;
    if (target) {
        m_sliceFt4.insert(target->sliceId(), ft4);
        // Roadmap 345 (the user, 2026-12-08): on a band's dial the other
        // protocol's dial of the same band follows (40 m: 7.074 FT8 <->
        // 7.0475 FT4), as WSJT-X's frequency list does. A slice elsewhere
        // (a DXpedition's own frequency, a voice mode) stays, and a band
        // without the other protocol (160 m has no FT4) too; 60 m's two are
        // the same frequency.
        const QString mode = target->mode();
        if (mode == QLatin1String("DIGU") || mode == QLatin1String("DIGL")) {
            const double mhz = target->frequency();
            for (const BandFreq& b : kBandFreqs) {
                const double from = ft4 ? b.ft8 : b.ft4;
                const double to = ft4 ? b.ft4 : b.ft8;
                if (from > 0.0 && to > 0.0 && std::abs(mhz - from) < 0.0005) {
                    target->tuneAndRecenter(to);
                    qCInfo(lcMobile).noquote() << "digi:" << protocol << "on" << b.band << "at" << to << "MHz";
                    break;
                }
            }
        }
    }
    if (!target || target == digiSlice()) {
        digiHalt();
        if (m_digiHound && ft4) {
            setDigiHound(false);  // FT8's DXpedition mode only
        }
        m_ft8->setProtocol(p);
    }
    for (auto& [id, d] : m_digiDecoders) {
        if (!target || id == target->sliceId()) {
            d->ft8->setProtocol(p);
            d->ft8->resetAudio();
        }
    }
    qCInfo(lcMobile).noquote() << "digi:" << protocol << "on slice" << (target ? target->letter() : QStringLiteral("-"));
    AppSettings::instance().setValue(QStringLiteral("MobileDigiProtocol"), protocol);
    AppSettings::instance().save();
    // That slice's decodes of the other protocol go.
    const int before = m_digiDecodes.size();
    m_digiDecodes.erase(std::remove_if(m_digiDecodes.begin(), m_digiDecodes.end(),
                                       [target](const QVariant& v) {
                                           return !target || v.toMap().value(QStringLiteral("sliceId")).toInt() == target->sliceId();
                                       }),
                        m_digiDecodes.end());
    if (m_digiDecodes.size() != before) {
        emit digiDecodesChanged();
    }
    emit digiChanged();
    emit slicesChanged();
}

// Roadmap 281 (Alexander DL5VZ, QO-100): with this on, FTx never moves TX
// by itself: an answer to a station heard on another slice is sent from the
// TX slice (at this app's TX audio offset, as any answer), and a band
// picked on the Digi tab leaves TX where it is. The operator still moves TX
// by hand (Make TX slice, split). The TX slice's tag shows a lock.
bool MobileEngine::ftxKeepTx() const
{
    return AppSettings::instance().value(QStringLiteral("MobileFtxKeepTx")).toString() == QLatin1String("1");
}

void MobileEngine::setFtxKeepTx(bool on)
{
    if (on == ftxKeepTx()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileFtxKeepTx"), on ? QStringLiteral("1") : QStringLiteral("0"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "digi: keep TX on the TX slice" << (on ? "on" : "off");
    emit digiChanged();
    emit slicesChanged();
}

// Roadmap 507: the antenna as typed (60 characters at most), and the rig
// as "FlexRadio" and the radio's model, both sent with the receiver record.
QString MobileEngine::pskReporterAntenna() const
{
    return AppSettings::instance().value(QStringLiteral("MobilePskAntenna")).toString();
}

void MobileEngine::setPskReporterAntenna(const QString& text)
{
    const QString t = text.simplified().left(60);
    if (t == pskReporterAntenna()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobilePskAntenna"), t);
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "pskreporter: antenna" << (t.isEmpty() ? QStringLiteral("(none)") : t);
    emit digiChanged();
}

QString MobileEngine::pskReporterRig() const
{
    const QString model = m_session.radioModel().model().trimmed();
    return model.isEmpty() ? QString() : QStringLiteral("FlexRadio %1").arg(model);
}

void MobileEngine::setPskReporter(bool on)
{
    if (on == m_pskReporterOn) {
        return;
    }
    m_pskReporterOn = on;
    if (!on && m_psk) {
        m_psk->flush();  // what was heard so far still goes
    }
    AppSettings::instance().setValue(QStringLiteral("MobilePskReporter"), on ? QStringLiteral("1") : QStringLiteral("0"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "pskreporter:" << (on ? "on" : "off");
    emit digiChanged();
}

QString MobileEngine::pskReporterStatus() const
{
    if (!m_pskReporterOn || !m_psk) {
        return {};
    }
    if (digiMyCall().isEmpty()) {
        return tr("Needs the radio's callsign (Radio Setup).");
    }
    if (myGrid().size() < 4) {
        return tr("Needs your grid (Radio Setup › Logging › My grid, or the radio's GPS).");
    }
    return tr("%1 stations reported, %2 waiting (sent every 5 minutes)").arg(m_psk->spotsSent()).arg(m_psk->spotsQueued());
}

void MobileEngine::setDigiAutoCq(bool on)
{
    if (on == m_digiAutoCq) {
        return;
    }
    m_digiAutoCq = on;
    AppSettings::instance().setValue(QStringLiteral("MobileDigiAutoCq"), on ? QStringLiteral("1") : QStringLiteral("0"));
    AppSettings::instance().save();
    emit digiChanged();
}

void MobileEngine::setDigiAutoAnswer(bool on)
{
    if (on == m_digiAutoAnswer) {
        return;
    }
    if (on) {
        if (digiMyCall().isEmpty()) {
            setLastError(tr("Set the radio's callsign first (Radio Setup)."));
            return;
        }
        if (txLockRefuses("Answer CQ")) {
            return;
        }
        if (m_digiHound) {
            setLastError(tr("Answer CQ is off in Hound mode: tap the Fox to call it."));
            return;
        }
        noteOperator();
        m_digiAutoTried.clear();
        if (!digiRunning()) {
            setDigiRunning(true);
        }
    }
    m_digiAutoAnswer = on;
    qCInfo(lcMobile) << "digi: Answer CQ" << (on ? "on" : "off");
    if (m_digiState == QLatin1String("idle")) {
        setDigiStatus(on ? tr("Answer CQ: waiting for a CQ") : tr("Answer CQ off"));
        return;
    }
    emit digiChanged();
}

void MobileEngine::setDigiPresenceMin(int minutes)
{
    minutes = std::clamp(minutes, 1, 60);
    if (minutes == m_digiPresenceMin) {
        return;
    }
    m_digiPresenceMin = minutes;
    AppSettings::instance().setValue(QStringLiteral("MobileDigiPresenceMin"), minutes);
    AppSettings::instance().save();
    emit digiChanged();
}

void MobileEngine::setDigiAnswerCalls(int calls)
{
    calls = std::clamp(calls, kAutoAnswerCallsMin, kAutoAnswerCallsMax);
    if (calls == m_digiAnswerCalls) {
        return;
    }
    m_digiAnswerCalls = calls;
    AppSettings::instance().setValue(QStringLiteral("MobileDigiAnswerCalls"), calls);
    AppSettings::instance().save();
    qCInfo(lcMobile) << "digi: Answer CQ calls per station" << calls;
    emit digiChanged();
}

void MobileEngine::setDigiSkipTx1(bool on)
{
    if (on == m_digiSkipTx1) {
        return;
    }
    m_digiSkipTx1 = on;
    AppSettings::instance().setValue(QStringLiteral("MobileDigiSkipTx1"), on ? QStringLiteral("1") : QStringLiteral("0"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "digi: a CQ answered with" << (on ? "the report (Skip Tx1)" : "the grid");
    emit digiChanged();
}

void MobileEngine::setDigiHound(bool on)
{
    if (on == m_digiHound) {
        return;
    }
    if (on) {
        if (digiTxProtocol() != QLatin1String("FT8")) {
            setLastError(tr("Hound is FT8 only (WSJT-X's FT8 DXpedition mode)."));
            return;
        }
        if (digiMyCall().isEmpty()) {
            setLastError(tr("Set the radio's callsign first (Radio Setup)."));
            return;
        }
        // Our own CQ or QSO ends, and Answer CQ: a Hound only calls the Fox.
        digiHalt();
        if (!digiRunning()) {
            setDigiRunning(true);
        }
        m_digiHoundPrevHz = m_digiTxHz;
    } else if (m_digiState != QLatin1String("idle")) {
        digiHalt();
    }
    m_digiHound = on;
    m_digiHoundFox.clear();
    m_digiHoundCallMs = 0;
    m_digiHoundRrpts = 0;
    m_digiHoundCallHz = 0;
    // Off: the TX Hz FT8 had before Hound (the calling Hz and the Fox's
    // frequency were Hound's own), saved again in case a drag changed it.
    if (!on && m_digiHoundPrevHz > 0) {
        const int prev = m_digiHoundPrevHz;
        m_digiHoundPrevHz = 0;
        setDigiTxHz(prev);
    }
    SliceModel* slice = digiSlice();
    qCInfo(lcMobile) << "digi: Hound" << (on ? "on" : "off");
    if (!on) {
        setDigiStatus(tr("Hound off"));
        return;
    }
    // DXpedition mode never runs on the FT8 calling frequencies (WSJT-X's
    // rule): a Fox announces its own.
    bool calling = false;
    if (slice) {
        for (const BandFreq& b : kBandFreqs) {
            calling = calling || std::abs(slice->frequency() - b.ft8) < 0.0005;
        }
    }
    QString status = calling ? tr("Hound on, but this is the FT8 calling frequency: a Fox works on its own announced "
                                  "frequency. Tune there, then tap the Fox's CQ or a message from it.")
                             : tr("Hound on: tap the Fox's CQ or a message from it to call it.");
    // WSJT-X's Fox queues a nonstandard call ("<C8K> OH6OKSA") and sends it
    // the report, but finds the Hound of an R report by a call pattern
    // without brackets (DecodedText::deCallAndGrid), so "C8K <OH6OKSA> R-13"
    // matches no Hound and the Fox repeats the report until it gives up (C8K
    // on the air 2026-11-10). A compound call (with "/") is matched by the
    // Fox's compound loop.
    const QString my = digiMyCall();
    if (!Ft8Engine::isStandardCall(my) && !my.contains(QLatin1Char('/'))) {
        status += QLatin1Char(' ')
                  + tr("Note: a WSJT-X Fox answers a nonstandard call such as %1 but does not read its R report, so the "
                       "QSO does not complete.").arg(my);
    }
    setDigiStatus(status);
}

void MobileEngine::setDigiHoundAllHz(bool on)
{
    if (on == m_digiHoundAllHz) {
        return;
    }
    m_digiHoundAllHz = on;
    emit digiChanged();
}

void MobileEngine::noteOperator()
{
    m_operatorMs = QDateTime::currentMSecsSinceEpoch();
    if (!m_first && m_peer) {   // the presses come to the first radio's engine (413 a)
        m_peer->m_operatorMs = m_operatorMs;
    }
}

bool MobileEngine::digiOperatorAway() const
{
    return QDateTime::currentMSecsSinceEpoch() - m_operatorMs > qint64(m_digiPresenceMin) * 60 * 1000;
}

int MobileEngine::digiPresenceLeft() const
{
    const qint64 left = m_operatorMs + qint64(m_digiPresenceMin) * 60 * 1000 - QDateTime::currentMSecsSinceEpoch();
    return int(std::max<qint64>(0, left / 1000));
}

bool MobileEngine::digiFilterPasses(const QVariantMap& row) const
{
    // As the list's Show filter (DigiControls.qml).
    const bool cq = row.value(QStringLiteral("cq")).toBool();
    if (m_digiFilter == QLatin1String("cq")) {
        return cq;
    }
    if (m_digiFilter == QLatin1String("pota")) {
        return cq && row.value(QStringLiteral("text")).toString().simplified().toUpper().startsWith(QLatin1String("CQ POTA "));
    }
    if (m_digiFilter == QLatin1String("new")) {
        static const QStringList kNew{QStringLiteral("continent"), QStringLiteral("continentBand"), QStringLiteral("cqzone"),
                                      QStringLiteral("cqzoneBand"),  QStringLiteral("dxcc"),          QStringLiteral("dxccBand")};
        return kNew.contains(row.value(QStringLiteral("hl")).toString());
    }
    if (m_digiFilter == QLatin1String("dxcc")) {
        return row.value(QStringLiteral("newDxcc")).toInt() > 0;
    }
    if (m_digiFilter == QLatin1String("newcall")) {
        return row.value(QStringLiteral("newCall")).toInt() > 0;
    }
    return true;
}

void MobileEngine::digiAutoAnswerPick(const QVariantList& decodes)
{
    const auto stop = [this](const QString& why) {
        m_digiAutoAnswer = false;
        setDigiStatus(tr("Answer CQ off: %1").arg(why));
    };
    if (digiOperatorAway()) {
        stop(tr("no touch on the app for %n min (the presence limit)", nullptr, m_digiPresenceMin));
        return;
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        stop(other);
        return;
    }
    if (txLocked()) {
        stop(tr("transmit is locked (SB) again"));
        return;
    }
    if (!transmitAvailable()) {
        stop(transmitUnavailableReason());
        return;
    }
    const QString my = digiMyCall();
    const int txId = digiSlice() ? digiSlice()->sliceId() : -1;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (auto it = m_digiAutoTried.begin(); it != m_digiAutoTried.end();) {
        it = now - it.value() > kAutoRetryMs ? m_digiAutoTried.erase(it) : std::next(it);
    }
    const DxccEntity* me = m_cty ? m_cty->entityForCallsign(my) : nullptr;
    const QString myCont = me ? me->continent : QString();
    // WSJT-X's highlight order: the rarest first, then the strongest.
    static const QStringList kRank{QStringLiteral("continent"),  QStringLiteral("continentBand"), QStringLiteral("cqzone"),
                                   QStringLiteral("cqzoneBand"), QStringLiteral("dxcc"),          QStringLiteral("dxccBand"),
                                   QStringLiteral("newcall"),    QStringLiteral("newcallBand"),   QStringLiteral("cq")};
    static const QStringList kContinents{QStringLiteral("AF"), QStringLiteral("AN"), QStringLiteral("AS"), QStringLiteral("EU"),
                                         QStringLiteral("NA"), QStringLiteral("OC"), QStringLiteral("SA")};
    static const QStringList kAnyone{QStringLiteral("POTA"), QStringLiteral("SOTA"), QStringLiteral("WWFF"), QStringLiteral("IOTA"),
                                     QStringLiteral("QRP")};
    int best = -1;
    int bestRank = 0;
    int bestSnr = 0;
    int cqs = 0;
    for (int i = 0; i < decodes.size() && i < m_digiDecodes.size(); ++i) {
        const QVariantMap d = decodes.at(i).toMap();
        if (!d.value(QStringLiteral("cq")).toBool() || d.value(QStringLiteral("sliceId"), txId).toInt() != txId) {
            continue;
        }
        const QString text = d.value(QStringLiteral("text")).toString().simplified().toUpper();
        const Ft8Engine::Parsed p = Ft8Engine::parse(text);
        if (p.de.isEmpty() || p.de == my) {
            continue;
        }
        ++cqs;
        const QString hl = d.value(QStringLiteral("hl")).toString();
        if (hl == QLatin1String("b4") || m_digiAutoTried.contains(p.de) || !digiFilterPasses(d)) {
            continue;
        }
        // A CQ to some (CQ DX, CQ EU, CQ POTA) only where we are them;
        // contest CQs (CQ TEST, CQ WW) want contest messages, not these.
        const QStringList t = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (t.size() >= 4 || (t.size() == 3 && !Ft8Engine::isGrid(t.at(2)))) {
            const QString to = t.at(1);
            if (kContinents.contains(to)) {
                if (to != myCont) {
                    continue;
                }
            } else if (to == QLatin1String("DX")) {
                const DxccEntity* them = m_cty ? m_cty->entityForCallsign(p.de) : nullptr;
                if (!them || myCont.isEmpty() || them->continent == myCont) {
                    continue;
                }
            } else if (!kAnyone.contains(to)) {
                continue;
            }
        }
        const qsizetype rank = kRank.indexOf(hl);
        const int r = rank < 0 ? int(kRank.size()) : int(rank);
        const int snr = d.value(QStringLiteral("snr")).toInt();
        if (best < 0 || r < bestRank || (r == bestRank && snr > bestSnr)) {
            best = i;
            bestRank = r;
            bestSnr = snr;
        }
    }
    if (best < 0) {
        const QString waiting = tr("Answer CQ: waiting for a CQ");
        if (m_digiStatus != waiting) {
            setDigiStatus(waiting);
        }
        return;
    }
    const QVariantMap d = decodes.at(best).toMap();
    const QString call = Ft8Engine::parse(d.value(QStringLiteral("text")).toString()).de;
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: Answer CQ picked %1 (%2, %3 dB) of %4 CQs")
                                      .arg(call, d.value(QStringLiteral("hl")).toString())
                                      .arg(bestSnr)
                                      .arg(cqs);
    m_digiAutoTried.insert(call, now);
    // A station waited for (roadmap 224) stays waited for through Answer
    // CQ's own QSOs; only a row tapped by hand ends the wait.
    const QStringList waitCalls = m_digiWaitCalls;
    digiAnswer(best);
    m_digiWaitCalls = waitCalls;
    if (m_digiState == QLatin1String("answer") && m_digiDx == call) {
        m_digiAutoQso = true;
        setDigiStatus(tr("Answer CQ: calling %1, %2 calls at most").arg(call).arg(m_digiAnswerCalls));
    }
}

QString MobileEngine::digiAfterRr73() const
{
    const QString v = AppSettings::instance().value(QStringLiteral("MobileDigiAfterRr73"), QStringLiteral("send73")).toString();
    return v == QLatin1String("end") ? v : QStringLiteral("send73");
}

void MobileEngine::setDigiAfterRr73(const QString& value)
{
    const QString v = value == QLatin1String("end") ? value : QStringLiteral("send73");
    if (v == digiAfterRr73()) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileDigiAfterRr73"), v);
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "digi: after RR73:" << (v == QLatin1String("end") ? "end the QSO" : "send 73");
    emit digiChanged();
}

void MobileEngine::setDigiCqParity(const QString& parity)
{
    if (parity == m_digiCqParity
        || !QStringList{QStringLiteral("auto"), QStringLiteral("even"), QStringLiteral("odd")}.contains(parity)) {
        return;
    }
    m_digiCqParity = parity;
    AppSettings::instance().setValue(QStringLiteral("MobileDigiCqParity"), parity);
    AppSettings::instance().save();
    // A CQ under way moves to that slot from the next one.
    if (m_digiState == QLatin1String("cq") && m_digiDx.isEmpty() && parity != QLatin1String("auto")) {
        m_digiTxParity = parity == QLatin1String("odd") ? 1 : 0;
    }
    emit digiChanged();
}

namespace {

// What FT8 / FT4 carry after CQ: 1-4 letters or 3 digits (ft8_lib's
// CQ_a[bcd] and CQ_nnn, as WSJT-X's "CQ DX").
QString cqTargetFrom(const QString& text)
{
    static const QRegularExpression re(QStringLiteral("^([A-Z]{1,4}|[0-9]{3})$"));
    const QString t = text.trimmed().toUpper();
    return re.match(t).hasMatch() ? t : QString();
}

} // namespace

void MobileEngine::setDigiCqTarget(const QString& target)
{
    const QString t = target.isEmpty() ? QString() : cqTargetFrom(target);
    if (t == m_digiCqTarget || (!t.isEmpty() && !m_digiCqTargets.contains(t))) {
        return;
    }
    m_digiCqTarget = t;
    AppSettings::instance().setValue(QStringLiteral("MobileDigiCqTarget"), t);
    AppSettings::instance().save();
    // A CQ under way sends the new one from its next transmission.
    if (m_digiState == QLatin1String("cq") && m_digiDx.isEmpty()) {
        m_digiTxMsg = digiMessage(QStringLiteral("cq"));
    }
    emit digiChanged();
}

bool MobileEngine::digiCqDirectable() const
{
    return Ft8Engine::isStandardCall(digiMyCall());
}

bool MobileEngine::addDigiCqTarget(const QString& target)
{
    const QString t = cqTargetFrom(target);
    if (t.isEmpty()) {
        return false;
    }
    if (!m_digiCqTargets.contains(t)) {
        m_digiCqTargets.append(t);
        AppSettings::instance().setValue(QStringLiteral("MobileDigiCqTargets"), m_digiCqTargets.join(QLatin1Char(',')));
        AppSettings::instance().save();
    }
    setDigiCqTarget(t);
    emit digiChanged();
    return true;
}

void MobileEngine::removeDigiCqTarget(const QString& target)
{
    if (!m_digiCqTargets.removeOne(target)) {
        return;
    }
    AppSettings::instance().setValue(QStringLiteral("MobileDigiCqTargets"), m_digiCqTargets.join(QLatin1Char(',')));
    AppSettings::instance().save();
    if (m_digiCqTarget == target) {
        setDigiCqTarget(QString());
    }
    emit digiChanged();
}

void MobileEngine::digiInjectDecodes(QVariantList rows)
{
    const int txId = digiSlice() ? digiSlice()->sliceId() : -1;
    for (QVariant& v : rows) {
        QVariantMap m = v.toMap();
        if (!m.contains(QStringLiteral("sliceId"))) {
            m.insert(QStringLiteral("sliceId"), txId);
        }
        v = m;
    }
    handleDigiDecodes(rows, Ft8Engine::nowMs());
    digiSwapMessage();
}

bool MobileEngine::digiHoundHandle(const QVariantMap& d)
{
    const QString my = digiMyCall();
    if (my.isEmpty() || m_digiHoundFox.isEmpty()) {
        return false;
    }
    // While calling or in the QSO; after the calls stopped, a report from
    // the Fox's queue for three minutes (WSJT-X answers it even with Enable
    // Tx off).
    const bool active = m_digiState != QLatin1String("idle");
    if (!active && (m_digiHoundCallMs == 0 || QDateTime::currentMSecsSinceEpoch() - m_digiHoundCallMs > kHoundLateMs)) {
        return false;
    }
    const Ft8Engine::Parsed p = Ft8Engine::parse(d.value(QStringLiteral("text")).toString());
    // Only a Fox sends a DXpedition message; else its own call.
    const bool fromFox = p.dxped || (!p.de.isEmpty() && baseCall(p.de) == baseCall(m_digiHoundFox));
    if (!fromFox) {
        return false;
    }
    const bool rr73 = (p.dxped && p.rr73To == my)
                      || (!p.dxped && p.to == my && (p.extra == QLatin1String("RR73") || p.extra == QLatin1String("RRR")));
    if (rr73) {
        // The QSO is complete (the Fox logged it): logged here too, and
        // the transmission stops at once, one under way included.
        if (m_digiDx.isEmpty()) {
            m_digiDx = baseCall(m_digiHoundFox);
        }
        digiLogQso();
        const QString fox = m_digiHoundFox;
        const bool logged = m_digiLogged;
        digiHalt();
        if (m_digiHoundCallHz > 0) {
            m_digiTxHz = m_digiHoundCallHz;
        }
        m_digiHoundCallMs = 0;  // done: a later message is not answered
        qCInfo(lcMobile).noquote() << "digi: Hound RR73 from" << fox << (logged ? "logged" : "not logged");
        setDigiStatus(logged ? tr("Hound: RR73 from %1, QSO logged").arg(fox) : tr("Hound: RR73 from %1").arg(fox));
        return true;
    }
    if (p.to == my && Ft8Engine::isReport(p.extra) && !p.extra.startsWith(QLatin1Char('R'))) {
        digiHoundReply(d.value(QStringLiteral("freq")).toInt(), p.extra, d.value(QStringLiteral("snr")).toInt());
        return true;
    }
    return false;
}

void MobileEngine::digiHoundReply(int foxHz, const QString& report, int snr)
{
    if (m_digiState == QLatin1String("idle")) {
        // The Fox's queue reached us after our calls had stopped.
        if (txLockRefuses("answering the Fox")) {
            return;
        }
        m_digiState = QStringLiteral("answer");
        m_digiDx = baseCall(m_digiHoundFox);
        m_digiLogged = false;
        m_digiEndAfterTx = false;
        m_digiTxParity = 1;
    }
    // R+report (Tx3) with the Fox's strength as we hear it, on the
    // frequency it called us on (WSJT-X's hound_reply).
    m_digiRptRcvd = report;
    m_digiRptSent = digiReport(snr);
    m_digiRxHz = foxHz;
    m_digiHoundRrpts = 0;
    m_digiTries = 0;
    m_digiTxMsg = digiMessage(QStringLiteral("rreport"));
    qCInfo(lcMobile).noquote() << "digi: Hound report" << report << "from" << m_digiHoundFox << "at" << foxHz << "Hz";
    setDigiStatus(tr("Hound: report %1 from %2; R%3 goes at %4 Hz").arg(report, m_digiHoundFox, m_digiRptSent).arg(foxHz));
}

bool MobileEngine::digiNoReports() const
{
    return !m_digiDx.isEmpty() && !m_digiDx.startsWith(QLatin1Char('<')) && !Ft8Engine::isStandardCall(digiMyCall())
           && !Ft8Engine::isStandardCall(m_digiDx);
}

void MobileEngine::digiFinishQso(const QString& status)
{
    // With Keep CQ on, a QSO that answered our CQ goes straight back to CQ
    // in the same slot.
    if (m_digiAutoCq && m_digiFromCq) {
        if (digiOperatorAway()) {
            digiEnd(tr("%1; Keep CQ stopped: no touch on the app for %n min (the presence limit)", nullptr, m_digiPresenceMin)
                        .arg(status));
            return;
        }
        const int parity = m_digiTxParity;
        digiCallCq();
        m_digiTxParity = parity;
        setDigiStatus(tr("%1; calling CQ").arg(status));
        return;
    }
    digiEnd(status);
}

void MobileEngine::setDigiTxLevelDb(int db)
{
    db = std::clamp(db, -20, 0);
    if (db == m_digiTxLevelDb) {
        return;
    }
    m_digiTxLevelDb = db;
    AppSettings::instance().setValue(QStringLiteral("MobileDigiTxLevelDb"), db);
    AppSettings::instance().save();
    emit digiChanged();
}

void MobileEngine::setDigiTxHz(int hz)
{
    hz = std::clamp(hz, 200, 3000);
    if (hz == m_digiTxHz) {
        return;
    }
    m_digiTxHz = hz;
    // A drag sets it many times a second: saved once it settles.
    if (!m_digiTxHzSavePending) {
        m_digiTxHzSavePending = true;
        QTimer::singleShot(800, this, [this] {
            m_digiTxHzSavePending = false;
            AppSettings::instance().setValue(QStringLiteral("MobileDigiTxHz"), m_digiTxHz);
            AppSettings::instance().save();
        });
    }
    emit digiChanged();
}

QVariantMap MobileEngine::digi() const
{
    return {{QStringLiteral("state"), m_digiState},
            {QStringLiteral("dx"), m_digiDx},
            {QStringLiteral("clockOffset"), m_digiClockOffset},
            {QStringLiteral("lastTxW"), m_digiLastTxW},
            {QStringLiteral("lastTxSwr"), m_digiLastTxSwr},
            {QStringLiteral("clockWarn"), m_digiClockKnown && std::abs(m_digiClockOffset) > 0.8},
            // The time server's correction (seconds) and its name; none yet: "".
            {QStringLiteral("clockCorrection"), Ft8Engine::clockCorrectionMs() / 1000.0},
            {QStringLiteral("clockServer"), m_digiClockServer},
            // Where the other station is heard (WSJT-X's green RX mark): the
            // QSO's station, or while calling CQ our own TX audio frequency.
            // Always shown, as WSJT-X's: the last station worked stays
            // marked after the QSO; none yet, or calling CQ, our own TX Hz.
            {QStringLiteral("rxHz"), m_digiRxHz > 0 ? m_digiRxHz : m_digiTxHz},
            {QStringLiteral("txMsg"), m_digiTxMsg},
            {QStringLiteral("status"), m_digiStatus},
            // The stations called when heard (roadmap 224, 378); "": none.
            {QStringLiteral("waitFor"), m_digiWaitCalls.join(QStringLiteral(" · "))},
            {QStringLiteral("waitForList"), m_digiWaitCalls},
            {QStringLiteral("transmitting"), m_digiTransmitting},
            {QStringLiteral("parity"), m_digiTxParity == 1 ? QStringLiteral("odd") : QStringLiteral("even")},
            {QStringLiteral("slotSeconds"), m_ft8 ? m_ft8->slotSeconds() : 15.0},
            {QStringLiteral("myCall"), digiMyCall()},
            {QStringLiteral("sliceMhz"), digiSlice() ? digiSlice()->frequency() : 0.0},
            {QStringLiteral("sliceMode"), digiSlice() ? digiSlice()->mode() : QString()},
            {QStringLiteral("sliceLetter"), digiSlice() ? digiSlice()->letter() : QString()},
            {QStringLiteral("sliceActive"), digiSlice() == m_slice.data()}};
}

QVariantList MobileEngine::digiFrequencies() const
{
    const bool ft4 = digiProtocol() == QLatin1String("FT4");
    QVariantList out;
    for (const BandFreq& b : kBandFreqs) {
        const double mhz = ft4 ? b.ft4 : b.ft8;
        if (mhz > 0.0) {
            out.append(QVariantMap{{QStringLiteral("band"), QString::fromLatin1(b.band)}, {QStringLiteral("mhz"), mhz}});
        }
    }
    return out;
}

QString MobileEngine::digiMyCall() const
{
    return m_session.radioModel().callsign().trimmed().toUpper();
}

QString MobileEngine::digiReport(int snr) const
{
    return QString::asprintf("%+03d", std::clamp(snr, -30, 30));
}

QString MobileEngine::digiMessage(const QString& kind) const
{
    const QString my = digiMyCall();
    const QString dx = m_digiDx;
    const bool standard = Ft8Engine::isStandardCall(my);
    const QString grid = myGrid().left(4).toUpper();
    const QString myGrid4 = grid.size() == 4 ? QStringLiteral(" ") + grid : QString();
    if (kind == QLatin1String("cq")) {
        // A direction only with a standard call: a nonstandard one's CQ is
        // a type 4 message, which has no room for it (as in WSJT-X).
        if (standard && !m_digiCqTarget.isEmpty()) {
            return QStringLiteral("CQ %1 %2%3").arg(m_digiCqTarget, my, myGrid4);
        }
        return standard ? QStringLiteral("CQ %1%2").arg(my, myGrid4) : QStringLiteral("CQ %1").arg(my);
    }
    if (kind == QLatin1String("call")) {
        return standard ? QStringLiteral("%1 %2%3").arg(dx, my, myGrid4) : QStringLiteral("<%1> %2").arg(dx, my);
    }
    if (kind == QLatin1String("report")) {
        return QString::fromLatin1(standard ? "%1 %2 %3" : "%1 <%2> %3").arg(dx, my, m_digiRptSent);
    }
    if (kind == QLatin1String("rreport")) {
        return QString::fromLatin1(standard ? "%1 %2 R%3" : "%1 <%2> R%3").arg(dx, my, m_digiRptSent);
    }
    if (kind == QLatin1String("rr73")) {
        return QString::fromLatin1(standard ? "%1 %2 RR73" : "<%1> %2 RR73").arg(dx, my);
    }
    return QString::fromLatin1(standard ? "%1 %2 73" : "<%1> %2 73").arg(dx, my);
}

void MobileEngine::setDigiStatus(const QString& status)
{
    m_digiStatus = status;
    qCInfo(lcMobile).noquote() << "digi:" << status;
    emit digiChanged();
}

double MobileEngine::ftxDialForSpot(double mhz, const QString& named, QString* protocol) const
{
    const bool ft8Named = named == QLatin1String("FT8");
    const bool ft4Named = named == QLatin1String("FT4");
    if (!named.isEmpty() && !ft8Named && !ft4Named) {
        return 0.0;
    }
    // The window above each dial (FT8 / FT4 use 200-3000 Hz audio); the
    // closest dial below wins (80 m's FT8 and FT4 windows overlap).
    double best = 0.0;
    QString bestProto;
    for (const BandFreq& b : kBandFreqs) {
        const std::pair<double, const char*> dials[] = {{b.ft8, "FT8"}, {b.ft4, "FT4"}};
        for (const auto& [dial, proto] : dials) {
            if (dial <= 0.0 || mhz < dial - 1e-7 || mhz > dial + 0.0031) {
                continue;
            }
            if ((ft8Named && QLatin1String(proto) != QLatin1String("FT8"))
                || (ft4Named && QLatin1String(proto) != QLatin1String("FT4"))) {
                continue;
            }
            if (best <= 0.0 || dial > best) {
                best = dial;
                bestProto = QString::fromLatin1(proto);
            }
        }
    }
    if (best <= 0.0 && (ft8Named || ft4Named)) {
        // Off the usual frequencies (a DXpedition's F/H dial, 14.090): the
        // kHz below the spot, the signal within the audio band.
        best = std::floor(mhz * 1000.0 + 1e-6) / 1000.0;
        bestProto = named;
    }
    if (protocol) {
        *protocol = bestProto;
    }
    return best;
}

void MobileEngine::digiTune(double mhz)
{
    if (!m_slice || mhz <= 0.0) {
        return;
    }
    // Another band than this slice's panadapter's other slices: a
    // panadapter of its own first (roadmap 92), then this again there.
    if (const QString band = BandSettings::bandForFrequency(mhz);
        band != BandSettings::bandForFrequency(m_slice->frequency())
        && moveSliceToOwnPan(band, [this, mhz] { digiTune(mhz); })) {
        return;
    }
    // FT8 / FT4 instead of RADE: RADE ends first (its mute and DIGU / DIGL
    // out of the old band's memory, decoding free to start).
    stopRadeBeforeLeaving("change to FT8 / FT4");
    // A band picked on the Digi tab works on the active slice, which takes
    // TX (FT8 follows the TX slice); with Keep TX on the TX slice (281) TX
    // stays where it is.
    if (ftxKeepTx() && m_session.radioModel().txSlice()) {
        qCInfo(lcMobile) << "digi: band on slice" << m_slice->letter() << ", TX kept on"
                         << m_session.radioModel().txSlice()->letter();
    } else if (digiRunning()) {
        digiBindActiveSlice();
    } else if (!m_slice->isTxSlice()) {
        m_slice->setTxSlice(true);
    }
    armModeAgc();
    m_slice->setMode(QStringLiteral("DIGU"));
    applyModeAgc();  // also when it was in DIGU already
    // Usually another band: the pan moves with it (a plain tune outside the
    // pan is refused by the radio).
    m_slice->tuneAndRecenter(mhz);
    qCInfo(lcMobile) << "digi: tuned" << mhz << "MHz DIGU";
    // Once the radio has the mode: a filter too narrow for FT8 opens. The
    // filter and the zoom below go to the slice tuned here, not to the one
    // active when the timer fires: several pans set up one after another
    // (a pan selected, a band, the next pan within a second) zoomed the
    // next pan and left each tuned one centred on its dial, its audio band
    // half off the display (the user, 2026-12-18, four FT8 slices on the
    // Windows preview: "ei keskity kuuntelualue slaissiin ... ne jäävät
    // piiloon").
    const QPointer<SliceModel> tuned(m_slice.data());
    QTimer::singleShot(700, this, [this, tuned] {
        if (tuned) {
            widenDigiFilter(tuned.data());
        }
    });
    // A band picked on the Digi tab means FT8 / FT4: decoding starts.
    if (!digiRunning() && !radeActive()) {
        setDigiRunning(true);
        // On this slice, whose TX the radio has not confirmed yet: bound to
        // the old TX slice, a CQ pressed meanwhile stopped when the move
        // came through.
        bindDigiSlice(m_slice.data());
    }
    // Then the audio band fills the display, once the pan has followed.
    QTimer::singleShot(800, this, [this, tuned] {
        if (tuned) {
            digiZoomSlice(tuned.data());
        }
    });
    // A tap on a spot asked for a call to its station (roadmap 224): now
    // that the slice is on the spot's band, in DIGU and decoding. (A call
    // left over from a tune that never came here is too old to mean it.)
    if (!m_digiSpotCall.isEmpty()) {
        const QString spotted = std::exchange(m_digiSpotCall, QString());
        if (QDateTime::currentMSecsSinceEpoch() - m_digiSpotCallMs < 15000) {
            digiCallSpotted(spotted, QsoLog::bandOf(mhz));
        }
    }
}

// FT8 / FT4 decode across about 200-3000 Hz: a filter left narrower (RADE's
// 750-2250 Hz, a voice width) opens to the full band.
void MobileEngine::widenDigiFilter(SliceModel* slice)
{
    SliceModel* s = slice ? slice : digiSlice() ? digiSlice() : m_slice.data();
    if (!s) {
        return;
    }
    const int lo = s->filterLow();
    const int hi = s->filterHigh();
    if (s->mode() == QLatin1String("DIGU") && (lo > 300 || hi < 2700)) {
        s->setFilterWidth(0, 3000);
    } else if (s->mode() == QLatin1String("DIGL") && (hi < -300 || lo > -2700)) {
        s->setFilterWidth(-3000, 0);
    } else {
        return;
    }
    qCInfo(lcMobile) << "digi: filter" << lo << hi << "too narrow for FT8 / FT4: opened to 3000 Hz";
}

QVector<int> MobileEngine::digiHeardFreqs(int parity) const
{
    QVector<int> heard;
    if (!m_ft8) {
        return heard;
    }
    const int txId = digiSlice() ? digiSlice()->sliceId() : -1;
    const qint64 slotLen = qint64(m_ft8->slotSeconds() * 1000);
    const qint64 since = Ft8Engine::nowMs() - 4 * slotLen;
    for (const QVariant& v : std::as_const(m_digiDecodes)) {
        const QVariantMap d = v.toMap();
        if (d.value(QStringLiteral("hl")) == QLatin1String("tx") || d.value(QStringLiteral("sliceId"), txId).toInt() != txId
            || d.value(QStringLiteral("slotMs")).toLongLong() < since) {
            continue;
        }
        if (parity >= 0 && int(d.value(QStringLiteral("slotOdd")).toBool()) != parity) {
            continue;
        }
        heard.append(d.value(QStringLiteral("freq")).toInt());
    }
    return heard;
}

int MobileEngine::digiBestFreeHz(const QVector<int>& heard, int lowest, int width, int* gapOut) const
{
    // Each candidate's distance to the nearest signal (a signal is its
    // tone plus the mode's width); the largest wins, the nearest to the
    // current TX on a tie.
    int best = m_digiTxHz;
    int bestGap = -1;
    for (int c = lowest; c + width <= 2800; c += 5) {
        int gap = 3000;
        for (int f : std::as_const(heard)) {
            const int d = c + width <= f ? f - (c + width) : (f + width <= c ? c - (f + width) : 0);
            gap = std::min(gap, d);
        }
        // Also clear of the band's ends.
        gap = std::min({gap, c - lowest + 50, 2800 - (c + width) + 50});
        if (gap > bestGap || (gap == bestGap && std::abs(c - m_digiTxHz) < std::abs(best - m_digiTxHz))) {
            bestGap = gap;
            best = c;
        }
    }
    if (gapOut) {
        *gapOut = bestGap;
    }
    return best;
}

void MobileEngine::digiFindFreeTx()
{
    if (!m_ft8) {
        return;
    }
    // The slot CQ goes out in, when chosen: stations there are the ones a
    // transmission would sit on top of.
    // A Hound calls in the odd slot, at 1000 Hz and up, among the other
    // Hounds there.
    const int parity = m_digiHound                              ? 1
                       : m_digiCqParity == QLatin1String("even") ? 0
                       : m_digiCqParity == QLatin1String("odd")  ? 1
                                                                 : -1;
    const int lowest = m_digiHound ? 1000 : 200;
    const int width = digiTxProtocol() == QLatin1String("FT4") ? 90 : 50;
    if (parity >= 0) {
        const QVector<int> heard = digiHeardFreqs(parity);
        if (heard.isEmpty()) {
            setDigiStatus(tr("No stations heard in the last minute: TX stays at %1 Hz").arg(m_digiTxHz));
            return;
        }
        int gap = 0;
        const int best = digiBestFreeHz(heard, lowest, width, &gap);
        setDigiTxHz(best);
        qCInfo(lcMobile) << "digi: free TX" << best << "Hz, clear by" << gap << "Hz of" << heard.size() << "signals";
        setDigiStatus(tr("TX moved to %1 Hz, %2 Hz clear of the %3 signals heard").arg(best).arg(gap).arg(heard.size()));
        return;
    }
    // Roadmap 497 (Vesa OH6HPS): CQ slot Auto: each period apart, as a full
    // band often has a gap in one period that the two together hide; the
    // best pair of frequency and period wins, and CQ then goes out in it.
    const QVector<int> even = digiHeardFreqs(0);
    const QVector<int> odd = digiHeardFreqs(1);
    if (even.isEmpty() && odd.isEmpty()) {
        setDigiStatus(tr("No stations heard in the last minute: TX stays at %1 Hz").arg(m_digiTxHz));
        return;
    }
    int gapEven = 0, gapOdd = 0;
    const int bestEven = digiBestFreeHz(even, lowest, width, &gapEven);
    const int bestOdd = digiBestFreeHz(odd, lowest, width, &gapOdd);
    const qint64 slotLen = qint64(m_ft8->slotSeconds() * 1000);
    const int next = int((Ft8Engine::nowMs() / slotLen + 1) % 2);
    int pick = gapEven > gapOdd ? 0 : gapOdd > gapEven ? 1 : -1;
    if (pick < 0) {
        const int dEven = std::abs(bestEven - m_digiTxHz), dOdd = std::abs(bestOdd - m_digiTxHz);
        pick = dEven < dOdd ? 0 : dOdd < dEven ? 1 : next;
    }
    const int best = pick == 0 ? bestEven : bestOdd;
    const int gap = pick == 0 ? gapEven : gapOdd;
    const int count = pick == 0 ? int(even.size()) : int(odd.size());
    setDigiTxHz(best);
    m_digiAutoParity = pick;
    m_digiAutoParityHz = best;
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: free TX %1 Hz in the %2 period, clear by %3 Hz of %4 signals (even: %5 Hz clear at %6, odd: %7 Hz clear at %8)")
                                      .arg(best).arg(pick == 0 ? QStringLiteral("even") : QStringLiteral("odd")).arg(gap).arg(count)
                                      .arg(gapEven).arg(bestEven).arg(gapOdd).arg(bestOdd);
    setDigiStatus(pick == 0 ? tr("TX moved to %1 Hz, even period: %2 Hz clear of the %3 signals heard there").arg(best).arg(gap).arg(count)
                            : tr("TX moved to %1 Hz, odd period: %2 Hz clear of the %3 signals heard there").arg(best).arg(gap).arg(count));
}

void MobileEngine::digiZoom()
{
    // The slice shown (a DIGU / DIGL one), else the TX slice, on its own
    // panadapter: with the TX slice on another panadapter the shown one was
    // moved to the TX slice's frequency (roadmap 92, several panadapters).
    SliceModel* slice = m_slice && (m_slice->mode() == QLatin1String("DIGU") || m_slice->mode() == QLatin1String("DIGL"))
        ? m_slice.data()
        : digiSlice();
    digiZoomSlice(slice);
}

void MobileEngine::digiZoomSlice(SliceModel* slice)
{
    PanadapterModel* pan = slice ? m_session.radioModel().panadapter(slice->panId()) : nullptr;
    if (!slice || !pan) {
        return;
    }
    // 4 kHz around the 0-3 kHz audio band, on its side of the dial.
    const double sign = slice->mode() == QLatin1String("DIGL") ? -1.0 : 1.0;
    double bandwidth = 0.004;
    if (pan->bandwidthLimitsKnown() && pan->minBandwidthMhz() < pan->maxBandwidthMhz()) {
        bandwidth = std::clamp(bandwidth, pan->minBandwidthMhz(), pan->maxBandwidthMhz());
    }
    if (pan->bandwidthMhz() > 0.0045) {
        m_digiPrevPanBw = pan->bandwidthMhz();
    }
    const double center = slice->frequency() + sign * 0.0015;
    qCInfo(lcMobile).noquote() << "digi: zoom: slice" << slice->letter() << "pan" << pan->panId() << "centre"
                               << QString::number(center, 'f', 4) << "MHz," << bandwidth * 1000.0 << "kHz wide";
    m_session.radioModel().requestPanCenter(pan->panId(), center, bandwidth);
}

void MobileEngine::digiCallCq()
{
    const QString my = digiMyCall();
    if (my.isEmpty()) {
        setLastError(tr("Set the radio's callsign first (Radio Setup)."));
        return;
    }
    if (txLockRefuses("CQ")) {
        return;
    }
    if (m_digiHound) {
        setLastError(tr("A Hound does not call CQ: tap the Fox to call it, or turn Hound off."));
        return;
    }
    if (!digiRunning()) {
        setDigiRunning(true);
    }
    // A CQ of our own ends a wait for a spotted station (roadmap 224): one
    // thing at a time, and the operator has chosen this one.
    if (!m_digiWaitCalls.isEmpty()) {
        qCInfo(lcMobile).noquote() << "digi: no longer waiting for" << m_digiWaitCalls.join(QStringLiteral(", ")) << "(a CQ of our own)";
        m_digiWaitCalls.clear();
        m_digiWaitAddedMs.clear();
    }
    const qint64 slotLen = qint64(m_ft8->slotSeconds() * 1000);
    m_digiState = QStringLiteral("cq");
    m_digiDx.clear();
    m_digiRxHz = 0;
    m_digiDxGrid.clear();
    m_digiDxSig.clear();
    m_digiRptSent.clear();
    m_digiRptRcvd.clear();
    m_digiLogged = false;
    m_digiEndAfterTx = false;
    m_digiTxMsg = digiMessage(QStringLiteral("cq"));
    m_digiFromCq = true;
    m_digiAutoQso = false;
    if (m_digiCqParity == QLatin1String("even") || m_digiCqParity == QLatin1String("odd")) {
        m_digiTxParity = m_digiCqParity == QLatin1String("even") ? 0 : 1;
    } else if (m_digiAutoParity >= 0 && m_digiAutoParityHz == m_digiTxHz) {
        // Roadmap 497: the period Free found with this frequency.
        m_digiTxParity = m_digiAutoParity;
        qCInfo(lcMobile) << "digi: CQ in the" << (m_digiTxParity ? "odd" : "even") << "period Free chose";
    } else {
        // Roadmap 497: the period freer at the TX frequency (signals within
        // the mode's width of it in the last four periods); the next to
        // start on a tie, as before.
        const int width = digiTxProtocol() == QLatin1String("FT4") ? 90 : 50;
        const auto near = [&](int parity) {
            int n = 0;
            for (int f : digiHeardFreqs(parity)) {
                if (f + width > m_digiTxHz && f < m_digiTxHz + width) {
                    ++n;
                }
            }
            return n;
        };
        const int nEven = near(0), nOdd = near(1);
        const int next = int((Ft8Engine::nowMs() / slotLen + 1) % 2);
        m_digiTxParity = nEven < nOdd ? 0 : nOdd < nEven ? 1 : next;
        qCInfo(lcMobile).noquote() << QStringLiteral("digi: CQ in the %1 period (at %2 Hz: %3 signals even, %4 odd)")
                                          .arg(m_digiTxParity ? QStringLiteral("odd") : QStringLiteral("even"))
                                          .arg(m_digiTxHz).arg(nEven).arg(nOdd);
    }
    m_digiTries = 0;
    setDigiStatus(tr("Calling CQ"));
}

QString MobileEngine::digiSender(const QString& message) const
{
    return Ft8Engine::parse(message).de;
}

void MobileEngine::digiAnswer(int index)
{
    if (index < 0 || index >= m_digiDecodes.size()) {
        return;
    }
    const QString my = digiMyCall();
    if (my.isEmpty()) {
        setLastError(tr("Set the radio's callsign first (Radio Setup)."));
        return;
    }
    if (txLockRefuses("answering a decode")) {
        return;
    }
    const QVariantMap d = m_digiDecodes.at(index).toMap();
    const Ft8Engine::Parsed p = Ft8Engine::parse(d.value(QStringLiteral("text")).toString());
    if (p.de.isEmpty() || p.de == my || d.value(QStringLiteral("hl")) == QLatin1String("tx")) {
        return;
    }
    // Roadmap 488: a 73 to us ends that QSO; a tap has nothing to send to it
    // (WSJT-X's double-click on a 73 sends nothing either).
    if (!m_digiHound && p.to == my && p.extra == QLatin1String("73")) {
        setDigiStatus(tr("%1 sent 73: that QSO is done").arg(p.de));
        return;
    }
    // A wait for spotted stations (roadmap 224) ends here: this row is one
    // of theirs, or the operator has tapped another station's. (A call the
    // queue itself starts puts the others back, 378.)
    m_digiWaitCalls.clear();
    m_digiWaitAddedMs.clear();
    // Heard on another slice: TX and the display go there (the key waits
    // for the radio to confirm the TX move).
    const int sliceId = d.value(QStringLiteral("sliceId"), -1).toInt();
    SliceModel* heldTx = ftxKeepTx() ? m_session.radioModel().txSlice() : nullptr;
    if (SliceModel* there = m_session.radioModel().slice(sliceId); there && heldTx && there != heldTx) {
        // Roadmap 281: heard on the receive slice, answered from the TX slice.
        if (digiSlice() != heldTx) {
            digiHalt();
            bindDigiSlice(heldTx);
        }
        qCInfo(lcMobile) << "digi: answering a station heard on slice" << there->letter() << "from TX slice"
                         << heldTx->letter() << "(Keep TX on the TX slice)";
    } else if (there && there != digiSlice()) {
        digiHalt();
        there->setTxSlice(true);
        bindDigiSlice(there);
        selectSlice(sliceId);
        QTimer::singleShot(300, this, [this, on = QPointer<SliceModel>(there)] {
            if (on) {
                digiZoomSlice(on.data());
            }
        });
        qCInfo(lcMobile) << "digi: answering on slice" << there->letter();
    }
    if (m_digiHound) {
        // Calling the Fox (WSJT-X's Hound): its base call and ours with the
        // grid (Tx1), in the second (odd) slot, at 1000 Hz or higher (the Fox
        // does not answer calls below). Only a station heard below 1000 Hz
        // (where a Fox transmits), or a CQ.
        if (!p.cq && d.value(QStringLiteral("freq")).toInt() >= 1000) {
            setLastError(tr("Hound: tap the Fox (it transmits below 1000 Hz), not another Hound."));
            return;
        }
        // A directed CQ (CQ EU KH7Z) is for that continent only.
        const QStringList words = d.value(QStringLiteral("text")).toString().simplified().toUpper().split(QLatin1Char(' '));
        static const QStringList kContinents{QStringLiteral("AF"), QStringLiteral("AN"), QStringLiteral("AS"), QStringLiteral("EU"),
                                             QStringLiteral("NA"), QStringLiteral("OC"), QStringLiteral("SA")};
        if (p.cq && words.size() >= 3 && kContinents.contains(words.at(1))) {
            const DxccEntity* me = m_cty ? m_cty->entityForCallsign(my) : nullptr;
            if (me && me->continent != words.at(1)) {
                setLastError(tr("The Fox calls CQ %1 only; you are in %2.").arg(words.at(1), me->continent));
                return;
            }
        }
        if (txLockRefuses("calling the Fox")) {
            return;
        }
        noteOperator();
        m_digiState = QStringLiteral("answer");
        m_digiFromCq = false;
        m_digiAutoQso = false;
        m_digiHoundFox = p.de;
        m_digiDx = baseCall(p.de);
        m_digiRxHz = d.value(QStringLiteral("freq")).toInt();
        m_digiDxGrid = Ft8Engine::isGrid(p.extra) ? p.extra : QString();
        m_digiDxSig.clear();
        m_digiRptSent.clear();
        m_digiRptRcvd.clear();
        m_digiLogged = false;
        m_digiEndAfterTx = false;
        m_digiTimeOn = QDateTime::fromMSecsSinceEpoch(Ft8Engine::nowMs()).toUTC().toString(QStringLiteral("HHmm"));
        m_digiTxParity = 1;
        // Below 1000 Hz: a random Hz up to 2650, so the 50 Hz signal stays
        // inside a radio's TX filter (WSJT-X draws to 3000; its guide notes
        // the 2700 Hz filters).
        if (m_digiTxHz < 1000) {
            m_digiTxHz = QRandomGenerator::global()->bounded(1000, 2651);
        }
        m_digiHoundCallHz = m_digiTxHz;
        m_digiHoundRrpts = 0;
        m_digiHoundCallMs = QDateTime::currentMSecsSinceEpoch();
        m_digiTxMsg = digiMessage(QStringLiteral("call"));
        m_digiTries = 0;
        qCInfo(lcMobile).noquote() << "digi: Hound calling" << m_digiHoundFox << "at" << m_digiTxHz << "Hz";
        setDigiStatus(tr("Hound: calling %1 at %2 Hz, %3 calls (tap it again to keep calling)")
                          .arg(m_digiHoundFox)
                          .arg(m_digiTxHz)
                          .arg(kHoundCalls));
        digiLateStart();
        return;
    }
    m_digiState = QStringLiteral("answer");
    m_digiFromCq = false;
    m_digiAutoQso = false;
    m_digiDx = p.de;
    m_digiRxHz = d.value(QStringLiteral("freq")).toInt();
    m_digiDxGrid = Ft8Engine::isGrid(p.extra) ? p.extra : QString();
    // A park activator (CQ POTA ...): the log gets SIG POTA; the park itself
    // is not in the message.
    m_digiDxSig = p.cq && d.value(QStringLiteral("text")).toString().simplified().toUpper().startsWith(QLatin1String("CQ POTA "))
                      ? QStringLiteral("POTA")
                      : QString();
    m_digiRptSent = digiReport(d.value(QStringLiteral("snr")).toInt());
    m_digiRptRcvd.clear();
    m_digiLogged = false;
    m_digiEndAfterTx = false;
    m_digiTimeOn = QDateTime::fromMSecsSinceEpoch(Ft8Engine::nowMs()).toUTC().toString(QStringLiteral("HHmm"));
    m_digiTxParity = d.value(QStringLiteral("slotOdd")).toBool() ? 0 : 1;
    // They called us: answer with the report; else call them. With two
    // nonstandard calls there is no report: the call, then RR73.
    if (digiNoReports()) {
        m_digiRptSent.clear();
        m_digiTxMsg = digiMessage(p.to == my ? QStringLiteral("rr73") : QStringLiteral("call"));
        if (p.to == my) {
            digiLogQso();
            m_digiEndAfterTx = true;
        }
    } else {
        // Roadmap 336: with Skip Tx1 a CQ is answered with the report at
        // once (its signal's report, as above); the QSO goes on as when the
        // station called us. Hound mode has its own call above. Only with a
        // standard call of our own: a nonstandard one rides the report as a
        // hash (<OH6OKSA>), which a station that has not yet had the call in
        // full shows as <...> and does not answer (on the air 2026-12-06:
        // IU8RFW and EA3GIW, five calls each, no answer); its Tx1 sends the
        // call in full.
        const bool skipTx1 = m_digiSkipTx1 && p.to != my && Ft8Engine::isStandardCall(my);
        if (m_digiSkipTx1 && p.to != my && !skipTx1) {
            qCInfo(lcMobile).noquote() << "digi: Skip Tx1 not used: our call" << my
                                       << "is nonstandard, its first message sends it in full";
        }
        m_digiTxMsg = digiMessage(p.to == my || skipTx1 ? QStringLiteral("report") : QStringLiteral("call"));
        if (skipTx1) {
            qCInfo(lcMobile).noquote() << "digi: Skip Tx1: answering" << m_digiDx << "with the report" << m_digiRptSent;
        }
        // Roadmap 488 (Vesa Laulumaa OH6HPS): a row to us is answered with
        // the message that follows it, as WSJT-X's double-click picks it: a
        // report gets the R-report, an R-report RR73 and RR73 / RRR 73, each
        // closing one logged once (the 10-minute rule in digiLogQso).
        const QString x = p.extra;
        if (p.to == my && Ft8Engine::isReport(x)) {
            if (x.startsWith(QLatin1Char('R'))) {
                m_digiRptRcvd = x.mid(1);
                digiLogQso();
                m_digiTxMsg = digiMessage(QStringLiteral("rr73"));
                m_digiEndAfterTx = true;
            } else {
                m_digiRptRcvd = x;
                m_digiTxMsg = digiMessage(QStringLiteral("rreport"));
            }
        } else if (p.to == my && x == QLatin1String("RR73") && digiAfterRr73() == QLatin1String("end")) {
            // Roadmap 487: a tap on their RR73 logs and ends, nothing sent.
            digiLogQso();
            digiFinishQso(tr("RR73 from %1: QSO logged and ended (no 73)").arg(p.de));
            return;
        } else if (p.to == my && (x == QLatin1String("RR73") || x == QLatin1String("RRR"))) {
            digiLogQso();
            m_digiTxMsg = digiMessage(QStringLiteral("73"));
            m_digiEndAfterTx = true;
        }
        if (p.to == my) {
            qCInfo(lcMobile).noquote() << "digi: tapped" << d.value(QStringLiteral("text")).toString() << "-> sending"
                                       << m_digiTxMsg;
        }
    }
    m_digiTries = 0;
    setDigiStatus(tr("Calling %1").arg(m_digiDx));
    digiLateStart();
}

namespace {
// A call as rows and spots are compared by it: no hash brackets, its base.
QString plainCall(const QString& call)
{
    return baseCall(QString(call).remove(QLatin1Char('<')).remove(QLatin1Char('>')).trimmed().toUpper());
}
}  // namespace

// The newest row the station itself sent (not one to it, not our own) on
// that band, among the first `limit` rows (below 0: all of them) and no
// older than maxAgeMs (0: any age). In Hound mode only a row a Hound may
// answer (the Fox's own, below 1000 Hz, or a CQ). -1: none.
int MobileEngine::digiRowFrom(const QString& call, const QString& band, qint64 maxAgeMs, int limit) const
{
    const qint64 now = Ft8Engine::nowMs();
    const int rows = limit < 0 ? int(m_digiDecodes.size()) : std::min(limit, int(m_digiDecodes.size()));
    int best = -1;
    qint64 bestMs = -1;
    for (int i = 0; i < rows; ++i) {
        const QVariantMap d = m_digiDecodes.at(i).toMap();
        if (d.value(QStringLiteral("hl")) == QLatin1String("tx")) {
            continue;
        }
        QString from = d.value(QStringLiteral("call")).toString();
        if (from.isEmpty()) {
            from = Ft8Engine::parse(d.value(QStringLiteral("text")).toString()).de;
        }
        if (from.isEmpty() || plainCall(from) != call) {
            continue;
        }
        if (!band.isEmpty() && d.value(QStringLiteral("band")).toString() != band) {
            continue;
        }
        const qint64 slotMs = d.value(QStringLiteral("slotMs")).toLongLong();
        if (maxAgeMs > 0 && now - slotMs > maxAgeMs) {
            continue;
        }
        if (m_digiHound && !d.value(QStringLiteral("cq")).toBool() && d.value(QStringLiteral("freq")).toInt() >= 1000) {
            continue;
        }
        if (slotMs > bestMs) {
            best = i;
            bestMs = slotMs;
        }
    }
    return best;
}

// FT8 / FT4: a tap on a station's spot, or Tune on its alert, calls it
// (roadmap 224; the user chasing VK9XY, 2026-11-26: the tap tuned and marked
// the station, and a call took a tap on its row, which a weak station seldom
// gives). Heard in the last two minutes on this band: called at once from
// its latest transmission, exactly as a tap on that row. Not heard: called
// when it next is, since only its own transmission tells which of the two
// periods to answer in. A QSO under way is not broken off: the call waits
// for its end. With transmit locked or not to be had, the tap tunes and
// marks as before and no call is asked for.
void MobileEngine::digiCallSpotted(const QString& spotted, const QString& band)
{
    const QString call = plainCall(spotted);
    const QString my = digiMyCall();
    if (call.isEmpty() || !m_ft8 || !digiRunning() || radeActive() || my.isEmpty() || plainCall(my) == call) {
        return;
    }
    // (A developer-link test's block is not the lock: it refuses the
    // transmission itself, in digiAnswer, so the rest can be tested.)
    const bool locked = txLocked() && !m_txBlocked;
    if (locked || !transmitAvailable()) {
        qCInfo(lcMobile).noquote() << "digi:" << call << "not called from its spot:"
                                   << (locked ? QStringLiteral("transmit is locked (SB)") : transmitUnavailableReason());
        // Roadmap 349 (the user's iPad, 2026-12-09: a spot's Tune with
        // Answer on tuned but never called): the reason pops up, not only
        // the log's.
        if (!locked) {
            setLastError(tr("%1 not called: %2").arg(call, transmitUnavailableReason()));
        }
        return;
    }
    noteOperator();
    const bool inQso = m_digiState != QLatin1String("idle") && !(m_digiState == QLatin1String("cq") && m_digiDx.isEmpty());
    if (inQso && plainCall(m_digiDx) == call) {
        return;   // being called or worked already
    }
    if (!inQso) {
        const int row = digiRowFrom(call, band, kSpotCallHeardMs, -1);
        if (row >= 0) {
            const QVariantMap d = m_digiDecodes.at(row).toMap();
            qCInfo(lcMobile).noquote() << QStringLiteral("digi: %1 was heard %2 s ago (%3): called from that transmission (a tap on its spot)")
                                              .arg(call)
                                              .arg((Ft8Engine::nowMs() - d.value(QStringLiteral("slotMs")).toLongLong()) / 1000)
                                              .arg(d.value(QStringLiteral("text")).toString());
            // The others in the queue keep waiting (378).
            const QStringList others = m_digiWaitCalls;
            digiAnswer(row);
            m_digiWaitCalls = others;
            m_digiWaitCalls.removeAll(call);
            m_digiWaitAddedMs.remove(call);
            // Refused (digiAnswer says why): a line of its own, not an old
            // "called when heard".
            if (!(m_digiState == QLatin1String("answer") && plainCall(m_digiDx) == call) && m_digiState == QLatin1String("idle")) {
                setDigiStatus(tr("%1: the call did not start").arg(call));
            }
            return;
        }
    }
    // Roadmap 378 (Sloan Davis N3UPS): up to three waited for at once, the
    // first one heard called; another band starts the queue again. A second
    // tap on one waited for takes it out (not a double tap's second half,
    // within two seconds); a fourth tap pushes the oldest out.
    constexpr int kMaxWaited = 3;
    constexpr qint64 kWaitToggleGuardMs = 2000;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (band != m_digiWaitBand) {
        m_digiWaitCalls.clear();
        m_digiWaitAddedMs.clear();
    }
    m_digiWaitBand = band;
    if (m_digiWaitCalls.contains(call)) {
        if (now - m_digiWaitAddedMs.value(call) >= kWaitToggleGuardMs) {
            m_digiWaitCalls.removeAll(call);
            m_digiWaitAddedMs.remove(call);
            qCInfo(lcMobile).noquote() << "digi:" << call << "no longer waited for (its spot tapped again);"
                                       << (m_digiWaitCalls.isEmpty() ? QStringLiteral("none left")
                                                                     : QStringLiteral("waiting for ") + m_digiWaitCalls.join(QStringLiteral(", ")));
            if (!inQso && !m_digiAutoAnswer) {
                setDigiStatus(m_digiWaitCalls.isEmpty() ? tr("%1: no longer waited for").arg(call) : digiWaitStatus());
            } else {
                emit digiChanged();
            }
            return;
        }
    } else {
        qCInfo(lcMobile).noquote() << QStringLiteral("digi: %1 not heard on %2 in the last two minutes: called when heard (a tap on its spot)%3")
                                          .arg(call, band, inQso ? QStringLiteral(", after the QSO under way") : QString());
        m_digiWaitCalls.append(call);
        m_digiWaitAddedMs.insert(call, now);
        while (m_digiWaitCalls.size() > kMaxWaited) {
            const QString dropped = m_digiWaitCalls.takeFirst();
            m_digiWaitAddedMs.remove(dropped);
            qCInfo(lcMobile).noquote() << "digi:" << dropped << "no longer waited for: a fourth spot was tapped";
        }
    }
    if (!inQso && !m_digiAutoAnswer) {
        setDigiStatus(digiWaitStatus());
    } else {
        emit digiChanged();
    }
}

QString MobileEngine::digiWaitStatus() const
{
    if (m_digiWaitCalls.size() == 1) {
        return tr("%1: called when heard").arg(m_digiWaitCalls.first());
    }
    return tr("Called when heard: %1").arg(m_digiWaitCalls.join(QStringLiteral(" · ")));
}

// New decodes with a station waited for: its own transmission among the
// first newRows rows starts the call, once (a call that cannot start ends
// the wait too, with the reason). True when the call started.
bool MobileEngine::digiWaitTry(int newRows)
{
    const QString waited = m_digiWaitCalls.join(QStringLiteral(", "));
    // Not in the middle of a QSO; a CQ of our own gives way, as to a tapped row.
    const bool free = m_digiState == QLatin1String("idle") || (m_digiState == QLatin1String("cq") && m_digiDx.isEmpty());
    if (!free) {
        return false;
    }
    if (digiOperatorAway()) {
        digiEndWait(tr("%1 was not heard: no longer waited for, no touch on the app for %n min (the presence limit)", nullptr,
                       m_digiPresenceMin)
                        .arg(waited));
        return false;
    }
    // 378: the first of them heard is called; the others keep waiting.
    QString call;
    int row = -1;
    for (const QString& c : m_digiWaitCalls) {
        row = digiRowFrom(c, m_digiWaitBand, 0, newRows);
        if (row >= 0) {
            call = c;
            break;
        }
    }
    if (row < 0) {
        const QString waiting = digiWaitStatus();
        if (m_digiState == QLatin1String("idle") && !m_digiAutoAnswer && m_digiStatus != waiting) {
            setDigiStatus(waiting);
        }
        return false;
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        digiEndWait(tr("%1 heard, not called: %2").arg(call, other));
        return false;
    }
    if (txLocked() && !m_txBlocked) {
        digiEndWait(tr("%1 heard, not called: transmit is locked (SB)").arg(call));
        return false;
    }
    if (!transmitAvailable()) {
        digiEndWait(tr("%1 heard, not called: %2").arg(call, transmitUnavailableReason()));
        return false;
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: %1 heard (%2): the call a tap on its spot asked for starts")
                                      .arg(call, m_digiDecodes.at(row).toMap().value(QStringLiteral("text")).toString());
    // digiAnswer ends every wait (a tapped row); the others are put back.
    const QStringList others = m_digiWaitCalls;
    digiAnswer(row);
    m_digiWaitCalls = others;
    m_digiWaitCalls.removeAll(call);
    m_digiWaitAddedMs.remove(call);
    if (!m_digiWaitCalls.isEmpty()) {
        qCInfo(lcMobile).noquote() << "digi: still waiting for" << m_digiWaitCalls.join(QStringLiteral(", ")) << "after this QSO";
    }
    const bool started = m_digiState == QLatin1String("answer") && plainCall(m_digiDx) == call;
    if (!started) {
        qCInfo(lcMobile).noquote() << "digi: the call to" << call << "did not start: no longer waited for";
        if (m_digiState == QLatin1String("idle")) {
            setDigiStatus(tr("%1: the call did not start").arg(call));
        } else {
            emit digiChanged();
        }
    }
    return started;
}

void MobileEngine::digiEndWait(const QString& status)
{
    if (m_digiWaitCalls.isEmpty()) {
        return;
    }
    qCInfo(lcMobile).noquote() << "digi: no longer waiting for" << m_digiWaitCalls.join(QStringLiteral(", ")) << "-" << status;
    m_digiWaitCalls.clear();
    m_digiWaitAddedMs.clear();
    if (m_digiState == QLatin1String("idle")) {
        setDigiStatus(status);
    } else {
        emit digiChanged();
    }
}

MobileEngine::FtxPresence MobileEngine::ftxPresence(Qt::ApplicationState state)
{
    if (state == Qt::ApplicationActive) {
        return FtxPresence::Front;
    }
    if (state == Qt::ApplicationInactive) {
        // A desktop window that only lost the keyboard focus is still on the
        // screen and FT8 / FT4 goes on, as the iPad app on a Mac does (it
        // stays active there; Ranjith's Mac log of 2026-12-04: three hours
        // of FT8 and no state change). A test can ask for a phone's rule.
        static const bool phoneRule =
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
            true;
#else
            qEnvironmentVariable("OKSASDR_TEST_FTX_MOMENT") == QLatin1String("1");
#endif
        return phoneRule ? FtxPresence::Moment : FtxPresence::Front;
    }
    return FtxPresence::Away;
}

// The transmission under way stops; the QSO, Answer CQ and a wait stay.
void MobileEngine::digiPauseTx(const QString& why)
{
    if (!m_digiTransmitting) {
        return;   // listening: the QSO only waits
    }
    m_digiTransmitting = false;
    ++m_digiTxSeq;   // the cut transmission's end timers are no longer ours
    if (!m_digiDryRun) {
        QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClip, Qt::QueuedConnection);
        releasePtt(QStringLiteral("FT8 stopped: ") + why);
        if (m_digiProcRestore) {
            m_digiProcRestore = false;
            setProcEnabled(true);
        }
        m_session.radioModel().setDigitalVoiceTxSlice(-1);
    }
    // Not sent: it counts as no try and is the next slot's message again (a
    // closing RR73 or 73 too: the QSO ends once that has gone out whole).
    if (m_digiTries > 0) {
        --m_digiTries;
    }
    m_digiSentMsg.clear();
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: transmission stopped (%1); \"%2\" goes out in the next slot of ours")
                                      .arg(why, m_digiTxMsg);
    emit digiChanged();
}

// Out of the front for longer than a moment: FT8 / FT4 ends as it did at once
// before 317.
void MobileEngine::ftxMomentOver()
{
    if (ftxPresence(QGuiApplication::applicationState()) == FtxPresence::Front) {
        return;
    }
    const bool had = m_digiState != QLatin1String("idle") || m_digiAutoAnswer || !m_digiWaitCalls.isEmpty();
    if (!had) {
        return;
    }
    qCInfo(lcMobile) << "digi: the app stayed out of the front for" << m_ftxMomentTimer.interval() / 1000 << "s";
    digiHalt();
    setDigiStatus(tr("Stopped: the app was not in front"));
}

void MobileEngine::digiHalt()
{
    if (m_digiTransmitting) {
        QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClip, Qt::QueuedConnection);
        m_digiTransmitting = false;
        releasePtt(QStringLiteral("FT8 halted"));
        if (m_digiProcRestore) {
            m_digiProcRestore = false;
            setProcEnabled(true);
        }
        m_session.radioModel().setDigitalVoiceTxSlice(-1);
    }
    // Halt TX (and whatever else halts: decoding off, the TX slice moved)
    // ends Answer CQ too, or it would answer the next CQ.
    const bool wasAnswering = m_digiAutoAnswer;
    if (wasAnswering) {
        m_digiAutoAnswer = false;
        qCInfo(lcMobile) << "digi: Answer CQ off (halted)";
    }
    // ... and a wait for a spotted station (roadmap 224).
    const bool wasWaiting = !m_digiWaitCalls.isEmpty();
    if (wasWaiting) {
        qCInfo(lcMobile).noquote() << "digi: no longer waiting for" << m_digiWaitCalls.join(QStringLiteral(", ")) << "(halted)";
        m_digiWaitCalls.clear();
        m_digiWaitAddedMs.clear();
    }
    if (m_digiState != QLatin1String("idle")) {
        digiEnd(tr("Stopped"));
    } else if (wasAnswering) {
        setDigiStatus(tr("Answer CQ off"));
    } else if (wasWaiting) {
        setDigiStatus(tr("Stopped"));
    }
}

void MobileEngine::digiEnd(const QString& status)
{
    m_digiState = QStringLiteral("idle");
    m_digiDx.clear();
    m_digiTxMsg.clear();
    m_digiTries = 0;
    m_digiEndAfterTx = false;
    m_digiAutoQso = false;
    setDigiStatus(status);
}

void MobileEngine::digiLateStart()
{
    if (!m_ft8 || m_digiTransmitting || m_digiTxMsg.isEmpty()) {
        return;
    }
    const qint64 slotLen = qint64(m_ft8->slotSeconds() * 1000);
    const qint64 now = Ft8Engine::nowMs();
    const qint64 slot = now / slotLen * slotLen;
    if (int((slot / slotLen) % 2) != m_digiTxParity || now - slot >= qint64(kLateStartShare * double(slotLen))) {
        return;  // not ours, or too far gone: the next slot of ours
    }
    m_digiLateSlotMs = slot;
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: a tap %1 s into a slot of ours: transmitting in it").arg((now - slot) / 1000.0, 0, 'f', 2);
    onDigiSlot(slot);
}

void MobileEngine::onDigiSlot(qint64 slotMs)
{
    if (!m_ft8 || m_digiState == QLatin1String("idle") || m_digiTxMsg.isEmpty() || m_digiTransmitting) {
        return;
    }
    const qint64 slotLen = qint64(m_ft8->slotSeconds() * 1000);
    if (int((slotMs / slotLen) % 2) != m_digiTxParity) {
        return;
    }
    // Roadmap 317: nothing goes on the air while the app is not in front;
    // the QSO waits for the next slot of ours (no try counts).
    if (ftxPresence(QGuiApplication::applicationState()) != FtxPresence::Front) {
        qCInfo(lcMobile) << "digi: this slot of ours is left out: the app is not in front";
        return;
    }
    // A Hound still calling (no report from the Fox yet) stops after two
    // minutes of calls until the operator taps the Fox again.
    const bool houndCalling = m_digiHound && m_digiRptRcvd.isEmpty();
    const int limit = m_digiState == QLatin1String("cq") && m_digiDx.isEmpty() ? kMaxCqCalls
                      : houndCalling                                            ? kHoundCalls
                      : m_digiAutoQso                                           ? m_digiAnswerCalls
                                                                                : kMaxTries;
    if (m_digiTries >= limit) {
        if (m_digiDx.isEmpty()) {
            digiEnd(tr("No answer to CQ"));  // the CQ watchdog, Keep CQ or not
        } else if (houndCalling) {
            digiEnd(tr("Hound: %1 did not answer in two minutes; tap it again to keep calling").arg(m_digiHoundFox));
        } else {
            if (m_digiHound && m_digiHoundCallHz > 0) {
                m_digiTxHz = m_digiHoundCallHz;
            }
            digiFinishQso(tr("No answer from %1").arg(m_digiDx));
        }
        return;
    }
    // The Hound's R+report: on the frequency the Fox called us on, each
    // repeat 300 Hz off it (below 900 Hz), as WSJT-X.
    if (m_digiHound && !m_digiRptRcvd.isEmpty() && m_digiRxHz > 0) {
        const int fox = m_digiRxHz;
        m_digiTxHz = m_digiHoundRrpts == 0 ? fox : (fox > 600 ? fox - 300 : fox + 300);
        ++m_digiHoundRrpts;
    }
    startDigiTx(slotMs);
}

void MobileEngine::startDigiTx(qint64 slotMs)
{
    if (!transmitAvailable()) {
        digiEnd(transmitUnavailableReason());
        return;
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        digiEnd(other);
        return;
    }
    if (txLocked()) {
        digiEnd(tr("Transmit is locked (SB): hold CQ for a second to unlock it."));
        return;
    }
    const double elapsed = (Ft8Engine::nowMs() - slotMs) / 1000.0;
    const bool late = slotMs == m_digiLateSlotMs;
    if (elapsed > (late ? kLateStartShare * m_ft8->slotSeconds() : 2.0)) {
        return;  // too late in the slot; the next one of ours
    }
    QString error;
    QByteArray audio = m_ft8->encode(m_digiTxMsg, m_digiTxHz, &error);
    if (audio.isEmpty()) {
        digiEnd(error);
        return;
    }
    // The TX level: the tone is made at full scale.
    {
        const float gain = float(std::pow(10.0, m_digiTxLevelDb / 20.0));
        auto* f = reinterpret_cast<float*>(audio.data());
        for (qsizetype i = 0, n = audio.size() / qsizetype(sizeof(float)); i < n; ++i) {
            f[i] *= gain;
        }
    }
    const double lead = std::max(0.0, 0.5 - elapsed - kTxLatencyS);
    double leftOutS = 0.0;
    qint64 layoutFrames = 0;
    if (late && lead <= 0.0) {
        // A late start: leave out what would have gone out by now, so the
        // rest is on air when the other station expects it, and ramp the
        // cut in over 1/8 symbol as the encoder ramps the message's own
        // ends (no click on the air).
        leftOutS = elapsed + kTxLatencyS - 0.5;
        const qsizetype total = audio.size() / qsizetype(sizeof(float));
        const qsizetype skip = std::min(total, qsizetype(leftOutS * Ft8Engine::kTxSampleRate));
        audio.remove(0, skip * qsizetype(sizeof(float)));
        layoutFrames = -qint64(skip);
        const double symbolS = m_ft8->protocol() == Ft8Engine::Protocol::Ft4 ? 0.048 : 0.16;
        const int nRamp = int(std::lround(symbolS * Ft8Engine::kTxSampleRate / 8.0));
        auto* f = reinterpret_cast<float*>(audio.data());
        for (qsizetype i = 0, n = std::min<qsizetype>(nRamp, audio.size() / qsizetype(sizeof(float))); i < n; ++i) {
            f[i] *= float((1.0 - std::cos(M_PI * double(i) / nRamp)) / 2.0);
        }
        if (audio.isEmpty()) {
            return;
        }
    } else {
        audio.prepend(QByteArray(int(lead * Ft8Engine::kTxSampleRate) * int(sizeof(float)), '\0'));
        layoutFrames = int(lead * Ft8Engine::kTxSampleRate);
    }
    // Digital-mode audio from this device: allowed in DIGU like RADE (voice
    // PTT is refused there).
    RadioModel& rm = m_session.radioModel();
    // FT8 is on the TX slice; just after a band button or a tap moved TX
    // the radio may not have confirmed it yet: the key waits for that
    // (PTT is checked against the TX slice), within this slot's start.
    if (SliceModel* own = digiSlice(); own && !own->isTxSlice()) {
        QTimer::singleShot(150, this, [this, slotMs] { startDigiTx(slotMs); });
        return;
    }
    m_digiTxSlotMs = slotMs;
    m_digiTxLayoutFrames = layoutFrames;
    if (m_digiDryRun) {
        m_digiTransmitting = true;
        m_digiSentMsg = m_digiTxMsg;
        m_digiSentHz = m_digiTxHz;
        ++m_digiTries;
        // The row a real transmission adds, so a dry run shows what would
        // have gone out (and My QSO, roadmap 388, can be seen without RF).
        {
            SliceModel* own = digiSlice();
            m_digiDecodes.prepend(QVariantMap{{QStringLiteral("utc"), QDateTime::fromMSecsSinceEpoch(slotMs, QTimeZone::UTC).toString(QStringLiteral("HHmmss"))},
                                              {QStringLiteral("snr"), QString()},
                                              {QStringLiteral("dt"), QString()},
                                              {QStringLiteral("freq"), m_digiTxHz},
                                              {QStringLiteral("text"), m_digiTxMsg},
                                              {QStringLiteral("hl"), QStringLiteral("tx")},
                                              {QStringLiteral("sliceId"), own ? own->sliceId() : -1},
                                              {QStringLiteral("slice"), own ? own->letter() : QString()}});
            while (m_digiDecodes.size() > kMaxDecodes) {
                m_digiDecodes.removeLast();
            }
            emit digiDecodesChanged();
        }
        const int ms = int(qint64(audio.size() / int(sizeof(float))) * 1000 / Ft8Engine::kTxSampleRate);
        qCInfo(lcMobile).noquote() << QStringLiteral("digi: dry TX \"%1\" at %4 Hz, try %2, %3 slot, %5 s into it, %6 ms of audio%7")
                                          .arg(m_digiTxMsg)
                                          .arg(m_digiTries)
                                          .arg((slotMs / qint64(m_ft8->slotSeconds() * 1000)) % 2 ? QStringLiteral("odd") : QStringLiteral("even"))
                                          .arg(m_digiTxHz)
                                          .arg(elapsed, 0, 'f', 2)
                                          .arg(ms)
                                          .arg(leftOutS > 0.0 ? QStringLiteral(", a late start: its first %1 s left out").arg(leftOutS, 0, 'f', 2)
                                                              : QString());
        const int drySeq = ++m_digiTxSeq;
        QTimer::singleShot(ms, this, [this, drySeq] {
            if (!m_digiTransmitting || drySeq != m_digiTxSeq) {
                return;   // stopped meanwhile (Halt TX, a pause)
            }
            m_digiTransmitting = false;
            if (m_digiEndAfterTx && m_digiSentMsg == m_digiTxMsg) {
                digiFinishQso(m_digiLogged ? tr("QSO with %1 logged").arg(m_digiDx) : tr("Done"));
            } else {
                emit digiChanged();
            }
        });
        emit digiChanged();
        return;
    }
    if (SliceModel* tx = digiSlice()) {
        rm.setDigitalVoiceTxSlice(tx->sliceId());
    }
    // The radio's speech processor off while FT8 / FT4 runs (asked by a
    // tester: a PROC left on would distort the tones); on again when
    // decoding stops.
    if (procEnabled()) {
        m_digiProcRestore = true;
        setProcEnabled(false);
        qCInfo(lcMobile) << "digi: speech processor off for FT8 / FT4";
    }
    m_digiKeying = true;
    setPtt(true, QStringLiteral("FT8 transmit"));
    m_digiKeying = false;
    if (!m_pttHeld) {
        rm.setDigitalVoiceTxSlice(-1);
        digiEnd(tr("Transmit refused"));
        return;
    }
    m_digiTransmitting = true;
    m_digiSentMsg = m_digiTxMsg;
    m_digiSentHz = m_digiTxHz;
    m_digiTxPeakW = 0.0;
    m_digiTxPeakSwr = 0.0;
    ++m_digiTries;
    // Our own transmission in the list (yellow, as WSJT-X).
    {
        SliceModel* own = digiSlice();
        const QVariantMap row{{QStringLiteral("utc"), QDateTime::fromMSecsSinceEpoch(slotMs, QTimeZone::UTC).toString(QStringLiteral("HHmmss"))},
                              {QStringLiteral("snr"), QString()},
                              {QStringLiteral("dt"), QString()},
                              {QStringLiteral("freq"), m_digiTxHz},
                              {QStringLiteral("text"), m_digiTxMsg},
                              {QStringLiteral("hl"), QStringLiteral("tx")},
                              {QStringLiteral("sliceId"), own ? own->sliceId() : -1},
                              {QStringLiteral("slice"), own ? own->letter() : QString()}};
        m_digiDecodes.prepend(row);
        while (m_digiDecodes.size() > kMaxDecodes) {
            m_digiDecodes.removeLast();
        }
        emit digiDecodesChanged();
    }
    AudioEngine* engine = m_audio;
    QMetaObject::invokeMethod(engine, [engine, audio] { engine->playTxDigital(audio); }, Qt::QueuedConnection);
    // Never left keyed: if the audio has not ended 2 s after it should, stop.
    const int seq = ++m_digiTxSeq;
    const int durationMs = int(qint64(audio.size() / int(sizeof(float))) * 1000 / Ft8Engine::kTxSampleRate);
    QTimer::singleShot(durationMs + 2000, this, [this, seq] {
        if (m_digiTransmitting && seq == m_digiTxSeq) {
            qCWarning(lcMobile) << "digi: transmit audio did not end in time; unkeying";
            QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClip, Qt::QueuedConnection);
            onDigiTxFinished();
        }
    });
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: TX \"%1\" at %2 Hz, %3 s into the slot, try %4%5")
                                      .arg(m_digiTxMsg)
                                      .arg(m_digiTxHz)
                                      .arg(elapsed, 0, 'f', 2)
                                      .arg(m_digiTries)
                                      .arg(leftOutS > 0.0 ? QStringLiteral(", a late start: its first %1 s left out").arg(leftOutS, 0, 'f', 2)
                                                          : QString());
    emit digiChanged();
}

// A reply decoded after our slot began (over a slow link the decodes come
// about a second into it) changes the next message while the old one is on
// the air. As WSJT-X (mainwindow.cpp m_restart; the modulator keeps its
// place), the new message takes over from where the old one has got to in
// this slot, instead of the old one going out in full and the QSO losing
// a whole cycle (roadmap 146, found in 145's on-air test: F1MXE's report
// 1.4 s into our slot). Not for a Hound (its R+report goes on the Fox's
// frequency) and not when the audio frequency would change.
void MobileEngine::digiSwapMessage()
{
    if (!m_ft8 || !m_digiTransmitting || m_digiHound || m_digiState == QLatin1String("idle") || m_digiTxMsg.isEmpty()
        || m_digiTxMsg == m_digiSentMsg || m_digiTxHz != m_digiSentHz) {
        return;
    }
    const qint64 slotLen = qint64(m_ft8->slotSeconds() * 1000);
    const qint64 into = Ft8Engine::nowMs() - m_digiTxSlotMs;
    if (into < 0 || into >= qint64(kLateStartShare * double(slotLen))) {
        qCInfo(lcMobile).noquote() << QStringLiteral("digi: \"%1\" waits for the next slot of ours (%2 s into this one)")
                                          .arg(m_digiTxMsg)
                                          .arg(into / 1000.0, 0, 'f', 2);
        return;
    }
    QString error;
    QByteArray audio = m_ft8->encode(m_digiTxMsg, m_digiTxHz, &error);
    if (audio.isEmpty()) {
        return;
    }
    const float gain = float(std::pow(10.0, m_digiTxLevelDb / 20.0));
    auto* f = reinterpret_cast<float*>(audio.data());
    for (qsizetype i = 0, n = audio.size() / qsizetype(sizeof(float)); i < n; ++i) {
        f[i] *= gain;
    }
    // Laid out as the clip on air: the same lead silence, or the same
    // frames of a late start left out.
    if (m_digiTxLayoutFrames > 0) {
        audio.prepend(QByteArray(int(m_digiTxLayoutFrames) * int(sizeof(float)), '\0'));
    } else if (m_digiTxLayoutFrames < 0) {
        audio.remove(0, std::min<qsizetype>(audio.size(), qsizetype(-m_digiTxLayoutFrames) * qsizetype(sizeof(float))));
    }
    const double symbolS = m_ft8->protocol() == Ft8Engine::Protocol::Ft4 ? 0.048 : 0.16;
    const int crossfade = int(std::lround(symbolS * Ft8Engine::kTxSampleRate / 8.0));
    const QString oldMsg = m_digiSentMsg;
    m_digiSentMsg = m_digiTxMsg;
    // The new message has gone out once now: its next slot is its second try.
    m_digiTries = 1;
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: %1TX swapped from \"%2\" to \"%3\" %4 s into the slot")
                                      .arg(m_digiDryRun ? QStringLiteral("dry ") : QString(), oldMsg, m_digiTxMsg)
                                      .arg(into / 1000.0, 0, 'f', 2);
    {
        SliceModel* own = digiSlice();
        const QVariantMap row{{QStringLiteral("utc"), QDateTime::fromMSecsSinceEpoch(m_digiTxSlotMs, QTimeZone::UTC).toString(QStringLiteral("HHmmss"))},
                              {QStringLiteral("snr"), QString()},
                              {QStringLiteral("dt"), QString()},
                              {QStringLiteral("freq"), m_digiTxHz},
                              {QStringLiteral("text"), m_digiTxMsg},
                              {QStringLiteral("hl"), QStringLiteral("tx")},
                              {QStringLiteral("sliceId"), own ? own->sliceId() : -1},
                              {QStringLiteral("slice"), own ? own->letter() : QString()}};
        m_digiDecodes.prepend(row);
        while (m_digiDecodes.size() > kMaxDecodes) {
            m_digiDecodes.removeLast();
        }
        emit digiDecodesChanged();
    }
    emit digiChanged();
    if (m_digiDryRun) {
        return;
    }
    // The clip may have ended in the meantime (it should not, under 75 % of
    // the slot): then the old message counts as the one sent, and the new
    // one goes out in the next slot of ours.
    AudioEngine* engine = m_audio;
    QPointer<MobileEngine> self(this);
    const int seq = m_digiTxSeq;
    QMetaObject::invokeMethod(engine, [engine, audio, crossfade, self, oldMsg, seq] {
        if (engine->swapTxDigital(audio, crossfade)) {
            return;
        }
        QMetaObject::invokeMethod(self, [self, oldMsg, seq] {
            if (self && self->m_digiTxSeq == seq) {
                qCInfo(lcMobile).noquote() << "digi: the swap came after the clip ended; the new message goes in the next slot";
                self->m_digiSentMsg = oldMsg;
                self->m_digiTries = 0;
            }
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);
}

void MobileEngine::onDigiTxFinished()
{
    m_digiTransmitting = false;
    // The power and SWR say why the power out is short (the band's RF
    // power, SWR foldback) when the TX level is not the reason.
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: TX ended, peak %1 W, SWR %2, TX level %3 dB, RF power %4 (W, or % on an Aurora)")
                                      .arg(m_digiTxPeakW, 0, 'f', 1)
                                      .arg(m_digiTxPeakSwr > 0 ? QString::number(m_digiTxPeakSwr, 'f', 1) : QStringLiteral("-"))
                                      .arg(m_digiTxLevelDb)
                                      .arg(rfPower());
    m_digiLastTxW = m_digiTxPeakW;
    m_digiLastTxSwr = m_digiTxPeakSwr;
    releasePtt(QStringLiteral("FT8 sent"));
    // PROC back on after each transmission: off only while the tones go
    // out, so an app closed (or stopped by iOS) between them leaves it as
    // it was.
    if (m_digiProcRestore) {
        m_digiProcRestore = false;
        setProcEnabled(true);
    }
    m_session.radioModel().setDigitalVoiceTxSlice(-1);
    // The QSO ends once its closing message (RR73 or 73) has gone out. A
    // reply decoded after our slot had begun (decoding starts 14 s into
    // the slot, plus the network's delay) found the previous message on
    // the air: the closing one goes out in our next slot. It ended with
    // that previous message before, so the RR73 or 73 was never sent.
    if (m_digiEndAfterTx && m_digiSentMsg == m_digiTxMsg) {
        digiFinishQso(m_digiLogged ? tr("QSO with %1 logged").arg(m_digiDx) : tr("Done"));
        return;
    }
    emit digiChanged();
}

void MobileEngine::syncDigiAudioLater()
{
    QTimer::singleShot(0, this, &MobileEngine::syncDigiAudio);
}

void MobileEngine::digiLogQso()
{
    if (m_digiLogged || m_digiDx.isEmpty()) {
        return;
    }
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const QString band = BandSettings::bandForFrequency(digiSlice() ? digiSlice()->frequency() : 0.0);
    if (m_digiDx == m_digiLastLoggedCall && band == m_digiLastLoggedBand
        && nowMs - m_digiLastLoggedMs < kDigiRepeatWindowMs) {
        m_digiLogged = true;
        qCInfo(lcMobile).noquote() << "digi:" << m_digiDx << "is in the log on" << band
                                   << "from" << (nowMs - m_digiLastLoggedMs) / 1000 << "s ago; not logged twice";
        return;
    }
    m_digiLastLoggedCall = m_digiDx;
    m_digiLastLoggedBand = band;
    m_digiLastLoggedMs = nowMs;
    m_digiLastLoggedMode = digiTxProtocol();
    m_digiLastLoggedSent = m_digiRptSent;
    m_digiLastLoggedRcvd = m_digiRptRcvd;
    if (m_digiDryRun) {  // a test's made-up QSO stays out of the log
        m_digiLogged = true;
        qCInfo(lcMobile) << "digi: dry run, not logged:" << m_digiDx;
        return;
    }
    const bool ft4 = digiTxProtocol() == QLatin1String("FT4");
    // A Hound calls the Fox by its base call; the log gets its full call.
    const QString call = m_digiHound && !m_digiHoundFox.isEmpty() ? m_digiHoundFox : m_digiDx;
    QVariantMap fields{{QStringLiteral("call"), call},
                       {QStringLiteral("freqMhz"), digiSlice() ? digiSlice()->frequency() : 0.0},
                       {QStringLiteral("rstSent"), m_digiRptSent},
                       {QStringLiteral("rstRcvd"), m_digiRptRcvd},
                       {QStringLiteral("timeOn"), m_digiTimeOn},
                       {QStringLiteral("adifMode"), ft4 ? QStringLiteral("MFSK") : QStringLiteral("FT8")},
                       {QStringLiteral("adifSubmode"), ft4 ? QStringLiteral("FT4") : QString()}};
    if (!m_digiDxGrid.isEmpty()) {
        fields.insert(QStringLiteral("grid"), m_digiDxGrid);
    }
    if (!m_digiDxSig.isEmpty()) {
        fields.insert(QStringLiteral("sig"), m_digiDxSig);
    }
    m_digiLogged = logQso(fields);
}

bool MobileEngine::digiIdleRepeatRr73(const QVariantList& decodes)
{
    const QString my = digiMyCall();
    if (my.isEmpty() || m_digiLastLoggedCall.isEmpty()
        || QDateTime::currentMSecsSinceEpoch() - m_digiLastLoggedMs >= kDigiIdleRepeatWindowMs) {
        return false;
    }
    const int txId = digiSlice() ? digiSlice()->sliceId() : -1;
    for (const QVariant& v : decodes) {
        const QVariantMap d = v.toMap();
        if (d.value(QStringLiteral("sliceId"), txId).toInt() != txId) {
            continue;
        }
        const Ft8Engine::Parsed p = Ft8Engine::parse(d.value(QStringLiteral("text")).toString());
        const bool rReport = Ft8Engine::isReport(p.extra) && p.extra.startsWith(QLatin1Char('R'));
        if (p.to != my || p.de != m_digiLastLoggedCall || !rReport) {
            continue;
        }
        if (txLockRefuses("repeating RR73")) {
            return true;
        }
        m_digiState = QStringLiteral("answer");
        m_digiFromCq = false;
        m_digiAutoQso = false;
        m_digiDx = p.de;
        m_digiRxHz = d.value(QStringLiteral("freq")).toInt();
        m_digiDxGrid.clear();
        m_digiDxSig.clear();
        m_digiLogged = true;
        m_digiEndAfterTx = true;
        m_digiTxParity = d.value(QStringLiteral("slotOdd")).toBool() ? 0 : 1;
        m_digiTxMsg = digiMessage(QStringLiteral("rr73"));
        m_digiTries = 0;
        qCInfo(lcMobile).noquote() << "digi: R-report again from" << m_digiDx << "after the QSO: RR73 again";
        setDigiStatus(tr("%1 did not get our RR73: sending it again").arg(m_digiDx));
        digiLateStart();
        return true;
    }
    return false;
}

void MobileEngine::handleDigiDecodes(const QVariantList& decodes, qint64 slotMs)
{
    Q_UNUSED(slotMs)
    // Newest first.
    QVariantList merged = decodes;
    merged.append(m_digiDecodes);
    while (merged.size() > kMaxDecodes) {
        merged.removeLast();
    }
    m_digiDecodes = merged;
    emit digiDecodesChanged();

    // A station waited for (roadmap 224): its own transmission among these
    // rows starts the call a tap on its spot asked for.
    if (!m_digiWaitCalls.isEmpty() && digiWaitTry(int(decodes.size()))) {
        return;
    }

    // Hound: only the Fox's messages to us count, by the Hound rules.
    if (m_digiHound) {
        const int txId = digiSlice() ? digiSlice()->sliceId() : -1;
        for (const QVariant& v : decodes) {
            const QVariantMap d = v.toMap();
            if (d.value(QStringLiteral("sliceId"), txId).toInt() == txId && digiHoundHandle(d)) {
                return;
            }
        }
        return;
    }
    if (m_digiState == QLatin1String("idle")) {
        // Roadmap 488: our RR73 did not reach the station just logged, and
        // it sends its R-report again: RR73 again (logged once), as the cq
        // state does below, for two minutes after the QSO.
        if (digiIdleRepeatRr73(decodes)) {
            return;
        }
        if (m_digiAutoAnswer) {
            digiAutoAnswerPick(decodes);
        }
        return;
    }
    const QString my = digiMyCall();
    const int txId = digiSlice() ? digiSlice()->sliceId() : -1;
    for (const QVariant& v : decodes) {
        const QVariantMap d = v.toMap();
        // The QSO runs on the TX slice; the other slices only listen.
        if (d.value(QStringLiteral("sliceId"), txId).toInt() != txId) {
            continue;
        }
        const Ft8Engine::Parsed p = Ft8Engine::parse(d.value(QStringLiteral("text")).toString());
        if (!m_digiDx.isEmpty() && p.de == m_digiDx && d.value(QStringLiteral("freq")).toInt() != m_digiRxHz) {
            m_digiRxHz = d.value(QStringLiteral("freq")).toInt();
            emit digiChanged();
        }
        // A DX working several at once (MSHV's multi-answer, a Fox) ends our
        // QSO in its message to the next: "KT4O RR73; JK1TMP <KH8A> -16".
        // Logged, and no 73: the DX has gone on (WSJT-X's "dual Fox style
        // message"). Hound has its own rules above. Ben Morris KT4O, build 166.
        if (p.dxped && !my.isEmpty() && p.rr73To == my && !m_digiDx.isEmpty()
            && (p.de.isEmpty() || baseCall(p.de) == baseCall(m_digiDx))) {
            digiLogQso();
            digiFinishQso(tr("RR73 from %1: QSO logged").arg(m_digiDx));
            return;
        }
        if (p.to != my || p.de.isEmpty()) {
            continue;
        }
        const QString extra = p.extra;
        const bool report = Ft8Engine::isReport(extra) && !extra.startsWith(QLatin1Char('R'));
        const bool rReport = Ft8Engine::isReport(extra) && extra.startsWith(QLatin1Char('R'));
        if (m_digiState == QLatin1String("cq") && m_digiDx.isEmpty()) {
            // A sign-off ends a QSO and never starts one: a station's 73
            // after our RR73 was answered as a new call, and its software's
            // reply was logged a second time (F1IQH and F8MRQ on 12 m,
            // build 122). An R-report is the end of a QSO too: only the
            // station just logged sends one now, when our RR73 did not
            // reach it, and it gets RR73 again (logged once). The station
            // just logged calling again is that contact still.
            if (extra == QLatin1String("73") || extra == QLatin1String("RR73") || extra == QLatin1String("RRR")) {
                continue;
            }
            const bool justLogged = p.de == m_digiLastLoggedCall
                && QDateTime::currentMSecsSinceEpoch() - m_digiLastLoggedMs < kDigiRepeatWindowMs;
            if (justLogged && rReport) {
                m_digiDx = p.de;
                m_digiRxHz = d.value(QStringLiteral("freq")).toInt();
                m_digiDxGrid.clear();
                m_digiDxSig.clear();
                m_digiLogged = true;
                m_digiTxMsg = digiMessage(QStringLiteral("rr73"));
                m_digiEndAfterTx = true;
                m_digiTries = 0;
                setDigiStatus(tr("%1 did not get our RR73: sending it again").arg(m_digiDx));
                return;
            }
            if (justLogged || rReport) {
                qCInfo(lcMobile).noquote() << "digi: not a new call:" << d.value(QStringLiteral("text")).toString();
                continue;
            }
            // Someone answered our CQ.
            m_digiDx = p.de;
            m_digiRxHz = d.value(QStringLiteral("freq")).toInt();
            m_digiDxGrid = Ft8Engine::isGrid(extra) ? extra : QString();
            m_digiDxSig.clear();
            m_digiRptSent = digiReport(d.value(QStringLiteral("snr")).toInt());
            m_digiTimeOn = QDateTime::fromMSecsSinceEpoch(Ft8Engine::nowMs()).toUTC().toString(QStringLiteral("HHmm"));
            m_digiLogged = false;
            if (digiNoReports()) {
                // Their answer is the contact: no report can follow.
                m_digiRptSent.clear();
                digiLogQso();
                m_digiTxMsg = digiMessage(QStringLiteral("rr73"));
                m_digiEndAfterTx = true;
                m_digiTries = 0;
                setDigiStatus(tr("%1 answered; two nonstandard calls, no reports: sending RR73").arg(m_digiDx));
                return;
            }
            if (report) {
                m_digiRptRcvd = extra;
            }
            m_digiTxMsg = digiMessage(report ? QStringLiteral("rreport") : QStringLiteral("report"));
            m_digiTries = 0;
            setDigiStatus(tr("%1 answered").arg(m_digiDx));
            return;
        }
        if (p.de != m_digiDx) {
            continue;
        }
        if (digiNoReports()) {
            // Calls and RR73 only: whatever they send us means they hear us.
            m_digiRptSent.clear();
            digiLogQso();
            if (extra == QLatin1String("RR73") || extra == QLatin1String("RRR") || extra == QLatin1String("73")) {
                m_digiTxMsg = digiMessage(QStringLiteral("73"));
            } else {
                m_digiTxMsg = digiMessage(QStringLiteral("rr73"));
            }
            m_digiEndAfterTx = true;
            m_digiTries = 0;
            setDigiStatus(tr("%1 heard us; two nonstandard calls, no reports").arg(m_digiDx));
            return;
        }
        if (report) {
            m_digiRptRcvd = extra;
            if (m_digiRptSent.isEmpty()) {
                m_digiRptSent = digiReport(d.value(QStringLiteral("snr")).toInt());
            }
            m_digiTxMsg = digiMessage(QStringLiteral("rreport"));
            m_digiTries = 0;
            setDigiStatus(tr("Report %1 from %2").arg(extra, m_digiDx));
        } else if (rReport) {
            m_digiRptRcvd = extra.mid(1);
            digiLogQso();
            m_digiTxMsg = digiMessage(QStringLiteral("rr73"));
            m_digiEndAfterTx = true;
            m_digiTries = 0;
            setDigiStatus(tr("Report %1 from %2; sending RR73").arg(m_digiRptRcvd, m_digiDx));
        } else if (extra == QLatin1String("RR73") && digiAfterRr73() == QLatin1String("end")) {
            // Roadmap 487: logged and ended, nothing more sent.
            digiLogQso();
            digiFinishQso(tr("RR73 from %1: QSO logged and ended (no 73)").arg(p.de));
        } else if (extra == QLatin1String("RR73") || extra == QLatin1String("RRR")) {
            digiLogQso();
            m_digiTxMsg = digiMessage(QStringLiteral("73"));
            m_digiEndAfterTx = true;
            m_digiTries = 0;
            setDigiStatus(tr("%1 from %2; sending 73").arg(extra, m_digiDx));
        } else if (extra == QLatin1String("73")) {
            digiLogQso();
            digiFinishQso(tr("QSO with %1 logged").arg(p.de));
        }
        return;
    }
}


// The render tool's sample decodes (ShotPlan's "decodes N"): the list as a
// busy band fills it, for layout pictures with the demo radio, which decodes
// nothing. WSJT-X's own example calls, no station on the air.
void MobileEngine::testDigiHeard(const QString& text, int freqHz, int snr, int ago)
{
    if (!m_ft8) {
        return;
    }
    SliceModel* sl = digiSlice();
    const qint64 slotLen = qint64(m_ft8->slotSeconds() * 1000);
    // The period that has just ended (its decodes come at its end), `ago`
    // periods further back.
    const qint64 slotMs = (Ft8Engine::nowMs() / slotLen - 1 - std::max(0, ago)) * slotLen;
    const Ft8Engine::Parsed p = Ft8Engine::parse(text);
    digiInjectDecodes({QVariantMap{{QStringLiteral("utc"), QDateTime::fromMSecsSinceEpoch(slotMs, QTimeZone::UTC).toString(QStringLiteral("HHmmss"))},
                                   {QStringLiteral("snr"), snr},
                                   {QStringLiteral("dt"), QStringLiteral("0.1")},
                                   {QStringLiteral("freq"), freqHz},
                                   {QStringLiteral("text"), text},
                                   {QStringLiteral("call"), p.de},
                                   {QStringLiteral("cq"), p.cq},
                                   {QStringLiteral("toMe"), false},
                                   {QStringLiteral("hl"), QString()},
                                   {QStringLiteral("newDxcc"), false},
                                   {QStringLiteral("newCall"), false},
                                   {QStringLiteral("slice"), sl ? sl->letter() : QString()},
                                   {QStringLiteral("band"), sl ? QsoLog::bandOf(sl->frequency()) : QString()},
                                   {QStringLiteral("protocol"), digiTxProtocol()},
                                   {QStringLiteral("slotOdd"), (slotMs / slotLen) % 2 == 1},
                                   {QStringLiteral("slotMs"), slotMs}}});
    qCInfo(lcMobile).noquote() << QStringLiteral("digi: test decode \"%1\" at %2 Hz, %3 dB, %4 periods back").arg(text).arg(freqHz).arg(snr).arg(ago);
}

void MobileEngine::setTestDecodes(int count)
{
    struct Sample {
        const char* text;
        const char* call;
        bool cq;
        const char* hl;
        int snr;
        const char* dt;
        int freq;
    };
    static const Sample kSamples[] = {
        {"CQ K1ABC FN42", "K1ABC", true, "cq", 3, "0.1", 522},
        {"K1ABC W9XYZ EN37", "W9XYZ", false, "", -11, "0.1", 453},
        {"CQ DX G4ABC IO91", "G4ABC", true, "newcall", -2, "0.2", 759},
        {"W9XYZ K1ABC -11", "K1ABC", false, "", 18, "-0.3", 300},
        {"PA9XYZ G4ABC RR73", "G4ABC", false, "", -18, "0.1", 572},
        {"CQ POTA PA9XYZ JO22", "PA9XYZ", true, "cq", -10, "0.1", 647},
        {"K1ABC W9XYZ R-09", "W9XYZ", false, "", -5, "0.2", 722},
        {"CQ NA K1ABC FN42", "K1ABC", true, "newcallBand", 13, "1.3", 1206},
        {"G4ABC PA9XYZ JO22", "PA9XYZ", false, "", 4, "-0.2", 1247},
        {"W9XYZ K1ABC RRR", "K1ABC", false, "", -2, "0.1", 1369},
        {"CQ G4ABC IO91", "G4ABC", true, "dxccBand", 5, "0.2", 1419},
        {"K1ABC W9XYZ 73", "W9XYZ", false, "", -14, "0.6", 2403},
    };
    const int samples = int(sizeof(kSamples) / sizeof(kSamples[0]));
    QVariantList list;
    qint64 slotMs = (QDateTime::currentMSecsSinceEpoch() / 15000) * 15000;
    for (int i = 0; i < count; ++i) {
        const Sample& sample = kSamples[i % samples];
        if (i > 0 && i % 7 == 0) {
            slotMs -= 15000;
        }
        list.append(QVariantMap{{QStringLiteral("utc"), QDateTime::fromMSecsSinceEpoch(slotMs, QTimeZone::UTC).toString(QStringLiteral("HHmmss"))},
                                {QStringLiteral("snr"), sample.snr},
                                {QStringLiteral("dt"), QString::fromLatin1(sample.dt)},
                                {QStringLiteral("freq"), sample.freq},
                                {QStringLiteral("text"), QString::fromLatin1(sample.text)},
                                {QStringLiteral("call"), QString::fromLatin1(sample.call)},
                                {QStringLiteral("cq"), sample.cq},
                                {QStringLiteral("toMe"), false},
                                {QStringLiteral("hl"), QString::fromLatin1(sample.hl)},
                                {QStringLiteral("newDxcc"), false},
                                {QStringLiteral("newCall"), false},
                                {QStringLiteral("sliceId"), -1},
                                {QStringLiteral("slice"), QStringLiteral("A")},
                                {QStringLiteral("band"), QStringLiteral("20m")},
                                {QStringLiteral("protocol"), QStringLiteral("FT8")},
                                {QStringLiteral("slotOdd"), (slotMs / 15000) % 2 == 1},
                                {QStringLiteral("slotMs"), slotMs}});
    }
    m_digiDecodes = list;
    emit digiDecodesChanged();
}

}  // namespace AetherSDR::mobile
