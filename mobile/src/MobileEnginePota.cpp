// A POTA self-spot from the Log tab's My park (roadmap 67 (b), Christoph
// Steinert DM5HF): the activator's own call at the park, on the TX slice's
// frequency and mode, posted to pota.app's spot endpoint. The API is
// unofficial and wants no key; other programs post the same JSON
// (OpenHamClock, hunterlog). The app names itself in the User-Agent and the
// source field, posts only on the operator's tap after showing what goes out,
// and at most once in 30 s. POTA's answer is shown as it came.

#include "MobileEngine.h"

#include "QsoLog.h"
#include "ShareText.h"

#include "core/AppSettings.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
constexpr qint64 kPotaSpotIntervalMs = 30000;
// The park programs' spot lists (roadmap 109) are read once a minute, as the
// desktop's PotaClient reads POTA's: the lists are public and want no key,
// and their volunteers ask for light use.
constexpr int kParkSpotPollMs = 60000;
// A WWFF spot carries its time, not a lifetime: shown for 30 minutes from it.
constexpr qint64 kWwffSpotLifeSec = 1800;

QUrl parkSpotsUrl(const QString& program)
{
    // Development: stand-in lists for tests.
    const bool pota = program == QLatin1String("POTA");
    const QString dev = qEnvironmentVariable(pota ? "OKSASDR_POTA_SPOTS_URL" : "OKSASDR_WWFF_SPOTS_URL");
    if (!dev.isEmpty()) {
        return QUrl(dev);
    }
    return QUrl(pota ? QStringLiteral("https://api.pota.app/spot/activator")
                     : QStringLiteral("https://spots.wwff.co/static/spots.json"));
}

QString parkSpotsKey(const QString& program)
{
    return program == QLatin1String("POTA") ? QStringLiteral("MobilePotaSpots") : QStringLiteral("MobileWwffSpots");
}

bool parkSpotsOn(const QString& program)
{
    return AppSettings::instance().value(parkSpotsKey(program), QStringLiteral("False")).toString() == QLatin1String("True");
}

QUrl potaSpotUrl()
{
    // Development: a stand-in server for tests.
    const QString dev = qEnvironmentVariable("OKSASDR_POTA_SPOT_URL");
    return QUrl(dev.isEmpty() ? QStringLiteral("https://api.pota.app/spot/") : dev);
}

// POTA references: two to four letters or digits, a dash, four or five digits.
QStringList potaParks(const QString& refs)
{
    static const QRegularExpression parkRe(QStringLiteral("^[A-Z0-9]{1,4}-[0-9]{4,5}$"));
    QStringList parks;
    for (const QString& part : refs.toUpper().split(QRegularExpression(QStringLiteral("[,\\s]+")), Qt::SkipEmptyParts)) {
        if (parkRe.match(part).hasMatch() && !parks.contains(part)) {
            parks << part;
        }
    }
    return parks;
}
}  // namespace

QString MobileEngine::mySig() const { return m_mySig; }
QString MobileEngine::myRef() const { return m_myRef; }

void MobileEngine::setMySig(const QString& sig)
{
    if (sig != m_mySig) {
        m_mySig = sig;
        emit myParkChanged();
    }
}

void MobileEngine::setMyRef(const QString& ref)
{
    if (ref != m_myRef) {
        m_myRef = ref;
        emit myParkChanged();
    }
}

// What a self-spot would post now, or why there is none: {ok, why, call,
// parks, kHz, mode}.
QVariantMap MobileEngine::potaSpotInfo() const
{
    const QVariantMap d = qsoDefaults();
    const QString call = d.value(QStringLiteral("myCall")).toString().trimmed().toUpper();
    const double mhz = d.value(QStringLiteral("freq")).toDouble();
    // The mode as POTA lists it: FT8 / FT4 while FTx runs, a PSK submode,
    // else the ADIF mode (SSB, CW, AM, FM, RTTY, DATA).
    QString mode;
    if (digiRunning()) {
        mode = digiProtocol();
    } else {
        const auto adif = QsoLog::adifMode(d.value(QStringLiteral("mode")).toString());
        mode = adif.first == QLatin1String("PSK") ? adif.second : adif.first;
    }
    const QStringList parks = potaParks(m_myRef);
    QString why;
    if (m_mySig != QLatin1String("POTA")) {
        why = tr("My park is not POTA.");
    } else if (parks.isEmpty()) {
        why = tr("Type your park's reference (e.g. US-1234) under My park.");
    } else if (call.isEmpty()) {
        why = tr("The radio's callsign is not set (Radio Setup › Radio).");
    } else if (mhz <= 0.0 || mode.isEmpty()) {
        why = tr("No slice to spot from.");
    }
    return {{QStringLiteral("ok"), why.isEmpty()}, {QStringLiteral("why"), why},
            {QStringLiteral("call"), call}, {QStringLiteral("parks"), parks},
            {QStringLiteral("kHz"), QString::number(mhz * 1000.0, 'f', 1)}, {QStringLiteral("mode"), mode}};
}

QString MobileEngine::potaSpotStatus() const { return m_potaSpotStatus; }
bool MobileEngine::potaSpotOk() const { return m_potaSpotOk; }

void MobileEngine::setPotaSpotStatus(const QString& text, bool ok)
{
    m_potaSpotStatus = text;
    m_potaSpotOk = ok;
    emit potaSpotChanged();
}

bool MobileEngine::sendPotaSpot(const QString& park, const QString& comment)
{
    const QVariantMap info = potaSpotInfo();
    if (!info.value(QStringLiteral("ok")).toBool()) {
        setPotaSpotStatus(info.value(QStringLiteral("why")).toString(), false);
        return false;
    }
    const QString ref = park.trimmed().toUpper();
    if (!info.value(QStringLiteral("parks")).toStringList().contains(ref)) {
        setPotaSpotStatus(tr("%1 is not under My park.").arg(ref), false);
        return false;
    }
    if (m_potaSpotBusy) {
        return false;
    }
    if (m_potaSpotClock.isValid() && m_potaSpotClock.elapsed() < kPotaSpotIntervalMs) {
        setPotaSpotStatus(tr("Wait %1 s between spots.").arg((kPotaSpotIntervalMs - m_potaSpotClock.elapsed() + 999) / 1000), false);
        return false;
    }
    if (!m_onlineLogNet) {
        return false;
    }
    const QString call = info.value(QStringLiteral("call")).toString();
    const QString kHz = info.value(QStringLiteral("kHz")).toString();
    const QString mode = info.value(QStringLiteral("mode")).toString();
    const QJsonObject spot{{QStringLiteral("activator"), call},
                           {QStringLiteral("spotter"), call},
                           {QStringLiteral("frequency"), kHz},
                           {QStringLiteral("reference"), ref},
                           {QStringLiteral("mode"), mode},
                           {QStringLiteral("source"), QStringLiteral("OksaSDR")},
                           {QStringLiteral("comments"), comment.simplified().left(120)}};
    QNetworkRequest req(potaSpotUrl());
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OksaSDR/%1").arg(appVersion()));
    req.setTransferTimeout(15000);
    const QString what = QStringLiteral("%1 at %2, %3 kHz %4").arg(call, ref, kHz, mode);
    qCInfo(lcMobile).noquote() << "POTA: self-spot" << what;
    m_potaSpotBusy = true;
    m_potaSpotClock.start();
    setPotaSpotStatus(tr("Spotting %1…").arg(what), true);
    QNetworkReply* reply = m_onlineLogNet->post(req, QJsonDocument(spot).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, what] {
        reply->deleteLater();
        m_potaSpotBusy = false;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QString body = QString::fromUtf8(reply->readAll()).simplified().left(200);
        if (reply->error() == QNetworkReply::NoError && status >= 200 && status < 300) {
            qCInfo(lcMobile).noquote() << "POTA: spotted" << what << "- HTTP" << status;
            setPotaSpotStatus(tr("Spotted on POTA: %1.").arg(what), true);
        } else if (status > 0) {
            qCInfo(lcMobile).noquote() << "POTA: spot refused - HTTP" << status << body;
            setPotaSpotStatus(tr("POTA did not take it (HTTP %1): %2").arg(status).arg(body.isEmpty() ? reply->errorString() : body), false);
        } else {
            qCInfo(lcMobile).noquote() << "POTA: spot not sent -" << reply->errorString();
            setPotaSpotStatus(tr("Not sent: %1").arg(reply->errorString()), false);
        }
    });
    return true;
}


// ---- POTA and WWFF spots on the display (roadmap 109, Robin Bishop G5OUT) --
// Each program's list of current activations, read every minute while it is
// switched on and a radio is connected; a spot not seen before goes to the
// radio's list like the cluster's (so every program on the radio shows it),
// as the desktop's PotaClient does for POTA: "<reference> <park> <mode>" as
// its comment, POTA's own expiry as its lifetime. A tap on it tunes as on any
// spot and gives the Log tab the call and Their park.

void MobileEngine::setupParkSpots()
{
    // Roadmap 274: the parks hunted (the pasted Hunter Log; the log's and
    // the logbooks' parks come with worked before).
    loadHunterLog();
    connect(this, &MobileEngine::qsoLogChanged, this, &MobileEngine::huntedParksChanged);
    m_parkSpotTimer.setInterval(kParkSpotPollMs);
    connect(&m_parkSpotTimer, &QTimer::timeout, this, [this] { pollParkSpots(); });
}

// One line for what the lists hold now ("Listed now (06:47 UTC): POTA 13,
// WWFF 1."), one for a list not read.
QVariantMap MobileEngine::parkSpots() const
{
    QStringList listed;
    QStringList failed;
    for (const QString& program : {QStringLiteral("POTA"), QStringLiteral("WWFF")}) {
        if (!parkSpotsOn(program)) {
            continue;
        }
        if (m_parkSpotFailed.contains(program)) {
            failed << tr("%1 not read (%2)").arg(program, m_parkSpotFailed.value(program));
        } else if (m_parkSpotCount.contains(program)) {
            listed << QStringLiteral("%1 %2").arg(program).arg(m_parkSpotCount.value(program));
        }
    }
    QStringList lines;
    if (!listed.isEmpty()) {
        lines << tr("Listed now (%1 UTC): %2.").arg(m_parkSpotReadUtc.toString(QStringLiteral("HH:mm")), listed.join(QStringLiteral(", ")));
    }
    if (!failed.isEmpty()) {
        lines << tr("%1; tried again in a minute.").arg(failed.join(QStringLiteral(", ")));
    }
    const bool ok = failed.isEmpty();
    return {{QStringLiteral("pota"), parkSpotsOn(QStringLiteral("POTA"))},
            {QStringLiteral("wwff"), parkSpotsOn(QStringLiteral("WWFF"))},
            {QStringLiteral("status"), lines.join(QLatin1Char('\n'))},
            {QStringLiteral("ok"), ok}};
}

void MobileEngine::setParkSpots(const QString& program, bool on)
{
    if (program != QLatin1String("POTA") && program != QLatin1String("WWFF")) {
        return;
    }
    if (parkSpotsOn(program) != on) {
        AppSettings::instance().setValue(parkSpotsKey(program), on ? QStringLiteral("True") : QStringLiteral("False"));
        qCInfo(lcMobile).noquote() << "spots:" << program << (on ? "on" : "off");
    }
    m_parkSpotCount.remove(program);
    m_parkSpotFailed.remove(program);
    if (!on) {
        // Its spots already on the radio age out there; once on again, the
        // ones still listed go again.
        const QString prefix = program + QLatin1Char(':');
        m_parkSpotSent.removeIf([&prefix](const QString& id) { return id.startsWith(prefix); });
        m_parkSpots.removeIf([&program](const QHash<QString, ParkSpot>::iterator it) { return it->sig == program; });
    }
    const bool wasPolling = m_parkSpotTimer.isActive();
    updateParkSpotPolling();
    if (on && wasPolling) {
        pollParkSpots(program);  // the other program was already being read
    }
    emit parkSpotsChanged();
}

// Read while either program is on and a radio is connected; the first read
// at once.
void MobileEngine::updateParkSpotPolling()
{
    const bool want = m_connected && (parkSpotsOn(QStringLiteral("POTA")) || parkSpotsOn(QStringLiteral("WWFF")));
    if (want && !m_parkSpotTimer.isActive()) {
        m_parkSpotTimer.start();
        pollParkSpots();
    } else if (!want && m_parkSpotTimer.isActive()) {
        m_parkSpotTimer.stop();
        // Another radio, or this one after a restart, gets them again.
        m_parkSpotSent.clear();
    }
}

void MobileEngine::pollParkSpots(const QString& only)
{
    if (!m_onlineLogNet || !m_connected) {
        return;
    }
    for (const QString& program : {QStringLiteral("POTA"), QStringLiteral("WWFF")}) {
        if (!parkSpotsOn(program) || (!only.isEmpty() && only != program)) {
            continue;
        }
        QNetworkRequest req(parkSpotsUrl(program));
        req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OksaSDR/%1").arg(appVersion()));
        req.setTransferTimeout(15000);
        QNetworkReply* reply = m_onlineLogNet->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply, program] {
            reply->deleteLater();
            if (!parkSpotsOn(program)) {
                return;
            }
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (reply->error() != QNetworkReply::NoError) {
                const QString why = status > 0 ? QStringLiteral("HTTP %1").arg(status) : reply->errorString();
                if (m_parkSpotFailed.value(program) != why) {
                    qCInfo(lcMobile).noquote() << "spots:" << program << "not read -" << why;
                }
                m_parkSpotFailed.insert(program, why);
                emit parkSpotsChanged();
                return;
            }
            readParkSpots(program, reply->readAll());
        });
    }
}

void MobileEngine::readParkSpots(const QString& program, const QByteArray& body)
{
    static const QRegularExpression refRe(QStringLiteral("^[A-Z0-9]{1,6}-[0-9]{4,5}$"));
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (!doc.isArray()) {
        const QString why = tr("not a spot list");
        if (m_parkSpotFailed.value(program) != why) {
            qCInfo(lcMobile).noquote() << "spots:" << program << "answered something else than its list";
        }
        m_parkSpotFailed.insert(program, why);
        emit parkSpotsChanged();
        return;
    }
    const bool pota = program == QLatin1String("POTA");
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const QString color = AppSettings::instance()
                              .value(pota ? QStringLiteral("PotaSpotColor") : QStringLiteral("WwffSpotColor"),
                                     pota ? QStringLiteral("#FFFF00") : QStringLiteral("#66FF66"))
                              .toString();
    int listed = 0;
    int placed = 0;
    for (const QJsonValue& value : doc.array()) {
        const QJsonObject o = value.toObject();
        const QString call = o.value(QStringLiteral("activator")).toString().trimmed().toUpper();
        const QString ref = o.value(QStringLiteral("reference")).toString().trimmed().toUpper();
        const QString mode = o.value(QStringLiteral("mode")).toString().trimmed().toUpper();
        QString id;
        double kHz = 0.0;
        QString park;
        qint64 lifeSec = 0;
        if (pota) {
            if (o.value(QStringLiteral("invalid")).toBool()) {
                continue;
            }
            id = QString::number(o.value(QStringLiteral("spotId")).toVariant().toLongLong());
            kHz = o.value(QStringLiteral("frequency")).toVariant().toDouble();
            park = o.value(QStringLiteral("name")).toString();
            if (park.isEmpty()) {
                park = o.value(QStringLiteral("parkName")).toString();
            }
            lifeSec = o.value(QStringLiteral("expire")).toInt();
            if (lifeSec <= 0) {
                lifeSec = 600;  // the desktop's
            }
        } else {
            id = QString::number(o.value(QStringLiteral("id")).toVariant().toLongLong());
            kHz = o.value(QStringLiteral("frequency_khz")).toVariant().toDouble();
            park = o.value(QStringLiteral("reference_name")).toString();
            const qint64 at = o.value(QStringLiteral("spot_time")).toVariant().toLongLong();
            lifeSec = at > 0 ? kWwffSpotLifeSec - (nowMs / 1000 - at) : 0;
        }
        if (call.isEmpty() || kHz <= 0.0 || lifeSec < 60 || !refRe.match(ref).hasMatch()) {
            continue;
        }
        ++listed;
        // The activator's park, for a tap on any spot of theirs.
        m_parkSpots.insert(call, {program, ref, nowMs + lifeSec * 1000});
        if (m_parkSpotSent.contains(program + QLatin1Char(':') + id)) {
            continue;
        }
        m_parkSpotSent.insert(program + QLatin1Char(':') + id);
        QString comment = ref;
        if (!park.trimmed().isEmpty()) {
            comment += QLatin1Char(' ') + park.simplified().left(40);
        }
        if (!mode.isEmpty()) {
            comment += QLatin1Char(' ') + mode;
        }
        const QString spotter = o.value(QStringLiteral("spotter")).toString().trimmed();
        if (queueRadioSpot(call, kHz / 1000.0, program, spotter.isEmpty() ? program : spotter, comment, int(lifeSec), color)) {
            ++placed;
        }
    }
    // Activators gone from the lists.
    m_parkSpots.removeIf([nowMs](const QHash<QString, ParkSpot>::iterator it) { return it->untilMs <= nowMs; });
    if (placed > 0 || m_parkSpotFailed.contains(program) || !m_parkSpotCount.contains(program)) {
        qCInfo(lcMobile).noquote() << "spots:" << program << "lists" << listed << "activators," << placed << "new to the radio";
    }
    m_parkSpotFailed.remove(program);
    m_parkSpotCount.insert(program, listed);
    m_parkSpotReadUtc = QDateTime::currentDateTimeUtc();
    emit parkSpotsChanged();
}

// ---- Roadmap 274: the parks hunted ----

namespace {
QString hunterLogPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("hunterlog.tsv"));
}

// Roadmap 305: the parks of pota.app's My Hunted Parks CSV, one a line.
QString potaHuntedPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("huntedparks.txt"));
}

// The rows of a CSV file: quoted fields may hold commas, doubled quotes and
// line breaks (park names have all three). pota.app's export starts with a
// byte order mark.
QList<QStringList> parseCsv(QString text)
{
    if (text.startsWith(QChar(0xFEFF))) {
        text.remove(0, 1);
    }
    QList<QStringList> rows;
    QStringList row;
    QString field;
    bool quoted = false;
    const auto endRow = [&] {
        row.append(field);
        field.clear();
        bool any = false;
        for (const QString& f : row) {
            any = any || !f.trimmed().isEmpty();
        }
        if (any) {
            rows.append(row);
        }
        row.clear();
    };
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (quoted) {
            if (c == QLatin1Char('"') && i + 1 < text.size() && text.at(i + 1) == QLatin1Char('"')) {
                field += QLatin1Char('"');
                ++i;
            } else if (c == QLatin1Char('"')) {
                quoted = false;
            } else {
                field += c;
            }
        } else if (c == QLatin1Char('"')) {
            quoted = true;
        } else if (c == QLatin1Char(',')) {
            row.append(field);
            field.clear();
        } else if (c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
            if (c == QLatin1Char('\r') && i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\n')) {
                ++i;
            }
            endRow();
        } else {
            field += c;
        }
    }
    if (!field.isEmpty() || !row.isEmpty()) {
        endRow();
    }
    return rows;
}

// pota.app's My Hunter Log as a browser copies its table: per row the date
// and time, the call worked, the operator, the hunter's call, the band
// ("15M"), the mode ("DATA (FT8)"), the location ("GB-ENG"), the park with
// its name ("GB-5960 Emer Bog …") and "Hunter", in cells parted by tabs and
// line breaks that differ by browser. A row of an n-fer per park. Rows:
// date, time, call, band, mode, park.
QList<QStringList> parseHunterLog(const QString& text)
{
    static const QRegularExpression rowStart(QStringLiteral("(\\d{4}-\\d{2}-\\d{2})[ \\t]+(\\d{1,2}:\\d{2})"));
    static const QRegularExpression cellSplit(QStringLiteral("[\\t\\r\\n]+"));
    static const QRegularExpression bandRe(QStringLiteral("^\\d+(\\.\\d+)?(C?M)$"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression parkRe(QStringLiteral("^([A-Z0-9]{1,4}(FF)?-\\d{4,5})\\b"));
    QList<QStringList> rows;
    QList<QRegularExpressionMatch> starts;
    auto it = rowStart.globalMatch(text);
    while (it.hasNext()) {
        starts.append(it.next());
    }
    for (int i = 0; i < starts.size(); ++i) {
        const qsizetype from = starts.at(i).capturedEnd();
        const qsizetype to = i + 1 < starts.size() ? starts.at(i + 1).capturedStart() : text.size();
        QStringList cells;
        for (const QString& cell : text.mid(from, to - from).split(cellSplit, Qt::SkipEmptyParts)) {
            const QString c = cell.trimmed();
            if (!c.isEmpty()) {
                cells.append(c);
            }
        }
        int band = -1;
        for (int c = 0; c < cells.size(); ++c) {
            if (bandRe.match(cells.at(c)).hasMatch()) {
                band = c;
                break;
            }
        }
        if (band < 1) {
            continue;
        }
        QString park;
        for (int c = band + 1; c < cells.size() && park.isEmpty(); ++c) {
            const QRegularExpressionMatch m = parkRe.match(cells.at(c).toUpper());
            if (m.hasMatch()) {
                park = m.captured(1);
            }
        }
        if (park.isEmpty()) {
            continue;
        }
        const QString mode = band + 1 < cells.size() ? cells.at(band + 1) : QString();
        rows.append({starts.at(i).captured(1), starts.at(i).captured(2), cells.first().toUpper(),
                     cells.at(band).toLower(), mode, park});
    }
    return rows;
}
} // namespace

void MobileEngine::loadHunterLog()
{
    m_hunterLogParks.clear();
    m_hunterLogRows = 0;
    QFile file(hunterLogPath());
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        for (const QByteArray& line : file.readAll().split('\n')) {
            const QList<QByteArray> f = line.split('\t');
            if (f.size() >= 6 && !f.at(5).isEmpty()) {
                m_hunterLogParks.insert(QString::fromUtf8(f.at(5)));
                ++m_hunterLogRows;
            }
        }
    }
    m_hunterLogPastedUtc = AppSettings::instance().value(QStringLiteral("MobileHunterLogPasted")).toString();
    m_potaHuntedParks.clear();
    QFile hunted(potaHuntedPath());
    if (hunted.open(QIODevice::ReadOnly | QIODevice::Text)) {
        for (const QByteArray& line : hunted.readAll().split('\n')) {
            const QString ref = QString::fromUtf8(line).trimmed();
            if (!ref.isEmpty()) {
                m_potaHuntedParks.insert(ref);
            }
        }
    }
    m_potaHuntedImportedUtc = AppSettings::instance().value(QStringLiteral("MobileHuntedParksImported")).toString();
    m_wkDirty = true;
}

QString MobileEngine::importHuntedParks(const QUrl& url)
{
    // Android hands a content:// URL, which QFile reads as it is; iOS and
    // the desktop a file URL.
    QFile file(url.isLocalFile() ? url.toLocalFile() : url.toString());
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(lcMobile) << "parks: Hunted Parks CSV: cannot open the file," << file.errorString();
        return tr("The file could not be opened.");
    }
    const QList<QStringList> rows = parseCsv(QString::fromUtf8(file.readAll()));
    file.close();
    const QStringList header = rows.isEmpty() ? QStringList() : rows.first();
    const auto column = [&header](const char* name) {
        for (qsizetype i = 0; i < header.size(); ++i) {
            if (header.at(i).trimmed().compare(QLatin1String(name), Qt::CaseInsensitive) == 0) {
                return int(i);
            }
        }
        return -1;
    };
    const int refAt = column("Reference");
    qCInfo(lcMobile) << "parks: Hunted Parks CSV," << qMax(0, int(rows.size()) - 1) << "rows, Reference column" << refAt;
    if (refAt < 0) {
        return tr("Not read: choose the CSV of My Hunted Parks from pota.app's My Stats (its Reference column holds the parks).");
    }
    // The activated parks' export has the same columns plus Activations:
    // those parks were activated, not hunted.
    if (column("Activations") >= 0) {
        return tr("Not read: this is the file of the parks you activated. Choose My Hunted Parks.");
    }
    static const QRegularExpression parkRef(QStringLiteral("^[A-Z0-9]{1,4}-\\d{3,6}$"));
    QSet<QString> parks;
    int skipped = 0;
    for (qsizetype i = 1; i < rows.size(); ++i) {
        const QString ref = rows.at(i).value(refAt).trimmed().toUpper();
        if (parkRef.match(ref).hasMatch()) {
            parks.insert(ref);
        } else {
            ++skipped;
        }
    }
    if (parks.isEmpty()) {
        return tr("Not read: the file lists no parks.");
    }
    QStringList sorted(parks.cbegin(), parks.cend());
    sorted.sort();
    QDir().mkpath(QFileInfo(potaHuntedPath()).absolutePath());
    QFile out(potaHuntedPath());
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)
        || out.write((sorted.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8()) < 0) {
        return tr("Read %1 parks, but they could not be saved on this device.").arg(parks.size());
    }
    out.close();
    const QSet<QString> before = m_potaHuntedParks;
    AppSettings::instance().setValue(QStringLiteral("MobileHuntedParksImported"),
                                     QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-dd")));
    AppSettings::instance().save();
    loadHunterLog();
    int added = 0;
    for (const QString& p : parks) {
        added += before.contains(p) ? 0 : 1;
    }
    qCInfo(lcMobile) << "parks: Hunted Parks CSV read," << parks.size() << "parks," << added << "new," << skipped << "rows skipped";
    emit huntedParksChanged();
    emit spotsChanged();
    return tr("Read %1 parks (%2 new). Import again after the next download from pota.app.").arg(parks.size()).arg(added);
}

QString MobileEngine::pasteHunterLog(const QString& given)
{
    const QString text = given.isEmpty() && QGuiApplication::clipboard() ? QGuiApplication::clipboard()->text() : given;
    const QList<QStringList> rows = parseHunterLog(text);
    qCInfo(lcMobile) << "parks: Hunter Log pasted," << text.size() << "characters," << rows.size() << "rows";
    if (rows.isEmpty()) {
        return tr("Nothing read: copy the table on pota.app's My Hunter Log first (select it all, Copy), then tap Paste here.");
    }
    // The rows kept so far and the new ones, each once.
    QSet<QString> lines;
    QStringList ordered;
    QFile old(hunterLogPath());
    if (old.open(QIODevice::ReadOnly | QIODevice::Text)) {
        for (const QString& line : QString::fromUtf8(old.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
            if (!lines.contains(line)) {
                lines.insert(line);
                ordered.append(line);
            }
        }
        old.close();
    }
    const QSet<QString> parksBefore = m_hunterLogParks;
    int added = 0;
    QSet<QString> pastedParks;
    for (const QStringList& r : rows) {
        pastedParks.insert(r.at(5));
        const QString line = r.join(QLatin1Char('\t'));
        if (!lines.contains(line)) {
            lines.insert(line);
            ordered.append(line);
            ++added;
        }
    }
    QDir().mkpath(QFileInfo(hunterLogPath()).absolutePath());
    QFile file(hunterLogPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)
        || file.write((ordered.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8()) < 0) {
        return tr("Read %1 rows, but they could not be saved on this device.").arg(rows.size());
    }
    file.close();
    AppSettings::instance().setValue(QStringLiteral("MobileHunterLogPasted"),
                                     QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyy-MM-dd")));
    AppSettings::instance().save();
    loadHunterLog();
    int newParks = 0;
    for (const QString& p : pastedParks) {
        newParks += parksBefore.contains(p) ? 0 : 1;
    }
    qCInfo(lcMobile) << "parks: Hunter Log" << rows.size() << "rows," << added << "new," << pastedParks.size()
                     << "parks," << newParks << "not known before; kept" << m_hunterLogRows << "rows";
    emit huntedParksChanged();
    emit spotsChanged();
    return tr("Read %1 QSOs in %2 parks (%3 rows new). Paste again for another page of the Hunter Log.")
        .arg(rows.size()).arg(pastedParks.size()).arg(added);
}

void MobileEngine::forgetHunterLog()
{
    QFile::remove(hunterLogPath());
    QFile::remove(potaHuntedPath());
    AppSettings::instance().remove(QStringLiteral("MobileHunterLogPasted"));
    AppSettings::instance().remove(QStringLiteral("MobileHuntedParksImported"));
    AppSettings::instance().save();
    loadHunterLog();
    qCInfo(lcMobile) << "parks: the pasted Hunter Log and the imported Hunted Parks forgotten";
    emit huntedParksChanged();
    emit spotsChanged();
}

bool MobileEngine::parkHunted(const QString& ref) const
{
    if (m_wkDirty) {
        const_cast<MobileEngine*>(this)->rebuildWorked();
    }
    return m_wkParks.contains(ref.trimmed().toUpper());
}

QString MobileEngine::activatorPark(const QString& call) const
{
    const auto park = m_parkSpots.constFind(call.trimmed().toUpper());
    if (park == m_parkSpots.constEnd() || park->untilMs <= QDateTime::currentMSecsSinceEpoch()) {
        return {};
    }
    return park->ref;
}

QString MobileEngine::huntedParksStatus() const
{
    if (m_wkDirty) {
        const_cast<MobileEngine*>(this)->rebuildWorked();
    }
    QString line = tr("Parks hunted: %1.").arg(m_wkParks.size());
    if (m_hunterLogRows > 0) {
        line += QLatin1Char(' ') + tr("pota.app's Hunter Log: %1 QSOs in %2 parks (pasted %3).")
                                       .arg(m_hunterLogRows).arg(m_hunterLogParks.size()).arg(m_hunterLogPastedUtc);
    }
    if (!m_potaHuntedParks.isEmpty()) {
        line += QLatin1Char(' ') + tr("pota.app's Hunted Parks: %1 parks (imported %2).")
                                       .arg(m_potaHuntedParks.size()).arg(m_potaHuntedImportedUtc);
    }
    line += QLatin1Char(' ') + tr("Your log and logbooks: %1 parks.").arg(m_wkLogParks);
    return line;
}

bool MobileEngine::shareHunterLogAdif()
{
    QFile file(hunterLogPath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setLastError(tr("Paste pota.app's Hunter Log first."));
        return false;
    }
    // pota.app's mode ("DATA (FT8)", "PHONE (SSB)", "CW") as ADIF's: the
    // word in the brackets where there is one. FT4 is "DATA (MFSK)" there,
    // ADIF's MFSK (submode FT4), which is what Wavelog's match reads.
    const auto adifMode = [](const QString& m) {
        const qsizetype open = m.indexOf(QLatin1Char('('));
        const qsizetype close = m.indexOf(QLatin1Char(')'), open + 1);
        return (open >= 0 && close > open ? m.mid(open + 1, close - open - 1) : m).trimmed().toUpper();
    };
    QString text = QStringLiteral("OksaSDR: pota.app's Hunter Log, for Wavelog's ADIF Import > POTA\n"
                                  "<ADIF_VER:5>3.1.4 <PROGRAMID:7>OksaSDR <EOH>\n");
    int rows = 0;
    for (const QString& line : QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QStringList f = line.split(QLatin1Char('\t'));
        if (f.size() < 6) {
            continue;
        }
        const QString date = QString(f.at(0)).remove(QLatin1Char('-'));
        const QString time = QString(f.at(1)).remove(QLatin1Char(':')).rightJustified(4, QLatin1Char('0'));
        text += QsoLog::adifRecord({{QStringLiteral("CALL"), f.at(2)},
                                    {QStringLiteral("QSO_DATE"), date},
                                    {QStringLiteral("TIME_ON"), time},
                                    {QStringLiteral("BAND"), f.at(3)},
                                    {QStringLiteral("MODE"), adifMode(f.at(4))},
                                    {QStringLiteral("POTA_REF"), f.at(5)},
                                    {QStringLiteral("SIG"), QStringLiteral("POTA")},
                                    {QStringLiteral("SIG_INFO"), f.at(5)}})
                + QLatin1Char('\n');
        ++rows;
    }
    if (rows == 0) {
        setLastError(tr("Paste pota.app's Hunter Log first."));
        return false;
    }
    const QString dir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("share"));
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(QStringLiteral("OksaSDR-pota-hunter-%1.adi")
                                                .arg(QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd"))));
    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text) || out.write(text.toUtf8()) < 0) {
        setLastError(tr("The file could not be prepared for sharing."));
        return false;
    }
    out.close();
    qCInfo(lcMobile) << "parks: Hunter Log shared as ADIF," << rows << "rows";
    return shareFile(tr("POTA hunter log for Wavelog (ADIF)"), path, QStringLiteral("text/plain"));
}

}  // namespace AetherSDR::mobile
