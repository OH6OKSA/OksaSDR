#include "QsoLog.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

namespace AetherSDR::mobile {

namespace {
// Fields in the order they are written; anything else follows alphabetically.
const QStringList kFieldOrder = {
    QStringLiteral("CALL"), QStringLiteral("QSO_DATE"), QStringLiteral("TIME_ON"), QStringLiteral("TIME_OFF"),
    QStringLiteral("FREQ"), QStringLiteral("BAND"), QStringLiteral("MODE"), QStringLiteral("SUBMODE"),
    QStringLiteral("RST_SENT"), QStringLiteral("RST_RCVD"), QStringLiteral("TX_PWR"), QStringLiteral("NAME"),
    QStringLiteral("QTH"), QStringLiteral("GRIDSQUARE"), QStringLiteral("COUNTRY"), QStringLiteral("CONT"),
    QStringLiteral("CQZ"), QStringLiteral("SIG"), QStringLiteral("SIG_INFO"), QStringLiteral("MY_SIG"),
    QStringLiteral("MY_SIG_INFO"), QStringLiteral("STATION_CALLSIGN"), QStringLiteral("MY_GRIDSQUARE"),
    QStringLiteral("COMMENT")};
} // namespace

QString QsoLog::defaultPath()
{
    const QString name = QStringLiteral("oksasdr-log.adi");
    const QString legacy = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(name);
#if defined(Q_OS_IOS)
    const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(name);
#elif defined(Q_OS_ANDROID)
    const QString path = legacy;
#else
    const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
                             .filePath(QStringLiteral("OksaSDR/") + name);
#endif
    // A log from before the move: copied once, the old file left as it was.
    if (path != legacy && !QFile::exists(path) && QFile::exists(legacy)) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile::copy(legacy, path);
    }
    return path;
}

QString QsoLog::defaultMirrorPath()
{
#ifdef Q_OS_ANDROID
    const QJniObject dirName = QJniObject::getStaticObjectField("android/os/Environment", "DIRECTORY_DOCUMENTS",
                                                                "Ljava/lang/String;");
    const QJniObject dir = QJniObject::callStaticObjectMethod("android/os/Environment",
                                                              "getExternalStoragePublicDirectory",
                                                              "(Ljava/lang/String;)Ljava/io/File;", dirName.object<jstring>());
    if (!dir.isValid()) {
        return {};
    }
    const QString docs = dir.callObjectMethod("getAbsolutePath", "()Ljava/lang/String;").toString();
#ifdef OKSASDR_TRIAL
    // The released app beside it has its copy in OksaSDR.
    return docs.isEmpty() ? QString() : QDir(docs).filePath(QStringLiteral("OksaSDR Trial/oksasdr-log.adi"));
#else
    return docs.isEmpty() ? QString() : QDir(docs).filePath(QStringLiteral("OksaSDR/oksasdr-log.adi"));
#endif
#else
    return {};
#endif
}

void QsoLog::setMirrorPath(const QString& path)
{
    m_mirrorPath = path;
    writeMirror();
}

namespace {

// One writer at a time: an import writes from a worker while a contact can
// be logged.
QMutex& fileMutex()
{
    static QMutex mutex;
    return mutex;
}

bool copyMirror(const QString& path, const QString& mirror)
{
    if (mirror.isEmpty() || !QFile::exists(path)) {
        return false;
    }
    QDir().mkpath(QFileInfo(mirror).absolutePath());
    QFile in(path);
    QFile out(mirror);
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return out.write(in.readAll()) >= 0 && out.error() == QFileDevice::NoError;
}

} // namespace

void QsoLog::writeMirror()
{
    QMutexLocker lock(&fileMutex());
    m_mirrorOk = copyMirror(m_path, m_mirrorPath);
}

QsoLog::QsoLog(QString path, bool load)
    : m_path(std::move(path))
{
    if (m_path.isEmpty()) {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        m_path = QDir(dir).filePath(QStringLiteral("oksasdr-log.adi"));
    }
    if (load) {
        adopt(read(m_path));
    }
}

QsoLog::Loaded QsoLog::read(const QString& path)
{
    Loaded loaded;
    QByteArray data;
    {
        QMutexLocker lock(&fileMutex());
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return loaded;
        }
        data = file.readAll();
    }
    // Entries as they come, the newest full records kept.
    parseAdifEach(data, [&loaded](QVariantMap&& r) {
        loaded.entries.append(entryOf(r));
        loaded.recent.append(std::move(r));
        if (loaded.recent.size() > 2 * kRecent) {
            loaded.recent.remove(0, loaded.recent.size() - kRecent);
        }
    });
    if (loaded.recent.size() > kRecent) {
        loaded.recent.remove(0, loaded.recent.size() - kRecent);
    }
    return loaded;
}

void QsoLog::adopt(Loaded loaded)
{
    // Contacts appended while the file was being read come after it.
    loaded.entries.append(m_entries);
    loaded.recent.append(m_recent);
    m_entries = std::move(loaded.entries);
    m_recent = std::move(loaded.recent);
    if (m_recent.size() > kRecent) {
        m_recent.remove(0, m_recent.size() - kRecent);
    }
    m_loaded = true;
}

bool QsoLog::append(const QVariantMap& record)
{
    return appendAll({record});
}

// Several contacts in one write and one mirror copy: an import of 20 000
// appended and mirrored each one (on Android a copy of the whole growing
// file per contact), which held the app for minutes.
bool QsoLog::appendAll(const QList<QVariantMap>& records)
{
    if (records.isEmpty()) {
        return true;
    }
    QString adif;
    QList<QsoEntry> entries;
    for (const QVariantMap& r : records) {
        adif += adifRecord(r) + QLatin1Char('\n');
        entries.append(entryOf(r));
    }
    bool mirrorOk = false;
    if (!writeText(m_path, m_mirrorPath, adif, &mirrorOk)) {
        return false;
    }
    addWritten(entries, records, mirrorOk);
    return true;
}

namespace {
const char* const kAdifHeader = "OksaSDR log\n<ADIF_VER:5>3.1.4 <PROGRAMID:7>OksaSDR <EOH>\n";

// A file moved within the same storage: a rename, else a copy and a remove.
bool moveFile(const QString& from, const QString& to)
{
    if (QFile::rename(from, to)) {
        return true;
    }
    return QFile::copy(from, to) && QFile::remove(from);
}
} // namespace

bool QsoLog::startFile(const QString& path, const QString& mirror, const QString& archive, const QString& swapIn)
{
    QMutexLocker lock(&fileMutex());
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (QFile::exists(path)) {
        if (!archive.isEmpty()) {
            QDir().mkpath(QFileInfo(archive).absolutePath());
            if (QFile::exists(archive) || !moveFile(path, archive)) {
                return false;
            }
        } else {
            // Only a log without a contact goes without a copy: a file with
            // a record in it is never removed (whatever its read made of it).
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly) || file.readAll().toUpper().contains("<EOR>")) {
                return false;
            }
            file.close();
            if (!QFile::remove(path)) {
                return false;
            }
        }
    }
    if (!swapIn.isEmpty()) {
        if (!moveFile(swapIn, path)) {
            return false;
        }
    } else {
        // The header written at once: a missing file would bring an older
        // log of the app's data folder back (defaultPath()'s one-time copy).
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text) || file.write(kAdifHeader) < 0) {
            return false;
        }
    }
    copyMirror(path, mirror);
    return true;
}

bool QsoLog::writeText(const QString& path, const QString& mirror, const QString& adif, bool* mirrorOk)
{
    if (adif.isEmpty()) {
        return true;
    }
    QMutexLocker lock(&fileMutex());
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    const bool fresh = !file.exists() || file.size() == 0;
    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        return false;
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    if (fresh) {
        out << kAdifHeader;
    }
    out << adif;
    out.flush();
    if (file.error() != QFileDevice::NoError) {
        return false;
    }
    file.close();
    const bool copied = copyMirror(path, mirror);
    if (mirrorOk) {
        *mirrorOk = copied;
    }
    return true;
}

namespace {

// Whether a record is the one the operator picked: the fields a list row
// and a dupe check go by, the frequency by value.
bool sameContact(const QVariantMap& a, const QVariantMap& b)
{
    for (const char* k : {"CALL", "QSO_DATE", "TIME_ON", "BAND", "MODE"}) {
        const QString key = QLatin1String(k);
        if (a.value(key).toString().trimmed().compare(b.value(key).toString().trimmed(), Qt::CaseInsensitive) != 0) {
            return false;
        }
    }
    const QString fa = a.value(QStringLiteral("FREQ")).toString().trimmed();
    const QString fb = b.value(QStringLiteral("FREQ")).toString().trimmed();
    return fa == fb || std::abs(fa.toDouble() - fb.toDouble()) < 0.0000005;
}

} // namespace

// A record's span in ADIF bytes replaced (or, with an empty replacement,
// removed with its line break): the newest record that is the contact. Loose
// (the shared ADIF file, roadmap 123, which another program may have saved
// in its own way): the call, date, band and mode, the time by its hours and
// minutes, the frequency not compared; and only the fields the edit changed
// are changed in the file's record, so what the other program keeps there
// (its own fields, the QSL states, the seconds of the time) stays.
bool QsoLog::replaceInAdif(const QByteArray& data, const QVariantMap& match, const QVariantMap& replacement, bool loose,
                           QByteArray* result)
{
    const auto same = [loose](const QVariantMap& a, const QVariantMap& b) {
        if (!loose) {
            return sameContact(a, b);
        }
        for (const char* k : {"CALL", "QSO_DATE", "BAND", "MODE"}) {
            const QString key = QLatin1String(k);
            if (a.value(key).toString().trimmed().compare(b.value(key).toString().trimmed(), Qt::CaseInsensitive) != 0) {
                return false;
            }
        }
        return a.value(QStringLiteral("TIME_ON")).toString().trimmed().left(4)
               == b.value(QStringLiteral("TIME_ON")).toString().trimmed().left(4);
    };
    // Each record's bytes, from its first tag to the end of its <EOR>, as
    // parseAdifEach reads them.
    struct Span {
        qsizetype start;
        qsizetype end;
    };
    Span found{-1, -1};
    QVariantMap foundRecord;
    qsizetype i = 0;
    const qsizetype eoh = data.indexOf("<EOH>") >= 0 ? data.indexOf("<EOH>") : data.indexOf("<eoh>");
    if (eoh >= 0) {
        i = eoh + 5;
    }
    qsizetype start = -1;
    QVariantMap current;
    while (i < data.size()) {
        const qsizetype lt = data.indexOf('<', i);
        if (lt < 0) {
            break;
        }
        const qsizetype gt = data.indexOf('>', lt);
        if (gt < 0) {
            break;
        }
        const QByteArray tag = data.mid(lt + 1, gt - lt - 1);
        if (start < 0) {
            start = lt;
        }
        i = gt + 1;
        if (tag.compare("EOR", Qt::CaseInsensitive) == 0) {
            if (!current.isEmpty() && same(current, match)) {
                found = {start, i};  // the newest one wins
                foundRecord = current;
            }
            current = QVariantMap();
            start = -1;
            continue;
        }
        const QList<QByteArray> parts = tag.split(':');
        if (parts.size() < 2) {
            continue;
        }
        bool ok = false;
        const int len = parts.at(1).toInt(&ok);
        if (!ok || len < 0 || i + len > data.size()) {
            continue;
        }
        current.insert(QString::fromLatin1(parts.at(0)).toUpper(), QString::fromUtf8(data.mid(i, len)));
        i += len;
    }
    if (found.start < 0) {
        return false;
    }
    QByteArray out = data.left(found.start);
    qsizetype rest = found.end;
    if (replacement.isEmpty()) {
        // The deleted record's line break goes with it.
        while (rest < data.size() && (data.at(rest) == '\r' || data.at(rest) == '\n')) {
            ++rest;
        }
    } else if (loose) {
        QVariantMap merged = foundRecord;
        QStringList keys = match.keys() + replacement.keys();
        keys.removeDuplicates();
        for (const QString& k : std::as_const(keys)) {
            const QString was = match.value(k).toString();
            const QString now = replacement.value(k).toString();
            if (was == now) {
                continue;
            }
            if (now.isEmpty()) {
                merged.remove(k);
            } else {
                merged.insert(k, now);
            }
        }
        out += adifRecord(merged).toUtf8();
    } else {
        out += adifRecord(replacement).toUtf8();
    }
    out += data.mid(rest);
    *result = out;
    return true;
}

bool QsoLog::replaceInFile(const QString& path, const QString& mirror, const QVariantMap& match,
                           const QVariantMap& replacement, bool* mirrorOk)
{
    QMutexLocker lock(&fileMutex());
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray data = in.readAll();
    in.close();
    QByteArray out;
    if (!replaceInAdif(data, match, replacement, false, &out)) {
        return false;
    }
    QSaveFile save(path);
    if (!save.open(QIODevice::WriteOnly) || save.write(out) != out.size() || !save.commit()) {
        return false;
    }
    const bool copied = copyMirror(path, mirror);
    if (mirrorOk) {
        *mirrorOk = copied;
    }
    return true;
}

void QsoLog::applyReplace(const QVariantMap& match, const QVariantMap& replacement, bool mirrorOk)
{
    // No read back of the whole file (814 ms for 17937 contacts on a phone),
    // and no race with a contact logged meanwhile: the file's change made
    // here too, as replaceInAdif made it there (the newest that matches).
    const QsoEntry old = entryOf(match);
    for (qsizetype i = m_entries.size() - 1; i >= 0; --i) {
        const QsoEntry& e = m_entries.at(i);
        if (e.call == old.call && e.date == old.date && e.time == old.time && e.band == old.band && e.mode == old.mode) {
            if (replacement.isEmpty()) {
                m_entries.removeAt(i);
            } else {
                m_entries[i] = entryOf(replacement);
            }
            break;
        }
    }
    for (qsizetype i = m_recent.size() - 1; i >= 0; --i) {
        if (sameContact(m_recent.at(i), match)) {
            if (replacement.isEmpty()) {
                m_recent.removeAt(i);
            } else {
                m_recent[i] = replacement;
            }
            break;
        }
    }
    m_mirrorOk = mirrorOk;
}

void QsoLog::addWritten(const QList<QsoEntry>& entries, const QList<QVariantMap>& newest, bool mirrorOk)
{
    addEntries(entries, newest);
    m_mirrorOk = mirrorOk;
}

void QsoLog::addEntries(const QList<QsoEntry>& entries, const QList<QVariantMap>& newest)
{
    m_entries.append(entries);
    m_recent.append(newest.size() > kRecent ? newest.mid(newest.size() - kRecent) : newest);
    if (m_recent.size() > kRecent) {
        m_recent.remove(0, m_recent.size() - kRecent);
    }
}

int QsoLog::workedCount(const QString& call) const
{
    const QString c = call.trimmed().toUpper();
    int n = 0;
    for (const QsoEntry& e : m_entries) {
        if (e.call == c) {
            ++n;
        }
    }
    return n;
}

bool QsoLog::isDupe(const QString& call, const QString& band, const QString& mode) const
{
    const QString c = call.trimmed().toUpper();
    const QString b = band.toLower();
    const QString group = modeGroup(mode);
    for (const QsoEntry& e : m_entries) {
        if (e.call == c && e.band == b && modeGroup(e.mode) == group) {
            return true;
        }
    }
    return false;
}

QsoEntry QsoLog::entryOf(const QVariantMap& r)
{
    // Band and mode names shared between entries (a few dozen in a log).
    static thread_local QSet<QString> pool;
    const auto shared = [](QString s) {
        const auto it = pool.constFind(s);
        if (it != pool.cend()) {
            return *it;
        }
        pool.insert(s);
        return s;
    };
    QsoEntry e;
    e.call = r.value(QStringLiteral("CALL")).toString().trimmed().toUpper();
    e.band = shared(r.value(QStringLiteral("BAND")).toString().trimmed().toLower());
    e.mode = shared(r.value(QStringLiteral("MODE")).toString().trimmed().toUpper());
    e.submode = shared(r.value(QStringLiteral("SUBMODE")).toString().trimmed().toUpper());
    e.date = r.value(QStringLiteral("QSO_DATE")).toString().trimmed().left(8).toUInt();
    e.time = r.value(QStringLiteral("TIME_ON")).toString().trimmed().left(4).toUShort();
    e.cqz = quint8(std::clamp(r.value(QStringLiteral("CQZ")).toInt(), 0, 255));
    e.dxcc = quint16(std::clamp(r.value(QStringLiteral("DXCC")).toString().trimmed().toInt(), 0, 65535));
    {
        const auto yes = [&r](const char* field) {
            const QString v = r.value(QLatin1String(field)).toString().trimmed().toUpper();
            return v == QLatin1String("Y") || v == QLatin1String("V");
        };
        e.confirmed = yes("LOTW_QSL_RCVD") || yes("QSL_RCVD") || r.value(QStringLiteral("CFM")).toString() == QLatin1String("1");
    }
    // The other station's parks (roadmap 274): ADIF's SIG POTA / WWFF with
    // SIG_INFO, POTA_REF (a list, each maybe "US-1234@US-CA"), WWFF_REF, and
    // the read-back file's own column (PARKS).
    QStringList parks;
    const auto take = [&parks](const QString& list) {
        for (const QString& part : list.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString ref = part.section(QLatin1Char('@'), 0, 0).trimmed().toUpper();
            if (!ref.isEmpty() && ref.contains(QLatin1Char('-')) && !parks.contains(ref)) {
                parks.append(ref);
            }
        }
    };
    const QString sig = r.value(QStringLiteral("SIG")).toString().trimmed().toUpper();
    if (sig == QLatin1String("POTA") || sig == QLatin1String("WWFF")) {
        take(r.value(QStringLiteral("SIG_INFO")).toString());
    }
    take(r.value(QStringLiteral("POTA_REF")).toString());
    take(r.value(QStringLiteral("WWFF_REF")).toString());
    take(r.value(QStringLiteral("PARKS")).toString());
    e.parks = parks.join(QLatin1Char(','));
    return e;
}

QString QsoLog::dedupeKey(const QsoEntry& e)
{
    return e.call + QLatin1Char('|') + QString::number(e.date) + QLatin1Char('|')
           + QStringLiteral("%1").arg(e.time, 4, 10, QLatin1Char('0')) + QLatin1Char('|') + e.band
           + QLatin1Char('|') + e.mode;
}

QString QsoLog::adifRecord(const QVariantMap& record)
{
    QStringList keys;
    for (const QString& k : kFieldOrder) {
        if (record.contains(k)) {
            keys << k;
        }
    }
    QStringList rest;
    for (auto it = record.cbegin(); it != record.cend(); ++it) {
        if (!kFieldOrder.contains(it.key())) {
            rest << it.key();
        }
    }
    rest.sort();
    keys << rest;
    QString out;
    for (const QString& k : std::as_const(keys)) {
        const QString v = record.value(k).toString().trimmed();
        if (v.isEmpty()) {
            continue;
        }
        // The length counts the UTF-8 bytes, as ADIF readers expect.
        out += QStringLiteral("<%1:%2>%3 ").arg(k.toUpper()).arg(v.toUtf8().size()).arg(v);
    }
    return out + QStringLiteral("<EOR>");
}

QList<QVariantMap> QsoLog::parseAdif(const QString& text)
{
    QList<QVariantMap> records;
    parseAdifEach(text.toUtf8(), [&records](QVariantMap&& r) { records.append(std::move(r)); });
    return records;
}

void QsoLog::parseAdifEach(const QByteArray& bytes, const std::function<void(QVariantMap&&)>& each)
{
    qsizetype i = 0;
    const qsizetype eoh = bytes.indexOf("<EOH>") >= 0 ? bytes.indexOf("<EOH>") : bytes.indexOf("<eoh>");
    if (eoh >= 0) {
        i = eoh + 5;
    }
    QVariantMap current;
    while (i < bytes.size()) {
        const qsizetype lt = bytes.indexOf('<', i);
        if (lt < 0) {
            break;
        }
        const qsizetype gt = bytes.indexOf('>', lt);
        if (gt < 0) {
            break;
        }
        const QByteArray tag = bytes.mid(lt + 1, gt - lt - 1);
        i = gt + 1;
        if (tag.compare("EOR", Qt::CaseInsensitive) == 0) {
            if (!current.isEmpty()) {
                each(std::move(current));
            }
            current = QVariantMap();
            continue;
        }
        const QList<QByteArray> parts = tag.split(':');
        if (parts.size() < 2) {
            continue;
        }
        bool ok = false;
        const int len = parts.at(1).toInt(&ok);
        if (!ok || len < 0 || i + len > bytes.size()) {
            continue;
        }
        current.insert(QString::fromLatin1(parts.at(0)).toUpper(), QString::fromUtf8(bytes.mid(i, len)));
        i += len;
    }
}

QString QsoLog::bandOf(double mhz)
{
    struct Band { double lo, hi; const char* name; };
    static const Band kBands[] = {
        {0.1357, 0.1378, "2190m"}, {0.472, 0.479, "630m"}, {1.8, 2.0, "160m"}, {3.5, 4.0, "80m"},
        {5.06, 5.45, "60m"}, {7.0, 7.3, "40m"}, {10.1, 10.15, "30m"}, {14.0, 14.35, "20m"},
        {18.068, 18.168, "17m"}, {21.0, 21.45, "15m"}, {24.89, 24.99, "12m"}, {28.0, 29.7, "10m"},
        {40.0, 45.0, "8m"}, {50.0, 54.0, "6m"}, {70.0, 71.0, "4m"}, {144.0, 148.0, "2m"},
        {222.0, 225.0, "1.25m"}, {420.0, 450.0, "70cm"}, {902.0, 928.0, "33cm"}, {1240.0, 1300.0, "23cm"},
        {2300.0, 2450.0, "13cm"}, {10000.0, 10500.0, "3cm"}};
    for (const Band& b : kBands) {
        if (mhz >= b.lo && mhz <= b.hi) {
            return QString::fromLatin1(b.name);
        }
    }
    return {};
}

QPair<QString, QString> QsoLog::adifMode(const QString& radioMode)
{
    const QString m = radioMode.toUpper();
    if (m == QLatin1String("USB") || m == QLatin1String("LSB")) {
        return {QStringLiteral("SSB"), m};
    }
    if (m == QLatin1String("CW") || m == QLatin1String("AM") || m == QLatin1String("FM")) {
        return {m, QString()};
    }
    if (m == QLatin1String("NFM") || m == QLatin1String("DFM")) {
        return {QStringLiteral("FM"), QString()};
    }
    if (m == QLatin1String("SAM")) {
        return {QStringLiteral("AM"), QString()};
    }
    if (m == QLatin1String("RTTY")) {
        return {QStringLiteral("RTTY"), QString()};
    }
    // ADIF 3: PSK31 and PSK63 are submodes of PSK.
    if (m == QLatin1String("PSK31") || m == QLatin1String("PSK63")) {
        return {QStringLiteral("PSK"), m};
    }
    if (m == QLatin1String("DIGU") || m == QLatin1String("DIGL")) {
        return {QStringLiteral("DATA"), QString()};
    }
    // ADIF 3: FT4 and JS8 are submodes of MFSK (FT8 a mode of its own), and
    // FreeDV's RADE is FREEDV under DIGITALVOICE (roadmap 542).
    if (m == QLatin1String("FT4") || m == QLatin1String("JS8")) {
        return {QStringLiteral("MFSK"), m};
    }
    if (m == QLatin1String("FREEDV")) {
        return {QStringLiteral("DIGITALVOICE"), m};
    }
    // ADIF 3: OLIVIA with its submode, e.g. "OLIVIA 8/250" (roadmap 453).
    if (m.startsWith(QLatin1String("OLIVIA"))) {
        return {QStringLiteral("OLIVIA"), m.contains(QLatin1Char('/')) ? m : QString()};
    }
    return {m, QString()};
}

QString QsoLog::shownMode(const QString& radioMode)
{
    const auto [mode, submode] = adifMode(radioMode);
    const bool bySub = mode == QLatin1String("PSK") || mode == QLatin1String("MFSK") || mode == QLatin1String("DIGITALVOICE");
    return bySub && !submode.isEmpty() ? submode : mode;
}

QString QsoLog::modeGroup(const QString& adifMode)
{
    const QString m = adifMode.toUpper();
    if (m == QLatin1String("CW")) {
        return QStringLiteral("CW");
    }
    if (m == QLatin1String("SSB") || m == QLatin1String("AM") || m == QLatin1String("FM")
        || m == QLatin1String("USB") || m == QLatin1String("LSB") || m == QLatin1String("NFM")
        || m == QLatin1String("SAM") || m == QLatin1String("DFM")
        || m == QLatin1String("DIGITALVOICE")) {
        return QStringLiteral("PHONE");
    }
    return QStringLiteral("DATA");
}

namespace KnownLog {

namespace {
QMutex& knownMutex()
{
    static QMutex mutex;
    return mutex;
}

QString lineOf(const QsoEntry& e)
{
    return e.call + QLatin1Char('\t') + e.band + QLatin1Char('\t') + e.mode + QLatin1Char('\t') + e.submode
           + QLatin1Char('\t') + QString::number(e.date) + QLatin1Char('\t') + QString::number(e.time)
           + QLatin1Char('\t') + QString::number(e.cqz) + QLatin1Char('\t') + e.parks
           + QLatin1Char('\t') + (e.confirmed ? QLatin1Char('1') : QLatin1Char('0'))
           + QLatin1Char('\t') + QString::number(e.dxcc) + QLatin1Char('\n');
}

bool writeLines(const QString& path, const QList<QsoEntry>& entries, QIODevice::OpenMode mode)
{
    QMutexLocker lock(&knownMutex());
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(mode | QIODevice::Text)) {
        return false;
    }
    QString text;
    text.reserve(entries.size() * 40);
    for (const QsoEntry& e : entries) {
        text += lineOf(e);
    }
    return file.write(text.toUtf8()) >= 0;
}

// Minutes since the start of the Julian calendar, -1 without a date.
qint64 minuteOf(const QsoEntry& e)
{
    const QDate day(int(e.date / 10000), int(e.date / 100 % 100), int(e.date % 100));
    if (!day.isValid()) {
        return -1;
    }
    return day.toJulianDay() * 1440 + (e.time / 100) * 60 + e.time % 100;
}
} // namespace

QString defaultPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("logbook-known.tsv"));
}

QString qrzPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("qrzlog-known.tsv"));
}

QString lotwPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("lotw-confirmed.tsv"));
}

QString sharedPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("sharedfile-known.tsv"));
}

bool lacksDxcc(const QString& path)
{
    QMutexLocker lock(&knownMutex());
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;  // no copy: the first read is whole anyway
    }
    while (!file.atEnd()) {
        const QByteArray line = file.readLine().trimmed();
        if (!line.isEmpty()) {
            return line.count('\t') < 9;  // 10 columns since roadmap 320
        }
    }
    return false;
}

QList<QsoEntry> read(const QString& path)
{
    QList<QsoEntry> entries;
    QByteArray data;
    {
        QMutexLocker lock(&knownMutex());
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return entries;
        }
        data = file.readAll();
    }
    // The same shared band and mode strings as the log's entries.
    for (const QByteArray& line : data.split('\n')) {
        const QList<QByteArray> f = line.split('\t');
        if (f.size() < 7 || f.at(0).isEmpty()) {
            continue;
        }
        QVariantMap r{{QStringLiteral("CALL"), QString::fromUtf8(f.at(0))},
                      {QStringLiteral("BAND"), QString::fromUtf8(f.at(1))},
                      {QStringLiteral("MODE"), QString::fromUtf8(f.at(2))},
                      {QStringLiteral("SUBMODE"), QString::fromUtf8(f.at(3))},
                      {QStringLiteral("QSO_DATE"), QString::fromUtf8(f.at(4))},
                      {QStringLiteral("TIME_ON"), QStringLiteral("%1").arg(f.at(5).toInt(), 4, 10, QLatin1Char('0'))},
                      {QStringLiteral("CQZ"), QString::fromUtf8(f.at(6))},
                      // The parks since roadmap 274 (an older file has 7 columns).
                      {QStringLiteral("PARKS"), f.size() > 7 ? QString::fromUtf8(f.at(7)).trimmed() : QString()},
                      // Confirmed (LoTW / QSL) since roadmap 5 (older: 8 columns).
                      {QStringLiteral("CFM"), f.size() > 8 ? QString::fromUtf8(f.at(8)).trimmed() : QString()},
                      // The source's own DXCC entity since roadmap 320 (older: 9 columns).
                      {QStringLiteral("DXCC"), f.size() > 9 ? QString::fromUtf8(f.at(9)).trimmed() : QString()}};
        entries.append(QsoLog::entryOf(r));
    }
    return entries;
}

bool write(const QString& path, const QList<QsoEntry>& entries)
{
    return writeLines(path, entries, QIODevice::WriteOnly | QIODevice::Truncate);
}

bool append(const QString& path, const QList<QsoEntry>& entries)
{
    return writeLines(path, entries, QIODevice::WriteOnly | QIODevice::Append);
}

void remove(const QString& path)
{
    QMutexLocker lock(&knownMutex());
    QFile::remove(path);
}

bool sameContact(const QsoEntry& a, const QsoEntry& b)
{
    if (a.call != b.call || a.band != b.band || QsoLog::modeGroup(a.mode) != QsoLog::modeGroup(b.mode)) {
        return false;
    }
    const qint64 ma = minuteOf(a);
    const qint64 mb = minuteOf(b);
    return ma >= 0 && mb >= 0 && std::abs(ma - mb) <= 15;
}

} // namespace KnownLog

} // namespace AetherSDR::mobile
