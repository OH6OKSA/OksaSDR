// The Digi tab's keyboard modes (RTTY, PSK31, PSK63): macros and typed text
// transmitted as audio from this device, the way FT8 / FT4 go out (PTT for
// digital audio, the TX slice, the speech processor off, the FTx TX level).
// SmartSDR's RTTY mode transmits the AFSK tones sent to it, so RTTY goes
// out the same in the RTTY mode, DIGL and DIGU, at the tones the way
// receives: the mark always the higher radio frequency (Reverse is for
// receiving a station sent the other way round, not for sending).
//
// PSK31 / PSK63 (G3PLX, bpsk31.com) run in DIGU, as the standard has them
// (upper sideband; PSK itself is the same on either): the audio frequency of
// the carrier is picked by a tap on the signal, AFC follows it, and text
// goes out on the frequency it is received on, as fldigi sends by default.
//
// The macros follow fldigi's new-install set and the QSO bpsk31.com
// describes ("CQ CQ CQ de CALL CALL CALL K", "CALL de MYCALL ... K", BTU,
// SK), with the CW memories' placeholders: {CALL} = this station, {HIS} =
// the call being worked (the Log tab's), {NAME} = that station's first name
// from the lookup, {RST} = 599, {GRID} = this station's locator.

#include "MobileEngine.h"
#include "Ft8Engine.h"
#include "Js8Engine.h"

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/PskDecoder.h"
#include "core/OliviaCodec.h"
#include "core/OliviaDecoder.h"
#include "core/RsidCodec.h"
#include "core/DecoderPcmAdapter.h"
#include "core/PskEncoder.h"
#include "core/RttyEncoder.h"
#include "models/BandSettings.h"
#include "models/DecoderAudioModel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QLoggingCategory>
#include <QPointer>
#include <QRegularExpression>
#include <QTimer>
#include <QTimeZone>

#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr int kTextMacroCount = 8;
constexpr int kTextSampleRate = 24000;  // playTxDigital's rate
const QString kTextModeKey = QStringLiteral("MobileDigiTextMode");
const QString kPskCarrierKey = QStringLiteral("MobilePskCarrier");
const QString kPskAfcKey = QStringLiteral("MobilePskAfc");
constexpr int kPskDefaultCarrierHz = 1000;
// Roadmap 453 (Ian Gilchrist VK1HF): Olivia, tones / bandwidth and the
// centre tapped on the display (1500 Hz leaves room for 2000 Hz wide).
const QString kOliviaTonesKey = QStringLiteral("MobileOliviaTones");
const QString kOliviaBandwidthKey = QStringLiteral("MobileOliviaBandwidth");
const QString kOliviaCentreKey = QStringLiteral("MobileOliviaCentre");
constexpr int kOliviaDefaultCentreHz = 1500;

// Roadmap 452: the text modes' customary dial frequencies, IARU regions
// 1 / 2 / 3 (0: none listed). Sources: fldigi's built-in list
// (rigcontrol/rigsupport.cxx: PSK31 1.807, 3.580, 7.070, 14.070, 18.100,
// 21.070, 24.920, 28.120, USB with the carrier at 1000 Hz), the ARRL band
// plan's spots (resources/bandplans/arrl-us.json: PSK31 3.580, 7.070,
// 10.142, 50.290; RTTY 3.590, 7.080, 10.143, 14.085, 18.105, 21.080, 24.925,
// 28.080) and the IARU R1 plan's 50.305 PSK centre of activity. Where a
// region's plan has no data there (40 m: 7.070 / 7.080 lie in Region 1's
// and the WIA's phone part; their narrow-band data part starts at 7.040;
// 160 m: Region 1's and the WIA's data part is 1.838-1.840), the start of
// its data part. fldigi's 7.030 and 10.135 lie in today's CW parts. PSK63
// shares PSK31's frequencies. Olivia (roadmap 453): the Olivia Digital
// Mode group's suggested calling frequencies (NW7US's chart of 2023-07-07,
// linked from oliviadigitalmode.org), the dial with the signal's centre at
// 1500 Hz: 160 m 1.8375 (Region 1 and others, the primary) or 1.8255
// (Region 2), 40 m 7.0385 (the primary everywhere), 20 m 14.0715 (8/250;
// 14.1060 for 32/1000 is not a button), none on 6 m.
struct TextBandFreq {
    const char* band;
    double psk[3];
    double rtty[3];
    double olivia[3];
};
constexpr TextBandFreq kTextBandFreqs[] = {
    {"160m", {1.838, 1.807, 1.838}, {0.0, 0.0, 0.0}, {1.8375, 1.8255, 1.8375}},
    {"80m", {3.580, 3.580, 3.580}, {3.590, 3.590, 3.590}, {3.5815, 3.5815, 3.5815}},
    {"40m", {7.040, 7.070, 7.040}, {7.040, 7.080, 7.040}, {7.0385, 7.0385, 7.0385}},
    {"30m", {10.142, 10.142, 10.142}, {10.143, 10.143, 10.143}, {10.1415, 10.1415, 10.1415}},
    {"20m", {14.070, 14.070, 14.070}, {14.085, 14.085, 14.085}, {14.0715, 14.0715, 14.0715}},
    {"17m", {18.100, 18.100, 18.100}, {18.105, 18.105, 18.105}, {18.0975, 18.0975, 18.0975}},
    {"15m", {21.070, 21.070, 21.070}, {21.080, 21.080, 21.080}, {21.0715, 21.0715, 21.0715}},
    {"12m", {24.920, 24.920, 24.920}, {24.925, 24.925, 24.925}, {24.9215, 24.9215, 24.9215}},
    {"10m", {28.120, 28.120, 28.120}, {28.080, 28.080, 28.080}, {28.1215, 28.1215, 28.1215}},
    {"6m", {50.305, 50.290, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}},
};

// The IARU region (0-2) of a band plan's name; Region 1 (the app's default
// plan) when none is chosen or the name tells none.
int planRegionIndex(const QString& plan)
{
    if (plan.contains(QLatin1String("Region 2")) || plan.startsWith(QLatin1String("ARRL"))
        || plan.startsWith(QLatin1String("RAC"))) {
        return 1;
    }
    if (plan.contains(QLatin1String("Region 3")) || plan.startsWith(QLatin1String("WIA"))) {
        return 2;
    }
    return 0;
}

bool isPsk(const QString& mode)
{
    return mode == QLatin1String("PSK31") || mode == QLatin1String("PSK63");
}

bool isOlivia(const QString& mode)
{
    return mode == QLatin1String("Olivia");
}

bool isJs8(const QString& mode)
{
    return mode == QLatin1String("JS8");
}

int oliviaTones()
{
    const int t = AppSettings::instance().value(kOliviaTonesKey, QStringLiteral("8")).toInt();
    return t == 4 || t == 16 || t == 32 || t == 64 ? t : 8;
}

int oliviaBandwidth()
{
    const int b = AppSettings::instance().value(kOliviaBandwidthKey, QStringLiteral("250")).toInt();
    return b == 125 || b == 500 || b == 1000 || b == 2000 ? b : 250;
}

// The centre kept where the whole band fits in 200-3000 Hz.
double oliviaCentreClamp(double hz)
{
    const double half = oliviaBandwidth() / 2.0;
    return std::clamp(hz, 200.0 + half, 3000.0 - half);
}

struct MacroDefault {
    const char* label;
    const char* text;
};
const MacroDefault kTextMacroDefaults[kTextMacroCount] = {
    {"CQ", "CQ CQ CQ DE {CALL} {CALL} {CALL}\nCQ CQ CQ DE {CALL} {CALL} {CALL} PSE K\n"},
    {"Answer", "{HIS} {HIS} DE {CALL} {CALL} {CALL} KN\n"},
    {"QSO", "{HIS} DE {CALL}\nTNX FOR THE CALL. UR RST {RST} {RST}\nBTU {HIS} DE {CALL} K\n"},
    {"BTU", "BTU {HIS} DE {CALL} K\n"},
    {"73 SK", "TNX FOR QSO {NAME} 73\n{HIS} DE {CALL} SK\n"},
    {"QRZ?", "QRZ? DE {CALL} K\n"},
    {"AGN?", "AGN AGN PSE {HIS} DE {CALL} K\n"},
    {"Locator", "MY LOCATOR IS {GRID} {GRID}\n"},
};

QString macroLabelKey(int index)
{
    return QStringLiteral("MobileTextMacroLabel%1").arg(index + 1);
}

QString macroTextKey(int index)
{
    return QStringLiteral("MobileTextMacro%1").arg(index + 1);
}
} // namespace

QVariantList MobileEngine::textMacros() const
{
    QVariantList list;
    for (int i = 0; i < kTextMacroCount; ++i) {
        list << QVariantMap{
            {QStringLiteral("label"), AppSettings::instance().value(macroLabelKey(i), QString::fromLatin1(kTextMacroDefaults[i].label)).toString()},
            {QStringLiteral("text"), AppSettings::instance().value(macroTextKey(i), QString::fromLatin1(kTextMacroDefaults[i].text)).toString()},
        };
    }
    return list;
}

void MobileEngine::setTextMacro(int index, const QString& label, const QString& text)
{
    if (index < 0 || index >= kTextMacroCount) {
        return;
    }
    if (label.trimmed() == QLatin1String(kTextMacroDefaults[index].label)
        && text == QLatin1String(kTextMacroDefaults[index].text)) {
        AppSettings::instance().remove(macroLabelKey(index));
        AppSettings::instance().remove(macroTextKey(index));
    } else {
        AppSettings::instance().setValue(macroLabelKey(index), label.trimmed());
        AppSettings::instance().setValue(macroTextKey(index), text);
    }
    AppSettings::instance().save();
    emit textMacrosChanged();
}

QVariantMap MobileEngine::defaultTextMacro(int index) const
{
    if (index < 0 || index >= kTextMacroCount) {
        return {};
    }
    return {{QStringLiteral("label"), QString::fromLatin1(kTextMacroDefaults[index].label)},
            {QStringLiteral("text"), QString::fromLatin1(kTextMacroDefaults[index].text)}};
}


QString MobileEngine::expandTextMacro(const QString& text, QString* error) const
{
    QString out = text;
    const QString call = m_session.radioModel().callsign().trimmed().toUpper();
    if (out.contains(QLatin1String("{CALL}"))) {
        if (call.isEmpty()) {
            *error = tr("The radio has no callsign for {CALL}. Set it in Radio Setup (Setup › Radio › Callsign).");
            return {};
        }
        out.replace(QLatin1String("{CALL}"), call);
    }
    if (out.contains(QLatin1String("{HIS}"))) {
        if (m_workedCall.isEmpty()) {
            *error = tr("No call for {HIS}: tap a heard call on the Digi tab or type it in the Log tab's Call field.");
            return {};
        }
        out.replace(QLatin1String("{HIS}"), m_workedCall);
    }
    if (out.contains(QLatin1String("{GRID}"))) {
        if (myGrid().isEmpty()) {
            *error = tr("No locator for {GRID}: set it in Radio Setup or the FTx tab.");
            return {};
        }
        out.replace(QLatin1String("{GRID}"), myGrid().toUpper());
    }
    out.replace(QLatin1String("{RST}"), QStringLiteral("599"));
    // Roadmap 8: the contest serial number (001 ...), nothing while it is off.
    out.replace(QLatin1String("{NR}"), cwSerialText());
    // The operator's first name from the lookup (QRZ's fname); a club's or
    // a special call's name is no first name (OE100OEVSV's "Austrian Amateur
    // Radio Society" went out as "TNX FOR QSO AUSTRIAN 73"). Without one the
    // word goes and the line reads on ("TNX FOR QSO 73").
    QString name;
    if (m_callLookup.value(QStringLiteral("call")).toString().compare(m_workedCall, Qt::CaseInsensitive) == 0) {
        const QString first = m_callLookup.value(QStringLiteral("firstName")).toString().simplified();
        if (!first.isEmpty() && first.count(QLatin1Char(' ')) <= 1 && !first.contains(QLatin1Char('"'))) {
            name = first.section(QLatin1Char(' '), 0, 0).toUpper();
        }
    }
    out.replace(QLatin1String("{NAME}"), name);
    static const QRegularExpression spaces(QStringLiteral("[ ]{2,}"));
    out.replace(spaces, QStringLiteral(" "));
    return out;
}

QString MobileEngine::previewText(const QString& text) const
{
    QString error;
    const QString expanded = expandTextMacro(text, &error);
    if (!error.isEmpty()) {
        return error;
    }
    QString shown = (pskActive() && isOlivia(textMode()) ? OliviaCodec::sendable(expanded) : pskActive() ? PskEncoder::sendable(expanded) : RttyEncoder::sendable(expanded)).trimmed();
    shown.replace(QStringLiteral("\r\n"), QStringLiteral(" / "));
    return shown;
}

bool MobileEngine::sendTextMacro(int index)
{
    const QVariantList list = textMacros();
    if (index < 0 || index >= list.size()) {
        return false;
    }
    // Roadmap 451 (Ian Gilchrist VK1HF: "seems looping is not available in
    // the digital modes"): with Repeat on, a text macro is sent again after
    // the gap, as a CW memory or a voice macro. Keying for it is the
    // macro's own (m_macroKeying), so its PTT does not end the repeat.
    m_macroKeying = true;
    const bool sent = sendText(list.at(index).toMap().value(QStringLiteral("text")).toString());
    m_macroKeying = false;
    if (sent) {
        armMacroRepeat(QStringLiteral("text"), index);
    }
    return sent;
}

bool MobileEngine::sendText(const QString& text)
{
    const auto refuse = [this](const QString& why) {
        qCInfo(lcMobile).noquote() << "text TX refused:" << why;
        setLastError(why);
        return false;
    };
    if (!m_connected || !m_slice) {
        return refuse(tr("Not connected to a radio."));
    }
    if (!textModeActive()) {
        return refuse(tr("Choose the mode first on the Digi tab: RTTY (and how it is received), PSK31 or PSK63."));
    }
    if (textMode() == QLatin1String("SSTV")) {
        return refuse(tr("SSTV sends pictures, not text: use its Send slots on the Digi tab."));
    }
    const bool js8 = isJs8(textMode());
    if (!transmitAvailable()) {
        return refuse(transmitUnavailableReason());
    }
    if (const QString other = txElsewhere(); !other.isEmpty()) {
        return refuse(other);
    }
    if (txLocked()) {
        return refuse(tr("Transmit is locked (SB): hold PTT for a second to unlock it."));
    }
    if (!m_slice->isTxSlice()) {
        return refuse(tr("Slice %1 is not the TX slice: make it TX to send %2 from it.").arg(m_slice->letter(), textMode()));
    }
    if (m_digiTransmitting || m_digiState != QLatin1String("idle")) {
        return refuse(tr("FT8 / FT4 is transmitting: halt it on the FTx tab first."));
    }
    if (m_pttHeld && !m_textTransmitting) {
        return refuse(tr("PTT is held: release it first."));
    }
    QString error;
    const QString expanded = expandTextMacro(text, &error);
    if (!error.isEmpty()) {
        return refuse(error);
    }
    // Roadmap 468: JS8's frames, sent from the next period's start.
    if (js8) {
        if (m_textTransmitting || m_js8TxTimer.isActive()) {
            return refuse(tr("JS8 is transmitting: wait for it or Stop it."));
        }
        const QString call = digiMyCall();
        if (call.isEmpty()) {
            return refuse(tr("No callsign: Radio Setup › Logging › Station."));
        }
        QString to = js8To();
        if (to == QLatin1String("@ALLCALL")) {
            to.clear();
        }
        const QList<QPair<QString, int>> frames = Js8Engine::frames(call, myGrid(), to, expanded.toUpper().trimmed());
        if (frames.isEmpty()) {
            return refuse(tr("Nothing JS8 can send in that text."));
        }
        m_js8TxFrames = frames;
        const qint64 now = Ft8Engine::nowMs();
        qint64 start = Js8Engine::periodStartMs(now) + 15000;
        if (start - now < 1500) {
            start += 15000;
        }
        m_js8TxTimer.setSingleShot(true);
        disconnect(&m_js8TxTimer, nullptr, this, nullptr);
        connect(&m_js8TxTimer, &QTimer::timeout, this, &MobileEngine::js8StartTx);
        m_js8TxTimer.start(int(start - now - 300));
        Js8Line line;
        line.ms = line.firstMs = start;
        line.freq = m_js8TxHz;
        line.text = (to.isEmpty() ? QString() : to + QLatin1Char(' ')) + expanded.toUpper().trimmed();
        line.from = call;
        line.tx = true;
        line.closed = true;
        m_js8Lines.append(line);
        qCInfo(lcMobile).noquote() << QStringLiteral("JS8 TX: %1 frame(s) at %2 Hz from %3 UTC: %4")
                                          .arg(frames.size()).arg(m_js8TxHz)
                                          .arg(QDateTime::fromMSecsSinceEpoch(start, QTimeZone::UTC).toString(QStringLiteral("HH:mm:ss")), line.text);
        emit js8Changed();
        return true;
    }
    if (pskActive() && isOlivia(textMode()) ? OliviaCodec::sendable(expanded).trimmed().isEmpty()
        : pskActive()                     ? PskEncoder::sendable(expanded).trimmed().isEmpty()
                                          : RttyEncoder::sendable(expanded).trimmed().isEmpty()) {
        return refuse(pskActive() ? tr("Nothing %1 can send in that text (ASCII goes).").arg(isOlivia(textMode()) ? QStringLiteral("Olivia") : QStringLiteral("PSK"))
                                  : tr("Nothing RTTY can send in that text (letters, figures and . , ? / ( ) - : ' go)."));
    }
    m_textTxQueue << expanded;
    if (!m_textTransmitting) {
        startTextTx();
    } else {
        qCInfo(lcMobile) << "text TX: queued after the text going out," << m_textTxQueue.size() << "waiting";
    }
    return true;
}

void MobileEngine::startTextTx()
{
    if (m_textTxQueue.isEmpty() || !m_slice) {
        return;
    }
    const QString text = m_textTxQueue.takeFirst();
    const double amplitude = std::pow(10.0, m_digiTxLevelDb / 20.0);
    QString sent;
    QByteArray audio;
    QString what;
    if (pskActive() && isOlivia(textMode())) {
        // Olivia on the centre set, as fldigi sends on its cursor: the
        // decoder's offset after a signal has ended can be anywhere within
        // its search, so it never moves the transmission.
        const QVariantMap k = psk();
        OliviaCodec::Params p;
        p.tones = k.value(QStringLiteral("tones")).toInt();
        p.bandwidth = k.value(QStringLiteral("bandwidth")).toInt();
        p.centreHz = k.value(QStringLiteral("carrierHz")).toDouble();
        p.sampleRate = kTextSampleRate;
        p.amplitude = amplitude;
        audio = OliviaCodec::encode(text, p, &sent);
        what = QStringLiteral("%1 in %2 at %3 Hz (%4 MHz)")
                   .arg(k.value(QStringLiteral("mode")).toString(), k.value(QStringLiteral("via")).toString())
                   .arg(p.centreHz, 0, 'f', 1)
                   .arg(m_slice->frequency() + (m_slice->mode() == QLatin1String("DIGL") ? -1.0 : 1.0) * p.centreHz / 1e6, 0, 'f', 6);
    } else if (pskActive()) {
        // On the frequency it is received on (AFC's), as fldigi sends.
        const QVariantMap k = psk();
        PskEncoder::Params p;
        p.carrierHz = k.value(QStringLiteral("trackedHz")).toDouble();
        p.baud = k.value(QStringLiteral("baud")).toDouble();
        p.sampleRate = kTextSampleRate;
        p.amplitude = amplitude;
        audio = PskEncoder::encode(text, p, &sent);
        what = QStringLiteral("%1 in %2 at %3 Hz (%4 MHz)")
                   .arg(k.value(QStringLiteral("mode")).toString(), k.value(QStringLiteral("via")).toString())
                   .arg(p.carrierHz, 0, 'f', 1)
                   .arg(k.value(QStringLiteral("carrierMhz")).toDouble(), 0, 'f', 6);
    } else {
        // The tones as this way receives them, the mark the higher radio
        // frequency: the lower tone on lower sideband (the RTTY mode, DIGL),
        // the upper on upper sideband (DIGU). Reverse is left out on purpose.
        const QVariantMap r = rtty();
        const QString via = r.value(QStringLiteral("via")).toString();
        const double tone = r.value(QStringLiteral("markHz")).toDouble();
        const double shift = r.value(QStringLiteral("shiftHz")).toDouble();
        const bool usb = via == QLatin1String("DIGU");
        RttyEncoder::Params p;
        p.markHz = usb ? tone + shift : tone;
        p.spaceHz = usb ? tone : tone + shift;
        p.baud = r.value(QStringLiteral("baud")).toDouble();
        p.sampleRate = kTextSampleRate;
        p.amplitude = amplitude;
        audio = RttyEncoder::encode(text, p, &sent);
        what = QStringLiteral("RTTY in %1, mark %2 Hz, space %3 Hz, %4 baud").arg(via).arg(p.markHz).arg(p.spaceHz).arg(p.baud);
    }
    // Roadmap 467: with RSID on, fldigi's identifier leads each
    // transmission (not the texts queued after it while keyed), on the
    // signal's centre: Olivia's centre, PSK's carrier, RTTY's tones' middle.
    if (rsidOn() && !m_textTransmitting) {
        QString name;
        double centre = 0.0;
        if (pskActive()) {
            const QVariantMap k = psk();
            name = k.value(QStringLiteral("mode")).toString();
            centre = isOlivia(textMode()) ? k.value(QStringLiteral("carrierHz")).toDouble() : k.value(QStringLiteral("trackedHz")).toDouble();
        } else {
            const QVariantMap r = rtty();
            const double baud = r.value(QStringLiteral("baud")).toDouble();
            name = baud < 47.0 ? QStringLiteral("RTTY 45") : baud < 60.0 ? QStringLiteral("RTTY 50") : QStringLiteral("RTTY 75");
            centre = r.value(QStringLiteral("markHz")).toDouble() + r.value(QStringLiteral("shiftHz")).toDouble() / 2.0;
        }
        const int code = RsidCodec::codeFor(name);
        if (code >= 0 && centre > 0.0) {
            audio.prepend(RsidCodec::burst(code, centre, kTextSampleRate, amplitude));
            what += QStringLiteral(", RSID %1 first").arg(name);
        }
    }
    const int durationMs = int(qint64(audio.size() / int(sizeof(float))) * 1000 / kTextSampleRate);

    RadioModel& rm = m_session.radioModel();
    if (!m_textTransmitting) {
        rm.setDigitalVoiceTxSlice(m_slice->sliceId());
        // As for FT8 / FT4: a speech processor left on distorts the tones.
        if (procEnabled()) {
            m_textProcRestore = true;
            setProcEnabled(false);
        }
        m_digiKeying = true;
        setPtt(true, QStringLiteral("%1 transmit").arg(textMode()));
        m_digiKeying = false;
        if (!m_pttHeld) {
            rm.setDigitalVoiceTxSlice(-1);
            if (m_textProcRestore) {
                m_textProcRestore = false;
                setProcEnabled(true);
            }
            m_textTxQueue.clear();
            setLastError(tr("Transmit refused."));
            return;
        }
        m_textTransmitting = true;
        emit textTxChanged();
    }
    // What goes out shows in the received text as this station's ([TX]
    // lines, which the heard calls leave out).
    QString shown = sent;
    shown.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    QStringList lines = shown.split(QLatin1Char('\n'));
    if (!lines.isEmpty() && lines.last().isEmpty()) {
        lines.removeLast();
    }
    for (QString& line : lines) {
        line.prepend(QStringLiteral("[TX] "));
    }
    const bool atLineStart = m_rttyDecodedText.isEmpty() || m_rttyDecodedText.endsWith(QLatin1Char('\n'));
    appendRttyDecoded((atLineStart ? QString() : QStringLiteral("\n")) + lines.join(QLatin1Char('\n')) + QLatin1Char('\n'));
    emit rttyDecoderChanged();

    AudioEngine* engine = m_audio;
    QMetaObject::invokeMethod(engine, [engine, audio] { engine->playTxDigital(audio); }, Qt::QueuedConnection);
    // Never left keyed: if the audio has not ended 2 s after it should, stop.
    const int seq = ++m_textTxSeq;
    QTimer::singleShot(durationMs + 2000, this, [this, seq] {
        if (m_textTransmitting && seq == m_textTxSeq) {
            qCWarning(lcMobile) << "text TX: the audio did not end in time; unkeying";
            stopTextTx();
        }
    });
    qCInfo(lcMobile).noquote() << QStringLiteral("text TX: %1, %2 characters, %3 s, TX level %4 dB")
                                      .arg(what)
                                      .arg(sent.size())
                                      .arg(durationMs / 1000.0, 0, 'f', 1)
                                      .arg(m_digiTxLevelDb);
}

void MobileEngine::onTextTxFinished()
{
    // More waiting: on without unkeying (each has its own mark lead).
    if (!m_textTxQueue.isEmpty() && m_pttHeld) {
        startTextTx();
        return;
    }
    m_textTransmitting = false;
    ++m_textTxSeq;
    releasePtt(QStringLiteral("%1 sent").arg(textMode()));
    // A repeating text macro: the gap from the radio's unkey (roadmap 451).
    if (m_repeatSending && m_repeatKind == QLatin1String("text")) {
        if (m_session.radioModel().isRadioTransmitting()) {
            m_repeatAwaitUnkey = true;
            m_repeatUnkeyFallback.start();
        } else {
            scheduleMacroRepeat();
        }
    }
    if (m_textProcRestore) {
        m_textProcRestore = false;
        setProcEnabled(true);
    }
    m_session.radioModel().setDigitalVoiceTxSlice(-1);
    qCInfo(lcMobile) << "text TX: done";
    emit textTxChanged();
}

QVariantList MobileEngine::textFrequencies(const QString& mode, const QString& plan) const
{
    // Roadmap 468: JS8's dial frequencies (JS8Call's own list).
    if (isJs8(mode)) {
        static const struct { const char* band; double mhz; } js8[] = {
            {"160m", 1.842}, {"80m", 3.578}, {"40m", 7.078}, {"30m", 10.130}, {"20m", 14.078}, {"17m", 18.104},
            {"15m", 21.078}, {"12m", 24.922}, {"10m", 28.078}, {"6m", 50.318}};
        QVariantList out;
        for (const auto& b : js8) {
            out.append(QVariantMap{{QStringLiteral("band"), QString::fromLatin1(b.band)}, {QStringLiteral("mhz"), b.mhz}});
        }
        Q_UNUSED(plan);
        return out;
    }
    const bool psk = isPsk(mode);
    const bool olivia = isOlivia(mode);
    if (!psk && !olivia && mode != QLatin1String("RTTY")) {
        return {};
    }
    const int region = planRegionIndex(plan);
    QVariantList out;
    for (const TextBandFreq& b : kTextBandFreqs) {
        const double mhz = olivia ? b.olivia[region] : psk ? b.psk[region] : b.rtty[region];
        if (mhz > 0.0) {
            out.append(QVariantMap{{QStringLiteral("band"), QString::fromLatin1(b.band)}, {QStringLiteral("mhz"), mhz}});
        }
    }
    return out;
}

void MobileEngine::textTune(double mhz)
{
    if (!m_slice || mhz <= 0.0 || m_textTransmitting) {
        return;
    }
    // Another band than this slice's panadapter's other slices: a
    // panadapter of its own first (roadmap 92), as FT8 / FT4's band buttons.
    if (const QString band = BandSettings::bandForFrequency(mhz);
        band != BandSettings::bandForFrequency(m_slice->frequency())
        && moveSliceToOwnPan(band, [this, mhz] { textTune(mhz); })) {
        return;
    }
    // The slice left the mode (USB on the new band, say): the mode first,
    // as its button would set it (RTTY in the way chosen, PSK in DIGU).
    if (!textModeActive()) {
        setTextMode(textMode());
    }
    // Olivia's calling frequencies are dials with the centre at 1500 Hz.
    if (isOlivia(textMode())) {
        setPsk(QStringLiteral("carrier"), 1500.0);
    }
    // The band plan lock leaves the mode as this set it (a band button's).
    m_modeSetClock.restart();
    m_slice->tuneAndRecenter(mhz);
    qCInfo(lcMobile).noquote() << QStringLiteral("text: tuned %1 MHz for %2 in %3")
                                      .arg(mhz, 0, 'f', 3).arg(textMode(), m_slice->mode());
    // Recentred on the dial, half the display showed the side no signal of
    // the mode is on: once the pan has followed, its centre goes where the
    // mode's signals are, the zoom kept. PSK: the 0-3 kHz audio band (as
    // FT8's band buttons); RTTY: between the mark and the space (the radio's
    // RTTY mode: the dial is the mark, the space below it; AFSK: the tones
    // below the dial in DIGL, above it in DIGU).
    const QPointer<SliceModel> tuned(m_slice.data());
    QTimer::singleShot(800, this, [this, tuned] {
        if (!tuned || !textModeActive() || m_slice != tuned) {
            return;
        }
        const QString mode = tuned->mode();
        const double sign = mode == QLatin1String("DIGL") || mode == QLatin1String("RTTY") ? -1.0 : 1.0;
        double offsetHz = 1500.0;
        if (!pskActive()) {
            const QVariantMap r = rtty();
            const double toneHz = r.value(QStringLiteral("markHz")).toDouble();
            const double shiftHz = r.value(QStringLiteral("shiftHz")).toDouble();
            offsetHz = mode == QLatin1String("RTTY") ? shiftHz / 2.0 : toneHz + shiftHz / 2.0;
        }
        const double centre = tuned->frequency() + sign * offsetHz / 1e6;
        qCInfo(lcMobile).noquote() << QStringLiteral("text: pan centre %1 MHz (%2 Hz %3 the dial)")
                                          .arg(centre, 0, 'f', 6).arg(qRound(offsetHz))
                                          .arg(sign > 0 ? QStringLiteral("above") : QStringLiteral("below"));
        m_session.radioModel().requestPanCenter(tuned->panId(), centre);
    });
}

void MobileEngine::stopTextTx()
{
    cancelMacroRepeat(QStringLiteral("Stop"));
    m_textTxQueue.clear();
    // Roadmap 468: a JS8 message waiting for its period goes too.
    if (m_js8TxTimer.isActive()) {
        m_js8TxTimer.stop();
        m_js8TxFrames.clear();
        emit js8Changed();
    }
    if (!m_textTransmitting) {
        return;
    }
    QMetaObject::invokeMethod(m_audio, &AudioEngine::stopTxClip, Qt::QueuedConnection);
    appendRttyDecoded(QStringLiteral("[TX] (stopped)\n"));
    onTextTxFinished();
    emit rttyDecoderChanged();
}

QString MobileEngine::textMode() const
{
    // The radio's RTTY mode is RTTY whatever was chosen last.
    if (m_slice && m_slice->mode() == QLatin1String("RTTY")) {
        return QStringLiteral("RTTY");
    }
    const QString mode = AppSettings::instance().value(kTextModeKey, QStringLiteral("RTTY")).toString();
    return isPsk(mode) || isOlivia(mode) || isJs8(mode) || mode == QLatin1String("SSTV") ? mode : QStringLiteral("RTTY");
}

// PSK31, PSK63 and (roadmap 453) Olivia: the DIGU keyboard modes received
// on a frequency tapped on the display, which share this machinery.
bool MobileEngine::pskActive() const
{
    if (!m_slice || !(isPsk(textMode()) || isOlivia(textMode())) || m_digiOn || radeActive()) {
        return false;
    }
    const QString mode = m_slice->mode();
    return mode == QLatin1String("DIGU") || mode == QLatin1String("DIGL");
}

QVariantMap MobileEngine::psk() const
{
    if (isOlivia(textMode())) {
        // Olivia in the same map: its centre as the carrier, half its
        // bandwidth as the "baud" (the display's band is twice that wide).
        const int tones = oliviaTones();
        const int bw = oliviaBandwidth();
        const double centre = oliviaCentreClamp(AppSettings::instance().value(kOliviaCentreKey, QString::number(kOliviaDefaultCentreHz)).toDouble());
        const bool running = m_oliviaDecoder && m_oliviaDecoder->isRunning();
        const double tracked = running && m_pskLocked ? centre + m_oliviaOffsetHz : centre;
        const QString via = m_slice ? m_slice->mode() : QString();
        const double sign = via == QLatin1String("DIGL") ? -1.0 : 1.0;
        const double dial = m_slice ? m_slice->frequency() : 0.0;
        return {{QStringLiteral("mode"), QStringLiteral("Olivia %1/%2").arg(tones).arg(bw)},
                {QStringLiteral("olivia"), true},
                {QStringLiteral("tones"), tones},
                {QStringLiteral("bandwidth"), bw},
                {QStringLiteral("baud"), bw / 2.0},
                {QStringLiteral("carrierHz"), centre},
                {QStringLiteral("trackedHz"), tracked},
                {QStringLiteral("carrierMhz"), dial + sign * tracked / 1e6},
                {QStringLiteral("afc"), false},
                // Roadmap 464: the decoder kept on the centre set.
                {QStringLiteral("lock"), oliviaLocked()},
                {QStringLiteral("quality"), running ? std::max(0, m_pskQuality) : 0},
                {QStringLiteral("snr"), running ? m_oliviaSnr : 0.0},
                {QStringLiteral("locked"), running && m_pskLocked},
                {QStringLiteral("via"), via}};
    }
    const QString mode = isPsk(textMode()) ? textMode() : QStringLiteral("PSK31");
    const double carrier = std::clamp(AppSettings::instance().value(kPskCarrierKey, QString::number(kPskDefaultCarrierHz)).toDouble(), 200.0, 3000.0);
    const bool running = m_pskDecoder && m_pskDecoder->isRunning();
    const double tracked = running && m_pskTrackedHz > 0.0 ? m_pskTrackedHz : carrier;
    const QString via = m_slice ? m_slice->mode() : QString();
    const double sign = via == QLatin1String("DIGL") ? -1.0 : 1.0;
    const double dial = m_slice ? m_slice->frequency() : 0.0;
    return {{QStringLiteral("mode"), mode},
            {QStringLiteral("baud"), mode == QLatin1String("PSK63") ? 62.5 : 31.25},
            {QStringLiteral("carrierHz"), carrier},
            {QStringLiteral("trackedHz"), tracked},
            {QStringLiteral("carrierMhz"), dial + sign * tracked / 1e6},
            {QStringLiteral("afc"), AppSettings::instance().value(kPskAfcKey, QStringLiteral("True")).toString() == QLatin1String("True")},
            {QStringLiteral("quality"), running ? std::max(0, m_pskQuality) : 0},
            {QStringLiteral("locked"), running && m_pskLocked},
            {QStringLiteral("via"), via}};
}

void MobileEngine::setTextMode(const QString& mode)
{
    if (!m_slice || (mode != QLatin1String("RTTY") && !isPsk(mode) && !isOlivia(mode) && !isJs8(mode) && mode != QLatin1String("SSTV"))) {
        return;
    }
    if (mode == QLatin1String("RTTY")) {
        AppSettings::instance().setValue(kTextModeKey, mode);
        AppSettings::instance().save();
        // RTTY's standard way unless RTTY is already received some way.
        if (!rttyActive()) {
            setRttyVia(QStringLiteral("RTTY"));
        } else {
            updateRttyDecoder();
        }
        qCInfo(lcMobile) << "Digi text mode RTTY";
        return;
    }
    AppSettings::instance().setValue(kTextModeKey, mode);
    // RTTY's DIGL / DIGU choice gives way; FT8 / FT4 decode every DIGU slice.
    AppSettings::instance().setValue(QStringLiteral("MobileRttyDigital"), QStringLiteral("False"));
    AppSettings::instance().save();
    if (m_digiOn) {
        qCInfo(lcMobile) << mode << "on the Digi tab: FT8 / FT4 decoding off";
        setDigiRunning(false);
    }
    qCInfo(lcMobile) << "Digi text mode" << mode << "on slice" << m_slice->letter();
    // SSTV is heard on the slice's own sideband (14.230 USB, 7.165 LSB).
    if (mode == QLatin1String("SSTV")) {
        updateRttyDecoder();
        emit sstvChanged();
        return;
    }
    if (m_slice->mode() != QLatin1String("DIGU") && m_slice->mode() != QLatin1String("DIGL")) {
        setMode(QStringLiteral("DIGU"));  // modeChanged brings the decoder
    } else {
        updateRttyDecoder();
    }
}

void MobileEngine::setPsk(const QString& key, const QVariant& value)
{
    if (key == QLatin1String("carrier") && isOlivia(textMode())) {
        const double hz = oliviaCentreClamp(value.toDouble());
        AppSettings::instance().setValue(kOliviaCentreKey, QString::number(std::lround(hz)));
        m_oliviaOffsetHz = 0.0;
        if (m_oliviaDecoder) {
            m_oliviaDecoder->setCentreHz(double(std::lround(hz)));
        }
        resetRttyGate();
    } else if (key == QLatin1String("lock")) {
        // Roadmap 464 (Ian Gilchrist VK1HF): Olivia's decoder keeps to the
        // centre typed and a tap on the display does not move it.
        AppSettings::instance().setValue(QStringLiteral("MobileOliviaLock"), value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
        if (m_oliviaDecoder) {
            m_oliviaDecoder->setLocked(value.toBool());
        }
        m_oliviaOffsetHz = 0.0;
        qCInfo(lcMobile) << "Olivia centre lock:" << value.toBool();
    } else if (key == QLatin1String("olivia")) {
        // "TONES/BANDWIDTH", e.g. "8/250".
        const QStringList parts = value.toString().split(QLatin1Char('/'));
        if (parts.size() != 2) {
            return;
        }
        AppSettings::instance().setValue(kOliviaTonesKey, parts.at(0));
        AppSettings::instance().setValue(kOliviaBandwidthKey, parts.at(1));
        // The centre kept where the new band fits.
        const double centre = oliviaCentreClamp(AppSettings::instance().value(kOliviaCentreKey, QString::number(kOliviaDefaultCentreHz)).toDouble());
        AppSettings::instance().setValue(kOliviaCentreKey, QString::number(std::lround(centre)));
        if (m_oliviaDecoder) {
            m_oliviaDecoder->setMode(oliviaTones(), oliviaBandwidth());
            m_oliviaDecoder->setCentreHz(centre);
        }
        m_oliviaOffsetHz = 0.0;
        resetRttyGate();
        qCInfo(lcMobile).noquote() << QStringLiteral("Olivia %1/%2 at %3 Hz").arg(oliviaTones()).arg(oliviaBandwidth()).arg(centre);
    } else if (key == QLatin1String("carrier")) {
        const double hz = std::clamp(value.toDouble(), 200.0, 3000.0);
        AppSettings::instance().setValue(kPskCarrierKey, QString::number(std::lround(hz)));
        m_pskTrackedHz = double(std::lround(hz));
        if (m_pskDecoder) {
            m_pskDecoder->setCarrierHz(double(std::lround(hz)));
        }
        resetRttyGate();
    } else if (key == QLatin1String("afc")) {
        AppSettings::instance().setValue(kPskAfcKey, value.toBool() ? QStringLiteral("True") : QStringLiteral("False"));
        if (m_pskDecoder) {
            m_pskDecoder->setAfc(value.toBool());
        }
    } else {
        return;
    }
    AppSettings::instance().save();
    emit rttyDecoderChanged();
}

bool MobileEngine::rsidOn() const
{
    return AppSettings::instance().value(QStringLiteral("MobileRsid"), QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::updateRsid()
{
    if (!m_rsid) {
        return;
    }
    // While a keyboard mode receives (RTTY, PSK, Olivia; not SSTV) and RSID
    // is on. A lower sideband turns the burst's tones round (RTTY, DIGL).
    const bool run = rsidOn() && m_connected && rttyDecoderEnabled() && textModeActive() && textMode() != QLatin1String("SSTV");
    if (run != m_rsid->isEnabled()) {
        qCInfo(lcMobile) << "RSID detector" << (run ? "on" : "off");
    }
    m_rsid->setReverse(m_slice && (m_slice->mode() == QLatin1String("DIGL") || m_slice->mode() == QLatin1String("RTTY")));
    m_rsid->setEnabled(run);
}

void MobileEngine::onRsidDetected(int code, double centreHz)
{
    const QString name = RsidCodec::nameFor(code);
    if (name.isEmpty() || m_textTransmitting) {
        return;
    }
    const double hz = double(std::lround(centreHz));
    qCInfo(lcMobile).noquote() << QStringLiteral("RSID: %1 heard at %2 Hz").arg(name).arg(hz, 0, 'f', 0);
    if (name.startsWith(QLatin1String("Olivia "))) {
        if (!isOlivia(textMode())) {
            setTextMode(QStringLiteral("Olivia"));
        }
        setPsk(QStringLiteral("olivia"), name.mid(7));
        if (!oliviaLocked()) {
            setPsk(QStringLiteral("carrier"), hz);
        }
    } else if (name == QLatin1String("PSK31") || name == QLatin1String("PSK63")) {
        if (textMode() != name) {
            setTextMode(name);
        }
        setPsk(QStringLiteral("carrier"), hz);
    } else if (name.startsWith(QLatin1String("RTTY "))) {
        if (textMode() != QLatin1String("RTTY")) {
            setTextMode(QStringLiteral("RTTY"));
        }
        const int baud = name.mid(5).toInt();
        setRtty(QStringLiteral("baud"), baud == 45 ? 45.45 : double(baud));
    }
    const bool atLineStart = m_rttyDecodedText.isEmpty() || m_rttyDecodedText.endsWith(QLatin1Char('\n'));
    appendRttyDecoded((atLineStart ? QString() : QStringLiteral("\n"))
                      + tr("[RSID: %1 at %2 Hz, receiving it]").arg(name).arg(hz, 0, 'f', 0) + QLatin1Char('\n'));
    emit rttyDecoderChanged();
}

void MobileEngine::testRsid(const QString& mode, double hz)
{
    const int code = RsidCodec::codeFor(mode);
    if (code < 0 || !m_rsid) {
        qCInfo(lcMobile).noquote() << "RSID test: no code for" << mode;
        return;
    }
    if (!m_rsid->isEnabled()) {
        qCInfo(lcMobile) << "RSID test: the detector is off (RSID, a keyboard mode receiving)";
        return;
    }
    // The burst at the receive audio's rate, with a little noise under it,
    // as if heard on the slice.
    const QByteArray burst = RsidCodec::burst(code, hz, DecoderPcmBlock::kSampleRateHz, 0.3);
    QVector<float> pcm(int(burst.size() / sizeof(float)) + DecoderPcmBlock::kSampleRateHz);
    const float* b = reinterpret_cast<const float*>(burst.constData());
    quint32 seed = 12345;
    for (int i = 0; i < pcm.size(); ++i) {
        seed = seed * 1664525u + 1013904223u;
        const float noise = (float((seed >> 8) & 0xffff) / 65535.0f - 0.5f) * 0.05f;
        pcm[i] = noise + (i < int(burst.size() / sizeof(float)) ? b[i] : 0.0f);
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("RSID test: %1 (code %2) at %3 Hz fed").arg(mode).arg(code).arg(hz, 0, 'f', 0);
    m_rsid->feedMono(pcm.constData(), pcm.size(), DecoderPcmBlock::kSampleRateHz);
}

bool MobileEngine::oliviaLocked() const
{
    return AppSettings::instance().value(QStringLiteral("MobileOliviaLock"), QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::pskTap(double mhz)
{
    if (!pskActive() || !m_slice) {
        return;
    }
    const double sign = m_slice->mode() == QLatin1String("DIGL") ? -1.0 : 1.0;
    const double hz = sign * (mhz - m_slice->frequency()) * 1e6;
    if (hz < 200.0 || hz > 3000.0) {
        setLastError(isOlivia(textMode())
                         ? tr("Tap the middle of an Olivia signal inside the slice's passband (200-3000 Hz above the frequency in DIGU).")
                         : tr("Tap a PSK signal inside the slice's passband (200-3000 Hz above the frequency in DIGU)."));
        return;
    }
    if (isOlivia(textMode()) && oliviaLocked()) {
        // Roadmap 464: the locked centre stays where it was typed.
        qCInfo(lcMobile).noquote() << QStringLiteral("Olivia tap at %1 Hz: the centre is locked").arg(hz, 0, 'f', 1);
        setLastError(tr("Olivia's centre is locked: turn Lock off to move it with a tap."));
        return;
    }
    qCInfo(lcMobile).noquote() << QStringLiteral("%1 tap: %2 MHz, at %3 Hz").arg(textMode()).arg(mhz, 0, 'f', 6).arg(hz, 0, 'f', 1);
    setPsk(QStringLiteral("carrier"), hz);
}

void MobileEngine::updatePskDecoder(bool run)
{
    if (!m_pskDecoder) {
        return;
    }
    // Olivia (roadmap 453) in PSK's place.
    const bool olivia = run && isOlivia(textMode());
    if (m_oliviaDecoder) {
        if (olivia) {
            const QVariantMap k = psk();
            m_oliviaDecoder->setMode(oliviaTones(), oliviaBandwidth());
            m_oliviaDecoder->setCentreHz(k.value(QStringLiteral("carrierHz")).toDouble());
            m_oliviaDecoder->setLocked(oliviaLocked());
            if (!m_oliviaDecoder->isRunning()) {
                m_oliviaOffsetHz = 0.0;
                m_oliviaDecoder->start();
                qCInfo(lcMobile) << "Olivia decoder on:" << k.value(QStringLiteral("mode")).toString() << "in"
                                 << k.value(QStringLiteral("via")).toString() << "centre" << k.value(QStringLiteral("carrierHz")).toDouble() << "Hz";
            }
        } else if (m_oliviaDecoder->isRunning()) {
            m_oliviaDecoder->stop();
            m_pskLocked = false;
            m_pskQuality = 0;
            m_oliviaSnr = 0.0;
            qCInfo(lcMobile) << "Olivia decoder off";
        }
    }
    if (olivia) {
        run = false;  // PSK's decoder off
    }
    if (run) {
        const QVariantMap k = psk();
        m_pskDecoder->setBaud(k.value(QStringLiteral("baud")).toDouble());
        m_pskDecoder->setAfc(k.value(QStringLiteral("afc")).toBool());
        if (!m_pskDecoder->isRunning()) {
            m_pskDecoder->setCarrierHz(k.value(QStringLiteral("carrierHz")).toDouble());
            m_pskTrackedHz = k.value(QStringLiteral("carrierHz")).toDouble();
            m_pskDecoder->start();
            qCInfo(lcMobile) << "PSK decoder on:" << k.value(QStringLiteral("mode")).toString() << "in"
                             << k.value(QStringLiteral("via")).toString() << "carrier" << k.value(QStringLiteral("carrierHz")).toDouble() << "Hz";
        }
    } else if (m_pskDecoder->isRunning()) {
        m_pskDecoder->stop();
        m_pskLocked = false;
        m_pskQuality = 0;
        qCInfo(lcMobile) << "PSK decoder off";
    }
}

void MobileEngine::testPskFeed(const QString& text, double offsetHz)
{
    // Olivia (roadmap 453) through its own decoder.
    const bool olivia = isOlivia(textMode());
    if (olivia ? !m_oliviaDecoder || !m_oliviaDecoder->isRunning() : !m_pskDecoder || !m_pskDecoder->isRunning()) {
        qCWarning(lcMobile) << "PSK test: the decoder is not running";
        return;
    }
    const QVariantMap k = psk();
    QByteArray audio;
    double carrierHz = k.value(QStringLiteral("carrierHz")).toDouble() + offsetHz;
    if (olivia) {
        OliviaCodec::Params p;
        p.tones = k.value(QStringLiteral("tones")).toInt();
        p.bandwidth = k.value(QStringLiteral("bandwidth")).toInt();
        p.centreHz = carrierHz;
        p.sampleRate = kTextSampleRate;
        p.amplitude = 0.3;
        audio = OliviaCodec::encode(text + QLatin1Char('\n'), p);
        // The decoder prints a block a few blocks late (its integration):
        // band noise after the signal, as off the air, carries the end out
        // before the radio's audio returns (a new source starts it afresh).
        const double block = 64.0 * p.tones / p.bandwidth;
        audio.append(QByteArray(qsizetype(block * 6.0 * kTextSampleRate) * qsizetype(sizeof(float)), '\0'));
    } else {
        PskEncoder::Params p;
        p.carrierHz = carrierHz;
        p.baud = k.value(QStringLiteral("baud")).toDouble();
        p.sampleRate = kTextSampleRate;
        p.amplitude = 0.3;
        // A line of its own, as an over ends.
        audio = PskEncoder::encode(text + QLatin1Char('\n'), p);
    }
    const auto* f = reinterpret_cast<const float*>(audio.constData());
    auto samples = std::make_shared<std::vector<float>>(f, f + audio.size() / int(sizeof(float)));
    // A little noise, as off the air.
    quint32 seed = 12345;
    for (float& v : *samples) {
        seed = seed * 1664525u + 1013904223u;
        v += float((seed >> 8) / double(1 << 24) - 0.5) * 0.06f;
    }
    qCInfo(lcMobile) << "PSK test:" << text.size() << "characters," << samples->size() / double(kTextSampleRate) << "s at"
                     << carrierHz << "Hz," << k.value(QStringLiteral("mode")).toString();
    // In real time, 100 ms at a time, the radio's audio held off meanwhile.
    m_rttyAudio->setEnabled(false);
    auto at = std::make_shared<size_t>(0);
    auto* timer = new QTimer(this);
    timer->setInterval(100);
    connect(timer, &QTimer::timeout, this, [this, samples, at, timer, olivia] {
        const size_t n = std::min<size_t>(2400, samples->size() - *at);
        if (n == 0 || (olivia ? !m_oliviaDecoder || !m_oliviaDecoder->isRunning() : !m_pskDecoder || !m_pskDecoder->isRunning())) {
            timer->deleteLater();
            updateRttyDecoder();  // the radio's audio back
            return;
        }
        QByteArray stereo(int(n * 2 * sizeof(float)), Qt::Uninitialized);
        auto* out = reinterpret_cast<float*>(stereo.data());
        for (size_t i = 0; i < n; ++i) {
            out[2 * i] = out[2 * i + 1] = (*samples)[*at + i];
        }
        *at += n;
        if (olivia) {
            m_oliviaDecoder->feedAudio(stereo);
        } else {
            m_pskDecoder->feedAudio(stereo);
        }
    });
    timer->start();
}

} // namespace AetherSDR::mobile
