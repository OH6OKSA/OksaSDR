// ARRL's list of LoTW users (issue 50), without a network or a window.
// Run: mobile/tests/run.sh, or this program with a list's file to read it.
#include "../src/LotwUsers.h"

#include <QFile>
#include <QTimeZone>

#include <cstdio>

using namespace AetherSDR::mobile;
using U = LotwUsers::Upload;
using T = LotwListTry;

namespace {
int failed = 0;
int run = 0;

void check(bool ok, const char* what)
{
    ++run;
    if (!ok) {
        ++failed;
        std::printf("FAIL %s\n", what);
    }
}

QByteArray row(const char* call, const char* date) { return QByteArray(call) + ',' + date + ",10:00:00\n"; }
QDateTime utc(int y, int m, int d) { return QDateTime(QDate(y, m, d), QTime(4, 2, 39), QTimeZone::UTC); }

// A long list, sorted: AA000000 and on.
QByteArray many(int n)
{
    QByteArray out;
    for (int i = 0; i < n; ++i) {
        out += "AA" + QByteArray::number(i).rightJustified(6, '0') + ",2026-12-20,10:00:00\n";
    }
    return out;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc > 1) {
        QFile f(QString::fromLocal8Bit(argv[1]));
        QString problem;
        const auto list = f.open(QIODevice::ReadOnly) ? LotwUsers::read(f.readAll(), {}, 50000, &problem) : nullptr;
        if (!list) {
            std::printf("not read: %s\n", qPrintable(problem));
            return 1;
        }
        // Each row found again, as the file has it.
        f.seek(0);
        qsizetype good = 0;
        while (!f.atEnd()) {
            const QList<QByteArray> p = f.readLine().split(',');
            good += list->lastUpload(QString::fromLatin1(p.at(0))) == QDate::fromString(QString::fromLatin1(p.at(1)), Qt::ISODate);
        }
        std::printf("%lld rows, %lld found again, newest %s\n", qlonglong(list->rows()), qlonglong(good),
                    qPrintable(list->made().toString(Qt::ISODate)));
        return good == list->rows() ? 0 : 1;
    }

    const QDateTime made = utc(2026, 12, 27);
    const QByteArray small = row("3Y0J", "2026-12-01") + row("G4QCD", "2024-03-02") + row("SM0AB", "2026-12-26")
        + row("SM0ABC", "2025-12-27") + row("SM0ABC/P", "2020-01-01") + row("SM0ABCD", "2025-12-26") + row("ZL9A", "2026-12-20");
    const auto list = LotwUsers::read(small, made, 1);
    check(list && list->rows() == 7 && list->made() == made && list->lastModified() == made, "a good list");
    if (!list) {
        return 1;
    }
    // The look-up.
    check(list->lastUpload(QStringLiteral("3Y0J")) == QDate(2026, 12, 1), "the first call");
    check(list->lastUpload(QStringLiteral("ZL9A")) == QDate(2026, 12, 20), "the last call");
    check(list->lastUpload(QStringLiteral("SM0AB")) == QDate(2026, 12, 26), "a call that begins another one");
    check(list->lastUpload(QStringLiteral("SM0ABC")) == QDate(2025, 12, 27), "a call between longer ones");
    check(list->lastUpload(QStringLiteral("SM0ABC/P")) == QDate(2020, 1, 1), "a call with /P is its own");
    check(list->lastUpload(QStringLiteral("sm0abc-#")) == QDate(2025, 12, 27), "a skimmer's -#");
    check(!list->lastUpload(QStringLiteral("SM0A")).isValid() && !list->lastUpload(QStringLiteral("A")).isValid()
              && !list->lastUpload(QStringLiteral("ZZ9")).isValid() && !list->lastUpload(QString()).isValid(), "calls not listed");
    // What it means.
    const auto is = [&list](const char* call, int days) { return list->judge(QString::fromLatin1(call), days).upload; };
    check(is("SM0ABC", 365) == U::Recent, "365 days before the list is within a year");
    check(is("SM0ABCD", 365) == U::Old, "366 days is not");
    check(is("3Y0J", 90) == U::Recent && is("G4QCD", 730) == U::Old && is("K1XX", 730) == U::None, "recent, old, none");
    check(is("SM0AB/P", 365) == U::Home && list->judge(QStringLiteral("SM0AB/P"), 365).home == QLatin1String("SM0AB"), "only the home call");
    const auto old = list->judge(QStringLiteral("SM0ABC/P"), 365);
    check(old.upload == U::Home && old.last == QDate(2020, 1, 1), "an old /P with a recent home call");
    check(is("SM0ABC/P", 180) == U::Old && is("LA/G4QCD", 180) == U::None, "no home call that uploads");
    // The call within a compound one.
    const auto home = [](const char* call) { return LotwUsers::homeCall(QString::fromLatin1(call)); };
    check(home("SM0ABC/P") == QLatin1String("SM0ABC") && home("LA/SM0ABC") == QLatin1String("SM0ABC")
              && home("LA/SM0ABC/P") == QLatin1String("SM0ABC"), "prefix and ending");
    check(home("K5KLA/MOBILE") == QLatin1String("K5KLA") && home("AI9Q/GFALLS") == QLatin1String("AI9Q")
              && home("4X3000/4X1BD") == QLatin1String("4X1BD"), "a part longer than the call");
    check(home("SM0ABC").isEmpty() && home("CE0Y/N6NO").isEmpty() && home("W1AB/K2CD").isEmpty(), "none, or not certain which");
    // Lists not to take.
    QString why;
    check(!LotwUsers::read(small.chopped(1), made, 1, &why) && !why.isEmpty(), "cut within a row");
    check(!LotwUsers::read(QByteArrayLiteral("<html>\n<body>Down</body>\n</html>\n"), made, 1), "a page");
    check(!LotwUsers::read(QByteArray(), made, 1) && !LotwUsers::read(small, made, 8), "empty, too few");
    int skipped = 0;
    QByteArray odd;
    for (int i = 0; i < 10; ++i) {
        odd += i % 2 ? "sm0xyz,2026-12-01,10:00:00\n" : "SM0XYZ,2026-13-01,10:00:00\n";
    }
    const auto ten = LotwUsers::read(small + odd, made, 1, nullptr, &skipped);
    check(ten && ten->rows() == 7 && skipped == 10 && ten->bytes() == small.size(), "ten odd rows are left out");
    check(!LotwUsers::read(small + odd + "\n", made, 1), "eleven are too many");
    for (const char* bad : {"/SM0A,2026-12-01,10:00:00\n", "SM0A/,2026-12-01,10:00:00\n", "SM//A,2026-12-01,10:00:00\n",
                            ",2026-12-01,10:00:00\n", "SM0A,2026-12-01\n", "SM0A,2026-12-01,10:00:00,1\n", "SM0A,2026-12-01,10:00:00\r\n"}) {
        LotwUsers::read(small + bad, made, 1, nullptr, &skipped);
        check(skipped == 1, bad);
    }
    const auto mixed = LotwUsers::read(row("ZL9A", "2026-12-20") + row("G4QCD", "2024-03-02") + row("3Y0J", "2026-12-01") + row("3Y0J", "2026-12-05"), made, 1);
    check(mixed && mixed->lastUpload(QStringLiteral("3Y0J")) == QDate(2026, 12, 5)
              && mixed->lastUpload(QStringLiteral("ZL9A")).isValid(), "not sorted, and a call twice: the newest");
    // Its date.
    const auto dateless = LotwUsers::read(small, {}, 1);
    check(dateless && dateless->made().date() == QDate(2026, 12, 26) && !dateless->lastModified().isValid(), "no date from the server");
    check(list->fresh(made.addDays(30)) && !list->fresh(made.addDays(30).addSecs(1)) && list->fresh(made.addDays(-3)), "30 days, and a clock behind");
    const QByteArray wrongYear = small + row("ZZ9ZZ", "2062-01-01");
    const auto guarded = LotwUsers::read(wrongYear, {}, 1, nullptr, nullptr, made);
    check(guarded && guarded->rows() == 8 && guarded->made().date() == QDate(2026, 12, 26), "one row years ahead does not date the list");
    const auto clockBehind = LotwUsers::read(small, {}, 1, nullptr, nullptr, utc(2001, 1, 1));
    check(clockBehind && clockBehind->made().date() == QDate(2026, 12, 26), "a clock years behind");
    // Kept on the device.
    const auto big = LotwUsers::read(many(60000), made, 50000);
    const auto again = big ? LotwUsers::readFile(big->fileContent()) : nullptr;
    check(again && again->rows() == 60000 && again->lastModified() == made && again->fileContent() == big->fileContent(), "written and read again");
    const auto bigDateless = LotwUsers::read(many(60000), {}, 50000);
    const auto againDateless = LotwUsers::readFile(bigDateless->fileContent());
    check(againDateless && !againDateless->lastModified().isValid(), "still no date from the server");
    check(!LotwUsers::readFile(many(60000)) && !LotwUsers::readFile("#modified x\n" + many(60000)) && !LotwUsers::readFile({})
              && !LotwUsers::readFile(big->fileContent().chopped(9)), "a damaged file");
    check(LotwUsers::fewestRows(nullptr, made) == 50000 && LotwUsers::fewestRows(big.get(), made) == 54000
              && LotwUsers::fewestRows(big.get(), made.addDays(31)) == 50000, "a much shorter list only after 30 days");

    // When it is asked for.
    const qint64 now = made.addDays(3).toMSecsSinceEpoch(), hour = T::kHourMs, day = T::kDayMs, spread = T::kSpreadMinMs;
    const qint64 madeMs = made.toMSecsSinceEpoch();
    const T never;
    check(never.due(now, false) && never.due(now, true), "never asked: now");
    const T saved = never.after(T::Saved, now, madeMs, spread);
    check(saved.nextMs == madeMs + 7 * day + spread && !saved.due(saved.nextMs - T::kEarlyMs - 1, true) && saved.due(saved.nextMs, true), "a new list: a week after it was made");
    check(never.after(T::Saved, now, madeMs - 20 * day, spread).nextMs == now + day, "a late list: a day at least");
    check(!saved.due(now + day - hour, false) && saved.due(now + day, false), "cleared by the system: after a day");
    const T unsaved = never.after(T::Unsaved, now, madeMs, spread);
    check(!unsaved.due(now + 2 * day, false) && unsaved.due(unsaved.nextMs, false), "not written: not each day");
    check(saved.after(T::Unchanged, now, 0, spread).nextMs == now + day, "unchanged: a day");
    T t = never;
    for (int i = 1; i <= 4; ++i) {
        t = t.after(T::NoAnswer, now, 0, spread);
        check(t.nextMs == now + (i < 3 ? hour : day), "no answer: hours, then days");
    }
    check(t.after(T::Unchanged, now, 0, spread).failures == 0, "an answer clears the count");
    // Looked at each hour from the start, asked 8 s after it, no answer.
    const T late = never.after(T::NoAnswer, now + 8000, 0, spread);
    check(!late.due(now + hour / 2, false) && late.due(now + hour, false), "the hourly look an hour later is not too early");
    t = never.after(T::Interrupted, now, 0, spread);
    check(t.nextMs == now + hour && t.after(T::Interrupted, now, 0, spread).nextMs == now + day, "interrupted: as a fault");
    check(never.after(T::NotNewer, now, 0, spread).nextMs == now + 7 * day + spread, "the same list sent whole: a week");
    t = never.after(T::Fault, now, 0, spread);
    check(t.nextMs == now + hour && t.after(T::Fault, now, 0, spread).nextMs == now + day, "a fault: an hour, then days");
    const T refused = never.after(T::Refused, now, 0, spread);
    check(refused.nextMs == now + 7 * day + spread && !refused.due(now + 2 * day, false), "refused: a week, also without a list");
    check(saved.due(now - 20 * day, true), "the clock was wrong");

    std::printf("lotw_users_test: %d checks, %d failed\n", run, failed);
    return failed ? 1 : 0;
}
