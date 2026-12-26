#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QVariantMap>

#include <functional>

namespace AetherSDR::mobile {

// The app's own QSO log: one ADIF file (oksasdr-log.adi), appended to as
// contacts are logged, read back at start. Where it lives is the caller's
// choice (defaultPath(): a Documents folder the operator can reach), and a
// mirror copy can be kept somewhere else (Android's shared Documents).
// Each record is a map of ADIF field names (upper case) to values, e.g.
// CALL, QSO_DATE, TIME_ON, FREQ, BAND, MODE, SUBMODE, RST_SENT, RST_RCVD,
// TX_PWR, NAME, QTH, GRIDSQUARE, COUNTRY, CONT, CQZ, STATION_CALLSIGN,
// MY_GRIDSQUARE, COMMENT, SIG, SIG_INFO, MY_SIG, MY_SIG_INFO.
// One contact as the app keeps it in memory: what worked-before, dupes and
// the import's duplicate check need. The full record stays in the file (a
// map per contact took about 2.7 kB: a 100 000-contact logbook would have
// taken 270 MB). Band and mode strings are shared between entries.
struct QsoEntry {
    QString call;     // upper case
    QString band;     // lower case ADIF band ("20m")
    QString mode;     // upper case ADIF MODE
    QString submode;  // upper case ADIF SUBMODE
    quint32 date{0};  // QSO_DATE as yyyymmdd
    quint16 time{0};  // TIME_ON as hhmm
    quint8 cqz{0};
    // The parks of the other station (roadmap 274): POTA / WWFF references,
    // comma-separated, from SIG / SIG_INFO, POTA_REF or WWFF_REF.
    QString parks;
    // Roadmap 5 (Ranjith VU2OY): confirmed by LoTW or a QSL card
    // (LOTW_QSL_RCVD / QSL_RCVD Y or V), the needed DXCC's own measure.
    bool confirmed{false};
    // Roadmap 320 (Ranjith VU2OY: LoTW said 268 DXCC, the app 263): the
    // other station's DXCC entity as the source itself gives it (ADIF DXCC:
    // LoTW's from the confirming station's certificate, a logbook's own), 0
    // when it gives none; the callsign's entity is used then.
    quint16 dxcc{0};
};

class QsoLog {
public:
    // With load false the file is read later (read() in a worker, then
    // adopt()), so a big logbook does not hold the start.
    explicit QsoLog(QString path = QString(), bool load = true);

    // The log in a Documents folder the operator sees in the system's file
    // app: iOS (and the iPad app on a Mac) the app's own Documents, shown
    // in Files under On My iPhone / iPad › OksaSDR; Android the app's data
    // folder (its shared Documents copy is the mirror); desktops
    // Documents/OksaSDR. An older log in the app's data folder moves there.
    static QString defaultPath();
    // Android: Documents/OksaSDR/oksasdr-log.adi in the shared storage, kept
    // as a copy of the log; empty elsewhere.
    static QString defaultMirrorPath();

    // A copy of the whole file written here after every change (empty: none).
    void setMirrorPath(const QString& path);
    QString mirrorPath() const { return m_mirrorPath; }
    bool mirrorOk() const { return m_mirrorOk; }
    QString path() const { return m_path; }

    // What a read of the file brings: every contact's entry and the newest
    // full records (for the Log tab's list).
    struct Loaded {
        QList<QsoEntry> entries;
        QList<QVariantMap> recent;
    };
    // Reads the file at path, from any thread.
    static Loaded read(const QString& path);
    // Puts a read in the log, before the contacts appended meanwhile.
    void adopt(Loaded loaded);
    bool isLoaded() const { return m_loaded; }

    const QList<QsoEntry>& entries() const { return m_entries; }
    qsizetype count() const { return m_entries.size(); }
    // The newest full records, oldest first (at most kRecent).
    const QList<QVariantMap>& recent() const { return m_recent; }
    static constexpr qsizetype kRecent = 50;

    // Appends one record to the file (writing the header first for a new
    // file) and to the log; false when the file cannot be written.
    bool append(const QVariantMap& record);
    // A logged contact edited or deleted (roadmap 78): the newest record
    // whose CALL, QSO_DATE, TIME_ON, BAND, MODE and FREQ equal match's is
    // replaced by replacement, or removed when replacement is empty. The
    // file is written anew in one safe write, every other record as it
    // was, then copied to the mirror; from any thread (roadmap 130: with
    // the read back that followed, a 17937-contact log held the GUI thread
    // for 3.5 s). False when no record matches or the file cannot be
    // written.
    static bool replaceInFile(const QString& path, const QString& mirror, const QVariantMap& match,
                              const QVariantMap& replacement, bool* mirrorOk);
    // The same change in the log in memory, once replaceInFile is done:
    // the newest entry and recent record that are the contact.
    void applyReplace(const QVariantMap& match, const QVariantMap& replacement, bool mirrorOk);
    // The same on ADIF bytes, for another file (the shared ADIF file,
    // roadmap 123: loose = the time by hours and minutes, no frequency).
    static bool replaceInAdif(const QByteArray& data, const QVariantMap& match, const QVariantMap& replacement,
                              bool loose, QByteArray* result);
    bool appendAll(const QList<QVariantMap>& records);
    // The file part, from any thread (one writer at a time): appends ADIF
    // text (records, each ending in <EOR>) to the file at path and copies
    // it to mirror (empty: none). An import writes in a worker, then
    // addWritten() puts the entries in the log on the log's thread.
    static bool writeText(const QString& path, const QString& mirror, const QString& adif, bool* mirrorOk = nullptr);
    // A fresh log (roadmap 244): the file at path moved to archive (empty:
    // removed), or the file in swapIn moved to path in its place; then path
    // holds the ADIF header (or swapIn's contacts) and is copied to mirror.
    // Under the file lock, from any thread.
    static bool startFile(const QString& path, const QString& mirror, const QString& archive,
                          const QString& swapIn = QString());
    void addWritten(const QList<QsoEntry>& entries, const QList<QVariantMap>& newest, bool mirrorOk);

    // Contacts with this call; and with it on this band and mode group
    // (CW, PHONE, DATA), a dupe in the usual sense.
    int workedCount(const QString& call) const;
    bool isDupe(const QString& call, const QString& band, const QString& mode) const;

    // The entry of a record; the import's "same contact" key (call, date,
    // start minute, band, mode).
    static QsoEntry entryOf(const QVariantMap& record);
    static QString dedupeKey(const QsoEntry& e);

    // ADIF text of one record ("<CALL:5>OH1AB ... <EOR>").
    static QString adifRecord(const QVariantMap& record);
    // Records of an ADIF text (header skipped); parseAdifEach hands them
    // over one at a time, so a big file is never all in memory as maps.
    static QList<QVariantMap> parseAdif(const QString& text);
    static void parseAdifEach(const QByteArray& utf8, const std::function<void(QVariantMap&&)>& each);
    // The ADIF band of a frequency in MHz ("20m", "70cm"), empty when none.
    static QString bandOf(double mhz);
    // ADIF MODE / SUBMODE of a radio mode (USB -> SSB/USB, DIGU -> DATA...).
    static QPair<QString, QString> adifMode(const QString& radioMode);
    static QString modeGroup(const QString& adifMode);
    // The name operators use for it: FT4, JS8, PSK31, FREEDV (ADIF submodes),
    // else the ADIF mode (SSB, CW, FT8, DATA).
    static QString shownMode(const QString& radioMode);

private:
    void writeMirror();
    void addEntries(const QList<QsoEntry>& entries, const QList<QVariantMap>& newest);

    QString m_path;
    QString m_mirrorPath;
    bool m_mirrorOk{false};
    bool m_loaded{false};
    QList<QsoEntry> m_entries;
    QList<QVariantMap> m_recent;
};

// Contacts read back from the operator's online logbook (Wavelog), kept
// apart from the app's own log: they count for worked-before, dupes, New
// call / DXCC and the FTx colours, but never go into the ADIF log nor out
// to the logbooks again. A compact file in the app's data folder, one
// contact a line: CALL, BAND, MODE, SUBMODE, QSO_DATE, TIME_ON, CQZ,
// separated by tabs.
namespace KnownLog {
QString defaultPath();  // Wavelog's
QString qrzPath();      // QRZ.com Logbook's
QString sharedPath();   // the shared ADIF file's, as last read
QString lotwPath();     // roadmap 5: the QSOs LoTW confirmed
// From any thread (one writer at a time).
QList<QsoEntry> read(const QString& path);
// Roadmap 329: a copy written before the DXCC column (roadmap 320, build 241)
// is read whole once again, so each QSO gets its source's entity.
bool lacksDxcc(const QString& path);
bool write(const QString& path, const QList<QsoEntry>& entries);  // the whole list
bool append(const QString& path, const QList<QsoEntry>& entries);
void remove(const QString& path);
// Wavelog's own duplicate rule: the same call, band and mode (group here:
// the app logs USB as SSB / USB, a desktop logger may log USB) within 15
// minutes of each other.
bool sameContact(const QsoEntry& a, const QsoEntry& b);
} // namespace KnownLog

} // namespace AetherSDR::mobile
