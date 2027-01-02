// Roadmap 559 (Ian Gilchrist VK1HF, mail 2026-12-27: from a HamAlert alert
// straight to the station) and 273 (Tyler Akerman K0OTC): a link that tunes.
//
//   oksasdr://tune?freq=14.044&mode=CW&call=VK3PF&ref=VKFF-6017
//
// freq   MHz with a decimal point (needed); khz= in kHz instead is read too
// mode   CW, SSB, USB, LSB, AM, FM, FT8, FT4, RTTY, PSK31, DIGU ... (SSB
//        takes the band's sideband); none: the slice keeps its mode
// call   the station, for the Log tab, as a tapped spot gives it
// ref    its park, when it is one (US-0001, VKFF-6017)
// slice  the slice to move, by its letter (Tyler Akerman K0OTC runs four);
//        none: the slice in use
//
// Any web page or program can open a link, so it only does what a tapped
// spot does when a tap only tunes: the slice in use, or the one named,
// chosen as a tap on its button chooses it, moves. It NEVER
// transmits, and nothing else can be asked for. With no radio connected the
// wish waits kLinkKeepMs for one to be chosen.
// How a link reaches the app: LinkOpener.h.

#include "MobileEngine.h"

#include "core/AppSettings.h"
#include "core/SpotModeResolver.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QLoggingCategory>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QTimer>
#include <QUrlQuery>

#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kLinkAsksRadioKey = QStringLiteral("MobileLinkAsksRadio");
constexpr qint64 kLinkKeepMs = 15 * 60 * 1000;
// Android gives an app started from its recent apps the link it was first
// opened with again: LinkActivity.java adds when it was opened.
constexpr qint64 kLinkStaleMs = 2 * 60 * 1000;

bool isRadioMode(const QString& m)
{
    return m == QLatin1String("DIGU") || m == QLatin1String("DIGL");
}
} // namespace

bool MobileEngine::readLink(const QUrl& url, LinkTune* link, QString* why)
{
    if (url.scheme().compare(QLatin1String("oksasdr"), Qt::CaseInsensitive) != 0
        || url.host().compare(QLatin1String("tune"), Qt::CaseInsensitive) != 0) {
        *why = QStringLiteral("not a tune link");
        return false;
    }
    const QUrlQuery q(url);
    const auto value = [&q](const char* key) {
        return q.queryItemValue(QLatin1String(key), QUrl::FullyDecoded).trimmed();
    };
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (const QStringList at = q.allQueryItemValues(QStringLiteral("at")); !at.isEmpty()) {
        const qint64 opened = at.constLast().toLongLong();
        if (opened > 0 && now - opened > kLinkStaleMs) {
            *why = QStringLiteral("opened %1 s ago, Android gave it again").arg((now - opened) / 1000);
            return false;
        }
    }
    bool ok = false;
    double mhz = value("freq").replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
    if (!ok) {
        mhz = value("khz").replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok) / 1000.0;
    }
    if (!ok || !std::isfinite(mhz) || mhz < 0.03 || mhz > 30000.0) {
        *why = QStringLiteral("no frequency in it");
        return false;
    }
    static const QRegularExpression modeRe(QStringLiteral("^[A-Z0-9-]{1,12}$"));
    static const QRegularExpression callRe(QStringLiteral("^(?=.*[0-9])(?=.*[A-Z])[A-Z0-9/]{3,15}$"));
    static const QRegularExpression refRe(QStringLiteral("^[A-Z0-9]{1,6}-[0-9]{4,5}$"));
    QString mode = value("mode").toUpper();
    if (!modeRe.match(mode).hasMatch()) {
        mode.clear();
    }
    if (mode == QLatin1String("PHONE") || mode == QLatin1String("VOICE")) {
        mode = QStringLiteral("SSB");
    } else if (mode == QLatin1String("DATA") || mode == QLatin1String("DIGI") || mode == QLatin1String("DIGITAL")) {
        mode = QStringLiteral("DIGU");
    }
    // 60 m is worked on USB.
    if (mode == QLatin1String("SSB") && mhz > 5.2 && mhz < 5.5) {
        mode = QStringLiteral("USB");
    }
    const QString call = value("call").toUpper();
    const QString ref = value("ref").toUpper();
    static const QRegularExpression sliceRe(QStringLiteral("^[A-H]$"));
    const QString slice = value("slice").toUpper();
    *link = {std::round(mhz * 1e6) / 1e6, mode, callRe.match(call).hasMatch() ? call : QString(),
             refRe.match(ref).hasMatch() ? ref : QString(), sliceRe.match(slice).hasMatch() ? slice : QString(), now};
    return true;
}

// "14.044 MHz CW, VK3PF".
QString MobileEngine::linkText(const LinkTune& link)
{
    QString f = QString::number(link.mhz, 'f', 6);
    while (f.endsWith(QLatin1Char('0')) && f.size() - f.indexOf(QLatin1Char('.')) > 4) {
        f.chop(1);
    }
    QString text = QStringLiteral("%1 MHz").arg(f);
    if (!link.mode.isEmpty()) {
        text += QLatin1Char(' ') + link.mode;
    }
    if (!link.call.isEmpty()) {
        text += QStringLiteral(", ") + link.call;
    }
    if (!link.slice.isEmpty()) {
        text += QStringLiteral(", ") + tr("slice %1").arg(link.slice);
    }
    return text;
}

bool MobileEngine::linkWaiting() const
{
    const qint64 age = QDateTime::currentMSecsSinceEpoch() - m_link.atMs;
    return m_link.mhz > 0.0 && age >= 0 && age < kLinkKeepMs;
}

QString MobileEngine::linkWaitingText() const
{
    return linkWaiting() && !m_connected ? linkText(m_link) : QString();
}

void MobileEngine::openLink(const QUrl& url)
{
    LinkTune link;
    QString why;
    if (!readLink(url, &link, &why)) {
        // Its own text stays out: any page can write it.
        qCInfo(lcMobile).noquote() << "link: not used," << why;
        // On the start page a notice stands for a connection that failed.
        if (m_connected && why.startsWith(QLatin1String("no frequency"))) {
            setLastError(tr("The link has no frequency to tune to."));
        }
        return;
    }
    m_link = link;
    qCInfo(lcMobile).noquote() << "link:" << linkText(link) << (link.ref.isEmpty() ? QString() : link.ref)
                               << (m_connected ? "(connected)" : "(waits for a connection)");
    emit linkWaitingChanged();
    applyLinkSoon(m_connected && m_slice ? 0 : 1000);
    if (!m_connected) {
        // Later: a tap that started the app comes while the app is made ready.
        QTimer::singleShot(0, this, [this] {
            if (linkWaiting() && !m_connected && !linkAsksRadio()) {
                connectToLastRadio(QStringLiteral("link"));
            }
        });
    }
}

// Setup › Alert: which radio a link or an alert's Tune goes to when none is
// connected, the one used last (the default) or the one chosen from the list
// (the user, 2026-12-28).
bool MobileEngine::linkAsksRadio() const
{
    return AppSettings::instance().value(kLinkAsksRadioKey).toString() == QLatin1String("True");
}

void MobileEngine::setLinkAsksRadio(bool on)
{
    AppSettings::instance().setValue(kLinkAsksRadioKey, on ? QStringLiteral("True") : QStringLiteral("False"));
}

// The button beside what a link waits for.
void MobileEngine::connectLinkToLastRadio()
{
    connectToLastRadio(QStringLiteral("link, by the button"));
}

void MobileEngine::cancelLink()
{
    if (m_link.mhz > 0.0) {
        m_link = {};
        m_linkTimer.stop();
        emit linkWaitingChanged();
    }
}

// The ✕ beside what the link waits for: the radio it waits for goes too.
void MobileEngine::forgetLink()
{
    cancelLink();
    cancelStartConnect();
}

// Called at a link and at each connection made; nothing to do without a link.
void MobileEngine::applyLinkSoon(int ms)
{
    if (m_link.mhz <= 0.0) {
        return;
    }
    if (!m_linkTimer.isSingleShot()) {
        m_linkTimer.setSingleShot(true);
        connect(&m_linkTimer, &QTimer::timeout, this, &MobileEngine::applyLink);
    }
    // A connect sets it later than a link opened just before it.
    m_linkTimer.start(ms);
}

void MobileEngine::applyLink()
{
    if (m_link.mhz <= 0.0) {
        return;
    }
    if (!linkWaiting()) {
        qCInfo(lcMobile) << "link: no radio in 15 minutes, forgotten";
        cancelLink();
        return;
    }
    // Not connected: looked at again for its end; the connect applies it.
    // Never under a transmission (an SWR sweep's too): after it.
    if (!m_connected || !m_slice || radioTransmitting() || transmitting()) {
        m_linkTimer.start(m_connected ? 300 : 30000);
        return;
    }
    const LinkTune link = m_link;
    cancelLink();
    SliceModel* slice = m_slice;
    if (!link.slice.isEmpty() && slice->letter() != link.slice) {
        slice = nullptr;
        for (SliceModel* s : m_session.radioModel().slices()) {
            if (s->letter() == link.slice) {
                slice = s;
                break;
            }
        }
        if (!slice) {
            // Never another slice in its place.
            qCInfo(lcMobile).noquote() << "link: slice" << link.slice << "is not open, not tuned";
            LinkTune rest = link;
            rest.slice.clear();
            setLastError(tr("Slice %1 is not open: not tuned to the link's %2.").arg(link.slice, linkText(rest)));
            return;
        }
    }
    if (slice->isLocked()) {
        qCInfo(lcMobile) << "link: the slice is locked, not tuned";
        setLastError(tr("The slice is locked: not tuned to the link's %1.").arg(linkText(link)));
        return;
    }
    wakeAwayRates();
    if (slice != m_slice) {
        chooseSlice(slice->sliceId());
    }
    tuneLink(link, false);
    setLastError(tr("From a link: %1").arg(linkText(link)));
}

void MobileEngine::tuneLink(const LinkTune& link, bool again)
{
    if (m_peer) {
        showRadio();   // a link tunes the first of two radios (413 a)
    }
    const double was = m_slice->frequency();
    {
        // As a tapped spot that only tunes: nothing is answered or called.
        const QScopedValueRollback<bool> guard(m_linkTuning, true);
        if (link.mode.isEmpty() || isRadioMode(link.mode)) {
            if (!link.mode.isEmpty() && m_slice->mode() != link.mode && m_slice->modeList().contains(link.mode)) {
                setMode(link.mode);
            }
            if (spotIsOwnCall(link.call)) {
                cancelSpotAnswer();   // issue 56: as a tap on a spot of it
            } else if (!link.call.isEmpty()) {
                setWorkedCall(link.call);
            }
            tuneTo(link.mhz);
            centreWhenSettled();
        } else {
            SpotData spot;
            spot.callsign = link.call;
            spot.rxFreqMhz = link.mhz;
            spot.mode = link.mode;
            if (!link.ref.isEmpty()) {
                spot.comment = link.ref;
                spot.source = link.ref.section(QLatin1Char('-'), 0, 0).endsWith(QLatin1String("FF")) ? QStringLiteral("WWFF")
                                                                                                   : QStringLiteral("POTA");
            }
            tuneToSpotData(spot);
        }
    }
    // The radio's own status right after a connect can write over a tune
    // (roadmap 235), and a radio without the band refuses it: looked at
    // once, tuned once more, then said. A digital spot's dial lies up to
    // 3 kHz below its signal.
    const QString had = m_slice->mode();
    const int id = m_slice->sliceId();
    // Where the tune found the slice, if it moved at all: back there, however
    // near (14.071 for 14.074), is that status and not the tune.
    const double from = std::abs(m_slice->frequency() - was) > 0.00001 ? was : 0.0;
    QTimer::singleShot(2500, this, [this, link, again, had, id, from] {
        // Another slice chosen since then is not the link's.
        if (!m_connected || !m_slice || m_slice->sliceId() != id || m_link.mhz > 0.0) {
            return;
        }
        const double now = m_slice->frequency();
        const bool there = std::abs(now - link.mhz) < 0.0035 && std::abs(now - from) > 0.00001 && m_slice->mode() == had;
        qCInfo(lcMobile).noquote() << "link: the slice is on" << QString::number(m_slice->frequency(), 'f', 6) << m_slice->mode()
                                   << (there ? "" : again ? "(not where the link asked)" : "(not there: once more)");
        if (there || radioTransmitting() || m_slice->isLocked()) {
            return;
        }
        if (!again) {
            tuneLink(link, true);
        } else {
            setLastError(tr("The radio did not tune to %1.").arg(linkText(link)));
        }
    });
}

} // namespace AetherSDR::mobile
