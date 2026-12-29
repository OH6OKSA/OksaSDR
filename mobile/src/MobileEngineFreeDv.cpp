// FreeDV Reporter (qso.freedv.org) for the app's RADE, on the FreeDV tab:
// the stations the server lists (fetched while the tab shows), and, while
// RADE runs and the user turned it on, this station reporting itself as the
// desktop does (MainWindow::startFreeDvReporting): callsign, grid,
// frequency, transmit, and the callsign and SNR RADE hears.

#include "MobileEngine.h"

#include "core/AppSettings.h"
#include "core/MaidenheadLocator.h"
#include "models/BandSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#ifdef HAVE_WEBSOCKETS
#include "core/FreeDvClient.h"
#endif

#include <QLoggingCategory>

#include <algorithm>
#include <cmath>
#include <vector>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr qint64 kFreedvHearsMs = 20000;
constexpr qint64 kFreedvActiveS = 300;
constexpr qint64 kFreedvSignalMs = 5000;
// "7.179", and "7.1795" when it is not a whole kilohertz (as Theme.shortMhz).
QString shortMhz(double mhz)
{
    QString t = QString::number(mhz, 'f', 4);
    if (t.endsWith(QLatin1Char('0'))) {
        t.chop(1);
    }
    return t;
}
} // namespace

// At start, and again when an app setup is applied (roadmap 17).
void MobileEngine::loadFreeDvSettings()
{
    const AppSettings& settings = AppSettings::instance();
    m_freedvReporterOn = settings.value(QStringLiteral("MobileFreeDvReporter"), QStringLiteral("False")).toString()
                         == QLatin1String("True");
    const bool all = settings.value(QStringLiteral("MobileFreeDvAllBands"), QStringLiteral("False")).toString()
                     == QLatin1String("True");  // as kept before roadmap 543
    m_freedvShow = settings.value(QStringLiteral("MobileFreeDvShow"), all ? QStringLiteral("all") : QStringLiteral("band")).toString();
    const bool byCall = settings.value(QStringLiteral("MobileFreeDvByCall"), QStringLiteral("False")).toString()
                        == QLatin1String("True");  // as kept before roadmap 545
    m_freedvOrder = settings.value(QStringLiteral("MobileFreeDvOrder"), byCall ? QStringLiteral("call") : QStringLiteral("air")).toString();
    m_freedvNow = settings.value(QStringLiteral("MobileFreeDvNow"), QStringLiteral("False")).toString() == QLatin1String("True");
    m_freedvMessage = settings.value(QStringLiteral("MobileFreeDvMessage")).toString();
}

// The operator's own colours by key (MobileUiColours, a JSON object).
void MobileEngine::loadUiColours()
{
    m_uiColours = QJsonDocument::fromJson(AppSettings::instance().value(QStringLiteral("MobileUiColours")).toString().toUtf8())
                      .object()
                      .toVariantMap();
    emit uiColoursChanged();
}

void MobileEngine::setUiColour(const QString& key, const QString& colour)
{
    if (key.isEmpty() || m_uiColours.value(key).toString() == colour) {
        return;
    }
    if (colour.isEmpty()) {
        m_uiColours.remove(key);
    } else {
        m_uiColours.insert(key, colour);
    }
    AppSettings::instance().setValue(QStringLiteral("MobileUiColours"),
                                     QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(m_uiColours)).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    emit uiColoursChanged();
}

void MobileEngine::setupFreeDv()
{
    loadFreeDvSettings();
    loadUiColours();
    applyRadeVoice();
    m_freedvRebuildTimer.setSingleShot(true);
    m_freedvRebuildTimer.setInterval(500);
    connect(&m_freedvRebuildTimer, &QTimer::timeout, this, &MobileEngine::rebuildFreedvStations);
    // "TX 3 min ago" moves on while the list is shown.
    m_freedvAgeTimer.setInterval(30000);
    connect(&m_freedvAgeTimer, &QTimer::timeout, this, [this] {
        if (m_freedvViewers > 0) {
            rebuildFreedvStations();
            rebuildFreedvHeardBy();
        }
    });
    m_freedvAgeTimer.start();
    m_freedvFreqTimer.setSingleShot(true);
    m_freedvFreqTimer.setInterval(1000);
#ifdef HAVE_WEBSOCKETS
    m_freedv = new FreeDvClient(this);
    m_freedv->initialize();
    // Coalesced: a busy server sends many updates a second.
    const auto scheduleRebuild = [this] {
        if (!m_freedvRebuildTimer.isActive()) {
            m_freedvRebuildTimer.start();
        }
    };
    connect(m_freedv, &FreeDvClient::stationUpdated, this, scheduleRebuild);
    // The green of a station that hears someone goes when its report is old
    // (roadmap 570), also when nothing else changes in the list.
    m_freedvHearsTimer.setSingleShot(true);
    connect(&m_freedvHearsTimer, &QTimer::timeout, this, scheduleRebuild);
    // Roadmap 547: who hears this station. A report names it at the end of
    // an over; during the over it has the SNR alone, and then a station in
    // sync on this frequency hears this one (2 s for the last over's report).
    connect(m_freedv, &FreeDvClient::stationUpdated, this, [this](const QString&, const FreeDvClient::StationInfo& st) {
        const QString me = digiMyCall();
        const SliceModel* mySlice = freedvSlice();
        if (!radeActive() || !mySlice || me.isEmpty() || !st.rxReportTime.isValid() || st.snr <= -99.0f
            || st.callsign.isEmpty() || st.callsign.compare(me, Qt::CaseInsensitive) == 0
            || std::abs(st.freqMhz - mySlice->frequency()) >= 0.0005) {
            return;
        }
        const bool named = st.rxCallsign.compare(me, Qt::CaseInsensitive) == 0;
        const bool during = st.rxCallsign.isEmpty() && m_freedvTxFrom.isValid() && m_freedvTxFrom.msecsTo(st.rxReportTime) > 2000
                            && (!m_freedvTxTo.isValid() || m_freedvTxTo.msecsTo(st.rxReportTime) < 1000);
        if (named || during) {
            freedvHeard(st.callsign, int(std::lround(st.snr)), st.rxReportTime);
        }
    });
    connect(this, &MobileEngine::transmittingChanged, this, [this] {
        if (transmitting()) {
            m_freedvTxFrom = QDateTime::currentDateTimeUtc();
            m_freedvTxTo = {};
        } else {
            m_freedvTxTo = QDateTime::currentDateTimeUtc();
        }
    });
    connect(m_freedv, &FreeDvClient::stationRemoved, this, scheduleRebuild);
    connect(m_freedv, &FreeDvClient::stationsCleared, this, scheduleRebuild);
    connect(m_freedv, &FreeDvClient::qsyRequested, this, &MobileEngine::freedvQsyReceived);
    connect(m_freedv, &FreeDvClient::rawLineReceived, this, [this](const QString& line) {
        if (line.startsWith(QLatin1String("Connected to"))) {
            m_freedvError.clear();
            qCInfo(lcMobile).noquote() << "FreeDV Reporter:" << line << (m_freedvReporting ? "(reporting)" : "(viewing)");
            updateFreeDv();
        }
    });
    connect(m_freedv, &FreeDvClient::connectionError, this, [this](const QString& error) {
        m_freedvError = error;
        qCInfo(lcMobile) << "FreeDV Reporter:" << error;
        updateFreeDv();
    });
    connect(&m_freedvFreqTimer, &QTimer::timeout, this, [this] {
        if (SliceModel* s = m_session.radioModel().slice(m_radeSliceId); s && m_freedvReporting) {
            m_freedv->reportFreqChange(s->frequency());
        }
    });
#endif
    // This band's stations follow the slice; RADE's state drives reporting.
    connect(this, &MobileEngine::frequencyChanged, this, &MobileEngine::freedvMoved);
    connect(this, &MobileEngine::radeChanged, this, &MobileEngine::updateFreeDv);
    connect(this, &MobileEngine::radeChanged, this, &MobileEngine::freedvMoved);
#ifdef HAVE_WEBSOCKETS
    // The SNR between them, for the rx_report.
    connect(this, &MobileEngine::radeStatusChanged, this, [this] {
        if (m_freedv && m_freedvReporting) {
            m_freedv->updateRxSnr(m_radeSnr);
        }
    });
#endif
    connect(this, &MobileEngine::connectionStateChanged, this, &MobileEngine::updateFreeDv);
}

// Roadmap 543 (d), Stefan Netzer DF6VI: with two slices the request named the
// selected slice's frequency, while FreeDV Reporter shows, and RADE works on,
// RADE's own. The list, the request and Heard by all go by RADE's slice while
// RADE is on, otherwise by the selected one.
SliceModel* MobileEngine::freedvSlice() const
{
    if (radeActive()) {
        if (SliceModel* s = m_session.radioModel().slice(m_radeSliceId)) {
            return s;
        }
    }
    return m_slice;
}

double MobileEngine::freedvMhz() const
{
    const SliceModel* s = freedvSlice();
    return s ? s->frequency() : 0.0;
}

// A tap on a station and a request accepted move RADE's slice, not another
// one that happens to be selected.
void MobileEngine::selectFreedvSlice()
{
    if (SliceModel* s = freedvSlice(); s && s != m_slice) {
        selectSlice(s->sliceId());
    }
}

void MobileEngine::freedvMoved()
{
    rebuildFreedvHeardBy();
    if (m_freedvStarted && !m_freedvRebuildTimer.isActive()) {
        m_freedvRebuildTimer.start();
    }
    emit freedvMhzChanged();
}

void MobileEngine::setFreedvReporter(bool on)
{
    if (on == m_freedvReporterOn) {
        return;
    }
    m_freedvReporterOn = on;
    AppSettings::instance().setValue(QStringLiteral("MobileFreeDvReporter"), on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    updateFreeDv();
    emit freedvChanged();
}

void MobileEngine::setFreedvMessage(const QString& message)
{
    const QString text = message.trimmed().left(80);
    if (text == m_freedvMessage) {
        return;
    }
    m_freedvMessage = text;
    AppSettings::instance().setValue(QStringLiteral("MobileFreeDvMessage"), text);
    AppSettings::instance().save();
#ifdef HAVE_WEBSOCKETS
    if (m_freedv) {
        m_freedv->updateMessage(text);
    }
#endif
    emit freedvChanged();
}

void MobileEngine::setFreedvShow(const QString& show)
{
    if (show == m_freedvShow) {
        return;
    }
    m_freedvShow = show;
    AppSettings::instance().setValue(QStringLiteral("MobileFreeDvShow"), show);
    AppSettings::instance().save();
    rebuildFreedvStations();
    emit freedvStationsChanged();
}

void MobileEngine::setFreedvNow(bool now)
{
    if (now == m_freedvNow) {
        return;
    }
    m_freedvNow = now;
    AppSettings::instance().setValue(QStringLiteral("MobileFreeDvNow"), now ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    rebuildFreedvStations();
    emit freedvStationsChanged();
}

// state: "tx", "hears", "idle" or the minutes since its last transmission.
void MobileEngine::freedvTestStation(const QString& call, double mhz, const QString& state, const QString& mode)
{
    if (call.isEmpty()) {
        m_freedvTest.clear();
    } else {
        m_freedvTest.append({{QStringLiteral("call"), call}, {QStringLiteral("mhz"), mhz},
                             {QStringLiteral("state"), state}, {QStringLiteral("mode"), mode}});
    }
    rebuildFreedvStations();
}

void MobileEngine::freedvHeard(const QString& call, int snr, const QDateTime& at)
{
    m_freedvHeardMhz = freedvMhz();
    m_freedvHeard.insert(call, {snr, at});
    rebuildFreedvHeardBy();
}

void MobileEngine::rebuildFreedvHeardBy()
{
    // Another frequency or RADE off: those reports are no longer of use.
    if (!m_freedvHeard.isEmpty() && (!radeActive() || std::abs(freedvMhz() - m_freedvHeardMhz) >= 0.0005)) {
        m_freedvHeard.clear();
    }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    std::vector<std::pair<qint64, QVariantMap>> rows;
    for (auto it = m_freedvHeard.cbegin(); it != m_freedvHeard.cend(); ++it) {
        const qint64 ago = std::max<qint64>(0, it->second.secsTo(now));
        if (ago < 600) {
            rows.push_back({ago, {{QStringLiteral("call"), it.key()}, {QStringLiteral("snr"), it->first},
                                  {QStringLiteral("agoMin"), int(ago / 60)}}});
        }
    }
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) {
        return a.first != b.first ? a.first < b.first
                                  : a.second.value(QStringLiteral("call")).toString() < b.second.value(QStringLiteral("call")).toString();
    });
    // One line on a phone: the newest, and beside it one more of the last
    // minute; an older report stands alone with its age.
    QVariantList list;
    for (const auto& row : rows) {
        if (list.isEmpty() || (list.size() < 2 && row.first < 60)) {
            list.append(row.second);
        }
    }
    if (list != m_freedvHeardBy) {
        m_freedvHeardBy = list;
        emit freedvHeardByChanged();
    }
}

void MobileEngine::setFreedvOrder(const QString& order)
{
    if (order == m_freedvOrder) {
        return;
    }
    m_freedvOrder = order;
    AppSettings::instance().setValue(QStringLiteral("MobileFreeDvOrder"), order);
    AppSettings::instance().save();
    rebuildFreedvStations();
    emit freedvStationsChanged();
}

QString MobileEngine::freedvAskBlocked(const QString& sid) const
{
#ifdef HAVE_WEBSOCKETS
    if (!m_freedv || !freedvSlice()) {
        return tr("Not connected.");
    }
    if (!freedvLive()) {
        return tr("To ask, turn on RADE and Report to FreeDV Reporter.");
    }
    const QHash<QString, FreeDvClient::StationInfo> stations = m_freedv->stations();
    const auto it = stations.constFind(sid);
    if (it == stations.cend()) {
        return tr("Left FreeDV Reporter.");
    }
    if (std::abs(it->freqMhz - freedvMhz()) < 0.0005) {
        return tr("Already on your frequency.");
    }
    return {};
#else
    Q_UNUSED(sid)
    return tr("Not in this build.");
#endif
}

void MobileEngine::freedvAsk(const QString& sid)
{
#ifdef HAVE_WEBSOCKETS
    if (!freedvAskBlocked(sid).isEmpty()) {
        return;
    }
    const SliceModel* s = freedvSlice();
    const double mhz = s->frequency();
    m_freedv->requestQsy(sid, mhz, s->mode() == QLatin1String("DIGL") ? QStringLiteral("LSB") : QStringLiteral("USB"), QString());
    m_freedvAsked.insert(sid, tr("asked to %1 at %2").arg(shortMhz(mhz),
                                                          QDateTime::currentDateTime().toString(QStringLiteral("HH:mm"))));
    qCInfo(lcMobile) << "FreeDV Reporter: asked a station to" << mhz;
    rebuildFreedvStations();
#else
    Q_UNUSED(sid)
#endif
}

void MobileEngine::freedvQsyReceived(const QString& call, double mhz, const QString& sideband, const QString& message)
{
    qCInfo(lcMobile).noquote() << "FreeDV Reporter:" << call << "asks to" << mhz << sideband;
    m_freedvQsy = {{QStringLiteral("call"), call}, {QStringLiteral("mhz"), mhz},
                   {QStringLiteral("sideband"), sideband}, {QStringLiteral("message"), message}};
    emit freedvQsyChanged();
}

void MobileEngine::freedvQsyDone(bool tune)
{
    if (m_freedvQsy.isEmpty()) {
        return;
    }
    const double mhz = m_freedvQsy.value(QStringLiteral("mhz")).toDouble();
    m_freedvQsy.clear();
    emit freedvQsyChanged();
    if (tune && m_slice && m_connected) {
        selectFreedvSlice();
        tuneTo(mhz);  // RADE stays on as it is
        centreWhenSettled();
    }
}

void MobileEngine::freedvViewer(bool shown)
{
    m_freedvViewers = std::max(0, m_freedvViewers + (shown ? 1 : -1));
    updateFreeDv();
}

bool MobileEngine::freedvLive() const
{
#ifdef HAVE_WEBSOCKETS
    return m_freedvReporting && m_freedv && m_freedv->isConnected();
#else
    return false;
#endif
}

QString MobileEngine::freedvStatus() const
{
#ifndef HAVE_WEBSOCKETS
    return tr("Not in this build.");
#else
    if (!m_freedvReporterOn) {
        return m_freedvStarted && !m_freedvError.isEmpty() ? tr("Station list: %1").arg(m_freedvError) : QString();
    }
    if (digiMyCall().isEmpty()) {
        return tr("Needs the radio's callsign (Radio Setup).");
    }
    if (myGrid().size() < 4) {
        return tr("Needs your grid (Radio Setup › Logging › My grid, or the radio's GPS).");
    }
    if (!radeActive()) {
        return tr("Reports while RADE is on.");
    }
    if (!m_freedvError.isEmpty() && !m_freedv->isConnected()) {
        return tr("Not connected: %1").arg(m_freedvError);
    }
    if (!m_freedv->isConnected()) {
        return tr("Connecting to qso.freedv.org…");
    }
    const SliceModel* s = m_session.radioModel().slice(m_radeSliceId);
    return tr("Reporting as %1 (%2) on %3 MHz.")
        .arg(digiMyCall(), myGrid(), s ? shortMhz(s->frequency()) : QStringLiteral("?"));
#endif
}

void MobileEngine::updateFreeDv()
{
#ifdef HAVE_WEBSOCKETS
    if (!m_freedv) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    SliceModel* radeSlice = rm.slice(m_radeSliceId);
    const QString call = digiMyCall();
    const QString grid = myGrid();
    const bool report = m_freedvReporterOn && radeActive() && m_connected && radeSlice && !call.isEmpty()
                        && grid.size() >= 4;
    const bool wanted = m_freedvViewers > 0 || report;

    if (report != m_freedvReporting) {
        m_freedvReporting = report;
        disconnect(m_freedvMoxConnection);
        disconnect(m_freedvFreqConnection);
        m_freedvLastRxCall.clear();
        if (report) {
            // FreeDV 3.0's fields: the mode (RADEV1 / RADEV2) and sideband.
            m_freedv->setReportMode(radeVersion() == QLatin1String("V2") ? QStringLiteral("RADEV2") : QStringLiteral("RADEV1"));
            m_freedv->setReportSideband(radeSlice->mode() == QLatin1String("DIGL") ? QStringLiteral("LSB") : QStringLiteral("USB"));
            m_freedv->enableReporting(call, grid, m_freedvMessage, QStringLiteral("OksaSDR %1").arg(appVersion()),
                                      radeSlice->frequency());
            // Voice transmit only: not a tune or an ATU cycle (as the desktop).
            m_freedvMoxConnection = connect(&rm.transmitModel(), &TransmitModel::moxChanged, this, [this](bool tx) {
                const TransmitModel& t = m_session.radioModel().transmitModel();
                if (t.isTuning() || t.atuStatus() == ATUStatus::InProgress) {
                    return;
                }
                m_freedv->reportTxState(tx);
            });
            m_freedvFreqConnection = connect(radeSlice, &SliceModel::frequencyChanged, this, [this] {
                m_freedvFreqTimer.start();
                freedvMoved();  // it need not be the selected slice (543 d)
            });
            qCInfo(lcMobile).noquote() << "FreeDV Reporter: reporting as" << call << grid;
        } else {
            m_freedvFreqTimer.stop();
            m_freedv->disableReporting();
            // The server names the stations anew at the next sign-in.
            m_freedvAsked.clear();
            freedvQsyDone(false);
            qCInfo(lcMobile) << "FreeDV Reporter: not reporting";
        }
    }
    if (wanted && !m_freedvStarted) {
        m_freedvStarted = true;
        m_freedvError.clear();
        m_freedv->startConnection();
    } else if (!wanted && m_freedvStarted) {
        m_freedvStarted = false;
        m_freedv->stopConnection();
        m_freedvRebuildTimer.stop();
        rebuildFreedvStations();
    }
    // What RADE hears, for the rx_report (SNR each second while synced, the
    // call at once at its end of over).
    if (m_freedvReporting) {
        m_freedv->updateRxSnr(m_radeSnr);
        m_freedv->updateRxSynced(m_radeSynced);
        if (!m_radeSynced) {
            m_freedvLastRxCall.clear();
        } else if (!m_radeRxCallsign.isEmpty() && m_radeRxCallsign != m_freedvLastRxCall) {
            m_freedvLastRxCall = m_radeRxCallsign;
            m_freedv->updateRxCallsign(m_radeRxCallsign);
        }
    }
#endif
    const QString status = freedvStatus() + (freedvLive() ? QStringLiteral("\x01") : QString());
    if (status != m_freedvLastStatus) {
        m_freedvLastStatus = status;
        emit freedvChanged();
    }
}

void MobileEngine::rebuildFreedvStations()
{
    QVariantList list;
    QVariantMap activity;
#ifdef HAVE_WEBSOCKETS
    if (m_freedv && m_freedvStarted) {
        const SliceModel* mySlice = freedvSlice();
        const QString band = mySlice ? BandSettings::bandForFrequency(mySlice->frequency()) : QString();
        double myLat = 0.0;
        double myLon = 0.0;
        const bool located = MaidenheadLocator::toLatLon(myGrid(), myLat, myLon);
        const QString me = digiMyCall();
        // Sorted for listening: transmitting now first, then the most
        // recently on the air, then the others by frequency (a tester
        // wanted to go and listen while a station is active).
        struct Row {
            bool tx;
            qint64 ago;  // seconds since the last transmission, -1 none
            double mhz;
            QVariantMap map;
        };
        std::vector<Row> rows;
        const QDateTime now = QDateTime::currentDateTimeUtc();
        QHash<QString, FreeDvClient::StationInfo> stations = m_freedv->stations();
        if (!m_freedvTest.isEmpty()) {
            stations.clear();
            for (const QVariantMap& t : m_freedvTest) {
                const QString state = t.value(QStringLiteral("state")).toString();
                FreeDvClient::StationInfo st;
                st.callsign = t.value(QStringLiteral("call")).toString();
                st.freqMhz = t.value(QStringLiteral("mhz")).toDouble();
                st.mode = t.value(QStringLiteral("mode")).toString();
                st.status = state == QLatin1String("tx") ? QStringLiteral("TX") : QStringLiteral("RX");
                if (state == QLatin1String("hears")) {
                    st.rxCallsign = QStringLiteral("DL0ABC");
                    st.snr = 7.0f;
                    st.rxReportTime = now;
                } else if (state != QLatin1String("tx") && state != QLatin1String("idle")) {
                    st.lastTxTime = now.addSecs(-60 * state.toInt());
                }
                stations.insert(st.callsign, st);
            }
        }
        const double mine = freedvMhz();
        // Where the active ones are, and the nearest each way (589).
        struct Way {
            int count{0};
            double off{0.0};  // MHz from the slice
            qint64 ago{0};
            FreeDvClient::StationInfo st;
        };
        QHash<QString, Way> ways;
        int here = 0;
        const auto active = [&](const QString& way, const FreeDvClient::StationInfo& st, qint64 ago) {
            Way& w = ways[way];
            const double off = std::abs(st.freqMhz - mine);
            const bool sameBand = w.count > 0 && BandSettings::bandForFrequency(st.freqMhz) == BandSettings::bandForFrequency(w.st.freqMhz);
            // The nearest; on another band the most recent of the nearest band.
            const bool otherBand = way == QLatin1String("up") || way == QLatin1String("down");
            if (w.count++ == 0 || (otherBand && sameBand ? ago < w.ago : off < w.off)) {
                w.off = off;
                w.ago = ago;
                w.st = st;
            }
        };
        qint64 nextOld = -1;  // ms until the first report turns old
        for (auto it = stations.cbegin(); it != stations.cend(); ++it) {
            const FreeDvClient::StationInfo& st = it.value();
            // On the air: a callsign and a frequency (0 is leaving).
            if (st.callsign.isEmpty() || st.freqMhz <= 0.0) {
                continue;
            }
            const bool tx = st.status == QLatin1String("TX");
            // Hears someone now, as long as FreeDV's own program keeps its
            // colour: 20 s from a report with a decoded callsign, 5 s from
            // one without (a signal, its callsign not decoded yet).
            const qint64 left = st.rxReportTime.isValid()
                ? (st.rxCallsign.isEmpty() ? kFreedvSignalMs : kFreedvHearsMs) - st.rxReportTime.msecsTo(now) : 0;
            const qint64 ago = st.lastTxTime.isValid() ? std::max<qint64>(0, st.lastTxTime.secsTo(now)) : -1;
            const bool recent = !tx && ago >= 0 && ago < kFreedvActiveS;
            for (const qint64 ms : {left, recent ? (kFreedvActiveS - ago) * 1000 : 0}) {
                if (ms > 0) {
                    nextOld = nextOld < 0 ? ms : std::min(nextOld, ms);
                }
            }
            const bool you = !me.isEmpty() && st.callsign.compare(me, Qt::CaseInsensitive) == 0;
            const bool activeNow = tx || left > 0 || recent;
            if (activeNow && !you && mine > 0.0) {
                if (std::abs(st.freqMhz - mine) < 0.0005) {
                    ++here;
                } else {
                    const bool above = st.freqMhz > mine;
                    active(BandSettings::bandForFrequency(st.freqMhz) == band ? (above ? QStringLiteral("higher") : QStringLiteral("lower"))
                                                                              : (above ? QStringLiteral("up") : QStringLiteral("down")),
                           st, tx || left > 0 ? 0 : ago);
                }
            }
            if (m_freedvNow && !activeNow) {
                continue;
            }
            if (m_freedvShow == QLatin1String("freq")
                    ? mySlice && std::abs(st.freqMhz - mine) >= 0.0005
                    : m_freedvShow != QLatin1String("all") && !band.isEmpty() && BandSettings::bandForFrequency(st.freqMhz) != band) {
                continue;
            }
            double km = -1.0;
            double lat = 0.0;
            double lon = 0.0;
            if (located && MaidenheadLocator::toLatLon(st.gridSquare, lat, lon)) {
                km = MaidenheadLocator::distanceKm(myLat, myLon, lat, lon);
            }
            const bool heard = !st.rxCallsign.isEmpty() && st.snr > -99.0f;
            rows.push_back({tx, ago, st.freqMhz,
                            {
                                {QStringLiteral("txAgoMin"), !tx && ago >= 0 ? QVariant(int(ago / 60)) : QVariant()},
                                {QStringLiteral("sid"), it.key()},
                                {QStringLiteral("asked"), m_freedvAsked.value(it.key())},
                                {QStringLiteral("callsign"), st.callsign},
                                {QStringLiteral("grid"), st.gridSquare},
                                {QStringLiteral("km"), km >= 0.0 ? QVariant(int(std::lround(km))) : QVariant()},
                                {QStringLiteral("mhz"), st.freqMhz},
                                {QStringLiteral("mode"), st.mode},
                                {QStringLiteral("tx"), tx},
                                {QStringLiteral("rxOnly"), st.rxOnly},
                                {QStringLiteral("heard"), heard ? st.rxCallsign : QString()},
                                {QStringLiteral("hears"), left > 0},
                                {QStringLiteral("snr"), heard ? QVariant(int(std::lround(st.snr))) : QVariant()},
                                {QStringLiteral("message"), st.message},
                                {QStringLiteral("you"), you},
                            }});
        }
        if (nextOld > 0) {
            m_freedvHearsTimer.start(int(nextOld) + 100);
        } else {
            m_freedvHearsTimer.stop();
        }
        std::sort(rows.begin(), rows.end(), [byCall = m_freedvOrder == QLatin1String("call"), near = m_freedvOrder == QLatin1String("near")](const Row& a, const Row& b) {
            if (byCall) {
                const int c = a.map.value(QStringLiteral("callsign")).toString().compare(b.map.value(QStringLiteral("callsign")).toString(),
                                                                                          Qt::CaseInsensitive);
                if (c != 0) {
                    return c < 0;
                }
            }
            if (near) {  // a station without a grid goes last, and this one
                const auto km = [](const Row& r) { return r.map.value(QStringLiteral("you")).toBool() ? QVariant() : r.map.value(QStringLiteral("km")); };
                const QVariant ka = km(a);
                const QVariant kb = km(b);
                if (ka.isValid() != kb.isValid()) {
                    return ka.isValid();
                }
                if (ka.toInt() != kb.toInt()) {
                    return ka.toInt() < kb.toInt();
                }
            }
            if (a.tx != b.tx) {
                return a.tx;
            }
            if ((a.ago >= 0) != (b.ago >= 0)) {
                return a.ago >= 0;
            }
            if (a.ago >= 0 && a.ago != b.ago) {
                return a.ago < b.ago;
            }
            if (a.mhz != b.mhz) {
                return a.mhz < b.mhz;
            }
            return a.map.value(QStringLiteral("callsign")).toString() < b.map.value(QStringLiteral("callsign")).toString();
        });
        for (const Row& row : rows) {
            list.append(row.map);
        }
        if (!stations.isEmpty() && mine > 0.0) {
            activity.insert(QStringLiteral("here"), here);
            for (const QString& way : {QStringLiteral("lower"), QStringLiteral("higher"), QStringLiteral("up"), QStringLiteral("down")}) {
                const Way w = ways.value(way);
                activity.insert(way, QVariantMap{{QStringLiteral("count"), w.count}, {QStringLiteral("mhz"), w.st.freqMhz},
                                                 {QStringLiteral("mode"), w.st.mode}, {QStringLiteral("call"), w.st.callsign}});
            }
        }
    }
#endif
    if (list != m_freedvStations || activity != m_freedvActivity) {
        m_freedvStations = list;
        m_freedvActivity = activity;
        emit freedvStationsChanged();
    }
}

void MobileEngine::freedvTune(double mhz, const QString& mode)
{
    if (!m_slice || !m_connected || mhz <= 0.0) {
        return;
    }
    qCInfo(lcMobile) << "FreeDV Reporter: tune to" << mhz << mode;
    selectFreedvSlice();
    tuneTo(mhz);
    // Centred once RADE or the station's sideband has set mode and filter.
    centreWhenSettled();
    // RADE stations (mode RADEV1 / RADEV2): RADE on in the station's
    // version, once the slice is there (V2 DIGU; V1 by the band).
    if (mode.startsWith(QLatin1String("RADE"), Qt::CaseInsensitive)) {
        const QString m = mode.trimmed().toUpper();
        if (m == QLatin1String("RADEV1") || m == QLatin1String("RADEV2")) {
            setRadeVersion(m.right(2));
        }
        if (radeAvailable() && !radeActive()) {
            QTimer::singleShot(400, this, [this] { setRadeActive(true); });
        }
        return;
    }
    // Any other station (an SSB one, LSB / USB in the list): RADE off, or
    // its mute kept the station unheard (a tester tapped an LSB station on
    // 80 m and heard nothing); SSB in the station's sideband.
    if (radeActive()) {
        setRadeActive(false);
    }
    const QString m = mode.trimmed().toUpper();
    if (m == QLatin1String("LSB") || m == QLatin1String("USB")) {
        QTimer::singleShot(400, this, [this, m] {
            if (m_slice && !radeActive() && m_slice->mode() != m) {
                setMode(m);
            }
        });
    }
}

} // namespace AetherSDR::mobile
