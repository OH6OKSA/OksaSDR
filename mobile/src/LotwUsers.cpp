// ARRL's list of LoTW users (issue 50): what is in it and when it is asked
// for. Qt Core only, no network and no settings: mobile/tests/run.sh.
#include "LotwUsers.h"

#include <QByteArrayView>
#include <QList>
#include <QRegularExpression>
#include <QStringList>
#include <QTimeZone>

#include <algorithm>

namespace AetherSDR::mobile {

namespace {
// Far fewer than ever listed (239 591 on 2026-12-27, 82 634 of them with an
// upload within a year), far more than any error page.
constexpr qsizetype kFewestRows = 50000;
// A stray row or two does not cost everybody the list (2026-12-30).
constexpr int kMostSkipped = 10;
constexpr int kFreshDays = 30;
constexpr qsizetype kAfterCall = 20;   // ",YYYY-MM-DD,HH:MM:SS"
const QByteArray kServerDate = QByteArrayLiteral("#modified ");
const QByteArray kNewestDate = QByteArrayLiteral("#newest ");

bool digits(const char* p, int n)
{
    return std::all_of(p, p + n, [](char c) { return c >= '0' && c <= '9'; });
}

// The date in ",YYYY-MM-DD,HH:MM:SS"; null when it is not that.
QDate dateIn(const char* p)
{
    if (p[0] != ',' || !digits(p + 1, 4) || p[5] != '-' || !digits(p + 6, 2) || p[8] != '-' || !digits(p + 9, 2)
        || p[11] != ',' || !digits(p + 12, 2) || p[14] != ':' || !digits(p + 15, 2) || p[17] != ':' || !digits(p + 18, 2)) {
        return {};
    }
    const auto two = [p](int at) { return (p[at] - '0') * 10 + (p[at + 1] - '0'); };
    return QDate(two(1) * 100 + two(3), two(6), two(9));
}

QByteArrayView callOf(QByteArrayView row)
{
    return row.first(row.size() - kAfterCall);
}

bool goodRow(QByteArrayView row, QDate* date)
{
    if (row.size() <= kAfterCall) {
        return false;
    }
    const QByteArrayView call = callOf(row);
    bool slash = true;   // none first, none last, no two together
    for (const char c : call) {
        if (c == '/') {
            if (slash) {
                return false;
            }
            slash = true;
        } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
            slash = false;
        } else {
            return false;
        }
    }
    *date = dateIn(row.data() + call.size());
    return !slash && date->isValid();
}
} // namespace

std::shared_ptr<const LotwUsers> LotwUsers::read(const QByteArray& csv, const QDateTime& lastModified, qsizetype atLeast,
                                                 QString* problem, int* skipped, const QDateTime& now)
{
    const auto refuse = [problem](const QString& why) {
        if (problem) {
            *problem = why;
        }
        return std::shared_ptr<const LotwUsers>();
    };
    if (!csv.endsWith('\n')) {
        return refuse(QStringLiteral("it does not end with a whole row"));
    }
    int wrong = 0;
    bool sorted = true;
    QDate newest;       // not after tomorrow
    QDate newestOfAll;  // for a device whose clock is far behind
    const QDate tomorrow = now.toUTC().date().addDays(1);
    qsizetype rows = 0;
    QByteArrayView before;
    // The rows themselves only when they have to be put together anew.
    const auto each = [&csv](const auto& f) {
        for (qsizetype at = 0; at < csv.size();) {
            const qsizetype end = csv.indexOf('\n', at);
            if (!f(QByteArrayView(csv).sliced(at, end - at))) {
                return;
            }
            at = end + 1;
        }
    };
    each([&](QByteArrayView row) {
        QDate date;
        if (!goodRow(row, &date)) {
            return ++wrong <= kMostSkipped;
        }
        newestOfAll = newestOfAll.isValid() ? std::max(newestOfAll, date) : date;
        if (date <= tomorrow) {
            newest = newest.isValid() ? std::max(newest, date) : date;
        }
        sorted = sorted && (rows == 0 || before < row);
        before = row;
        ++rows;
        return true;
    });
    if (wrong > kMostSkipped) {
        return refuse(QStringLiteral("rows of another form than CALL,YYYY-MM-DD,HH:MM:SS"));
    }
    if (rows < std::max<qsizetype>(1, atLeast)) {
        return refuse(QStringLiteral("only %1 rows, at least %2 expected").arg(rows).arg(atLeast));
    }
    std::shared_ptr<LotwUsers> list(new LotwUsers);
    if (sorted && wrong == 0) {
        list->m_csv = csv;
    } else {
        // Sorted as it has come so far, but ARRL's page does not promise it.
        // The order of the rows is that of the calls: ',' is before '/' and
        // every letter and digit.
        QList<QByteArrayView> all;
        all.reserve(rows);
        each([&all](QByteArrayView row) {
            QDate date;
            if (goodRow(row, &date)) {
                all << row;
            }
            return true;
        });
        std::sort(all.begin(), all.end());
        list->m_csv.reserve(csv.size());
        for (const QByteArrayView row : std::as_const(all)) {
            list->m_csv.append(row).append('\n');
        }
    }
    list->m_rows = rows;
    list->m_fromServer = lastModified.isValid();
    list->m_made = list->m_fromServer ? lastModified.toUTC() : QDateTime(newest.isValid() ? newest : newestOfAll, QTime(0, 0), QTimeZone::UTC);
    if (skipped) {
        *skipped = wrong;
    }
    return list;
}

std::shared_ptr<const LotwUsers> LotwUsers::readFile(const QByteArray& file, QString* problem)
{
    const qsizetype end = file.indexOf('\n');
    const bool server = file.startsWith(kServerDate);
    if (end < 0 || !(server || file.startsWith(kNewestDate))) {
        if (problem) {
            *problem = QStringLiteral("no date in its first line");
        }
        return {};
    }
    const qsizetype from = server ? kServerDate.size() : kNewestDate.size();
    const QDateTime made = QDateTime::fromString(QString::fromLatin1(file.mid(from, end - from)), Qt::ISODate);
    if (!made.isValid()) {
        if (problem) {
            *problem = QStringLiteral("no date in its first line");
        }
        return {};
    }
    return read(file.mid(end + 1), server ? made : QDateTime(), kFewestRows, problem);
}

QByteArray LotwUsers::fileContent() const
{
    return (m_fromServer ? kServerDate : kNewestDate) + m_made.toString(Qt::ISODate).toLatin1() + '\n' + m_csv;
}

qsizetype LotwUsers::fewestRows(const LotwUsers* held, const QDateTime& now)
{
    // Much shorter than the last one: cut off. But not for ever, or a list
    // ARRL had cleared of old calls would never be taken.
    return held && held->fresh(now) ? std::max(kFewestRows, held->rows() / 10 * 9) : kFewestRows;
}

bool LotwUsers::fresh(const QDateTime& now) const
{
    return m_made.secsTo(now) <= qint64(kFreshDays) * 24 * 3600;
}

QDate LotwUsers::lastUpload(const QString& call) const
{
    const QByteArray wanted = call.section(QLatin1Char('-'), 0, 0).trimmed().toUpper().toLatin1();
    // The last row whose call is not after the wanted one.
    qsizetype low = 0;
    qsizetype high = m_csv.size();
    QDate found;
    while (low < high) {
        const qsizetype middle = low + (high - low) / 2;
        const qsizetype start = middle == 0 ? 0 : m_csv.lastIndexOf('\n', middle - 1) + 1;
        const qsizetype end = m_csv.indexOf('\n', middle);
        const QByteArrayView row = QByteArrayView(m_csv).sliced(start, end - start);
        const QByteArrayView here = callOf(row);
        if (wanted < here) {
            high = start;
        } else {
            if (here == wanted) {
                found = dateIn(here.data() + here.size());
            }
            low = end + 1;
        }
    }
    return found;
}

LotwUsers::Answer LotwUsers::judge(const QString& call, int days) const
{
    const auto recent = [this, days](const QDate& last) { return last.isValid() && last.daysTo(m_made.date()) <= days; };
    Answer a;
    a.last = lastUpload(call);
    if (recent(a.last)) {
        a.upload = Upload::Recent;
        return a;
    }
    a.upload = a.last.isValid() ? Upload::Old : Upload::None;
    // ARRL wants a certificate for each call used on the air, so SM0ABC does
    // not tell that SM0ABC/P is uploaded. But its owner knows how to.
    const QString home = homeCall(call);
    if (!home.isEmpty() && recent(lastUpload(home))) {
        a.upload = Upload::Home;
        a.home = home;
    }
    return a;
}

QString LotwUsers::homeCall(const QString& call)
{
    const QStringList parts = call.section(QLatin1Char('-'), 0, 0).trimmed().toUpper().split(QLatin1Char('/'));
    if (parts.size() < 2) {
        return {};
    }
    // As certainCountry() knows a whole call (MobileEngineSpotDxcc.cpp).
    static const QRegularExpression isCall(QStringLiteral("^(?:[A-Z]{1,2}|[A-Z][0-9]|[0-9][A-Z]{1,2})[0-9][A-Z0-9]*[A-Z]$"));
    QString best;
    bool alone = false;
    for (const QString& part : parts) {
        if (part.size() < best.size() || !isCall.match(part).hasMatch()) {
            continue;
        }
        alone = part.size() > best.size();
        best = part;
    }
    return alone ? best : QString();
}

LotwListTry LotwListTry::after(Outcome now, qint64 nowMs, qint64 madeMs, qint64 spreadMs) const
{
    LotwListTry t;
    t.outcome = now;
    t.lastMs = nowMs;
    t.failures = now == NoAnswer || now == Fault || now == Interrupted ? failures + 1 : 0;
    switch (now) {
    case Never:
        break;
    case Saved:
    case Unsaved:
        // ARRL makes a new one about once a week.
        t.nextMs = std::max(madeMs + 7 * kDayMs + spreadMs, nowMs + kDayMs);
        break;
    case Unchanged:
        t.nextMs = nowMs + kDayMs;
        break;
    case NoAnswer:
        t.nextMs = nowMs + (t.failures < 3 ? kHourMs : kDayMs);
        break;
    case Fault:
    case Interrupted:
        t.nextMs = nowMs + (t.failures < 2 ? kHourMs : kDayMs);
        break;
    case Refused:
    case NotNewer:
        t.nextMs = nowMs + 7 * kDayMs + spreadMs;
        break;
    }
    return t;
}

qint64 LotwListTry::dueMs(bool haveList) const
{
    const bool cleared = !haveList && (outcome == Saved || outcome == Unchanged);
    return cleared ? std::min(nextMs, lastMs + kDayMs) : nextMs;
}

bool LotwListTry::due(qint64 nowMs, bool haveList) const
{
    // Never asked, or the clock was wrong then.
    return outcome == Never || nextMs > nowMs + 14 * kDayMs || nowMs >= dueMs(haveList) - kEarlyMs;
}

} // namespace AetherSDR::mobile
