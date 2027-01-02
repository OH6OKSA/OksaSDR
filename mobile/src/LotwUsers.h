#pragma once

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QString>

#include <memory>

namespace AetherSDR::mobile {

// ARRL's list of the calls that upload to LoTW, each with its last upload
// (issue 50): CALL,YYYY-MM-DD,HH:MM:SS, sorted by call, about 240 000 rows.
// Kept as the file's own bytes and searched there: 6.4 MB, where a table of
// strings would take several times that. Never changed once read.
class LotwUsers {
public:
    // Whether a station's contacts are likely to be confirmed by LoTW.
    enum class Upload { Recent, Old, None, Home };
    struct Answer {
        Upload upload{Upload::None};
        QDate last;     // the very call's last upload, null when it has none
        QString home;   // Home: the call within it that uploads
    };

    // The list in a download's body. Null with a problem in words (for the
    // log) when it is not whole or not the list: a wrong one would mark
    // stations that do upload. atLeast is the fewest rows to accept.
    // lastModified is the server's; without one the newest upload in the list
    // is its date, those after tomorrow left out: one wrong row must not date it.
    static std::shared_ptr<const LotwUsers> read(const QByteArray& csv, const QDateTime& lastModified, qsizetype atLeast,
                                                 QString* problem = nullptr, int* skipped = nullptr,
                                                 const QDateTime& now = QDateTime::currentDateTimeUtc());
    // The same as kept on this device: one line with the list's date before
    // it, so that the two cannot come apart.
    static std::shared_ptr<const LotwUsers> readFile(const QByteArray& file, QString* problem = nullptr);
    QByteArray fileContent() const;

    // The fewest rows a new list must have, beside the one held.
    static qsizetype fewestRows(const LotwUsers* held, const QDateTime& now);

    qsizetype rows() const { return m_rows; }
    qsizetype bytes() const { return m_csv.size(); }
    QDateTime made() const { return m_made; }
    // The server's own date, to ask with; not valid when it gave none.
    QDateTime lastModified() const { return m_fromServer ? m_made : QDateTime(); }
    // At most 30 days old: an older one says too little.
    bool fresh(const QDateTime& now) const;

    // This very call's last upload; null when it is not in the list.
    QDate lastUpload(const QString& call) const;
    // Old: more than days before the list's own date, not today's.
    Answer judge(const QString& call, int days) const;
    // The call within a compound one (LA/SM0ABC/P: SM0ABC); empty when there
    // is none or it is not certain which.
    static QString homeCall(const QString& call);

private:
    LotwUsers() = default;
    QByteArray m_csv;
    qsizetype m_rows{0};
    QDateTime m_made;
    bool m_fromServer{false};
};

// When ARRL's server is asked next. Kept in the settings, so that a restart
// neither asks sooner nor forgets how many times it failed.
struct LotwListTry {
    enum Outcome {
        Never,
        Saved,       // a new list, kept on this device
        Unsaved,     // a new list that could not be written
        Unchanged,   // 304
        NoAnswer,    // nothing reached
        Fault,       // the server's error, a broken transfer or a short page
        Refused,     // a whole answer of no use: another one now costs as much
        NotNewer,    // the list held already, sent whole
        Interrupted  // turned off or closed in the middle; the number is saved: add at the end
    };
    Outcome outcome{Never};
    int failures{0};      // in a row
    qint64 lastMs{0};
    qint64 nextMs{0};

    // This try after one more with that outcome. madeMs: the new list's date.
    // spreadMs: this device's own share (kSpreadMinMs to kSpreadMaxMs), so
    // that they do not all ask at once.
    LotwListTry after(Outcome now, qint64 nowMs, qint64 madeMs, qint64 spreadMs) const;
    // haveList: one is in memory. Without one after a kept one the file has
    // been cleared by the system: asked again after a day.
    qint64 dueMs(bool haveList) const;
    // A little early will do: it is looked at once an hour, and an hour after
    // the last try must not become two.
    bool due(qint64 nowMs, bool haveList) const;

    static constexpr qint64 kHourMs = 60LL * 60 * 1000;
    static constexpr qint64 kDayMs = 24 * kHourMs;
    static constexpr qint64 kEarlyMs = 5LL * 60 * 1000;
    static constexpr qint64 kSpreadMinMs = 6 * kHourMs;
    static constexpr qint64 kSpreadMaxMs = 72 * kHourMs;
};

} // namespace AetherSDR::mobile
