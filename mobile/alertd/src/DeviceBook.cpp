#include "DeviceBook.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

#include <algorithm>

namespace AetherSDR::alertd {

namespace {
constexpr int kRulesMax = 50;
constexpr int kEntriesMax = 400;       // calls, countries or bands in one rule
constexpr int kTextMax = 32;           // one call, country, band or mode
constexpr int kCountriesMax = 500;
constexpr int kParksMax = 60000;

bool shortStrings(const QJsonValue& v)
{
    if (v.isUndefined()) {
        return true;
    }
    if (!v.isArray() || v.toArray().size() > kEntriesMax) {
        return false;
    }
    for (const QJsonValue& s : v.toArray()) {
        if (!s.isString() || s.toString().size() > kTextMax) {
            return false;
        }
    }
    return true;
}

bool tokenFits(const QString& platform, const QString& token)
{
    static const QRegularExpression apple(QStringLiteral("\\A[0-9a-f]{64,200}\\z"));
    static const QRegularExpression google(QStringLiteral("\\A[A-Za-z0-9_:.\\-]{100,400}\\z"));
    return platform == QLatin1String("apple") ? apple.match(token).hasMatch()
         : platform == QLatin1String("google") && google.match(token).hasMatch();
}
} // namespace

int Device::needed(const QString& country, const QString& band) const
{
    if (country.isEmpty()) {
        return 0;
    }
    const auto it = worked.constFind(country);
    if (it == worked.constEnd()) {
        return 2;
    }
    return it->contains(band) ? 0 : 1;
}

bool readWishes(const QJsonObject& json, Device* d, QString* why)
{
    const auto fail = [why](const char* what) {
        if (why) {
            *why = QString::fromLatin1(what);
        }
        return false;
    };
    const QJsonValue rules = json.value(QStringLiteral("rules"));
    if (!rules.isArray() || rules.toArray().size() > kRulesMax) {
        return fail("rules");
    }
    for (const QJsonValue& r : rules.toArray()) {
        const QJsonObject o = r.toObject();
        if (!r.isObject() || !shortStrings(o.value(QStringLiteral("calls"))) || !shortStrings(o.value(QStringLiteral("countries")))
            || !shortStrings(o.value(QStringLiteral("places")))
            || !shortStrings(o.value(QStringLiteral("bands"))) || !shortStrings(o.value(QStringLiteral("modes")))
            || o.value(QStringLiteral("id")).toString().size() > 64) {
            return fail("rules");
        }
    }
    d->rules = mobile::spotRulesFromJson(rules.toArray());

    const QJsonObject quiet = json.value(QStringLiteral("quiet")).toObject();
    d->quiet.on = quiet.value(QStringLiteral("on")).toBool(false);
    d->quiet.fromMinute = quiet.value(QStringLiteral("from")).toInt(d->quiet.fromMinute);
    d->quiet.toMinute = quiet.value(QStringLiteral("to")).toInt(d->quiet.toMinute);
    if (d->quiet.fromMinute < 0 || d->quiet.fromMinute >= 1440 || d->quiet.toMinute < 0 || d->quiet.toMinute >= 1440) {
        return fail("quiet");
    }
    // At most a day on: a device's wrong clock must not silence it for good.
    d->mutedUntilMs = std::clamp<qint64>(json.value(QStringLiteral("mutedUntil")).toInteger(0) * 1000, 0,
                                         QDateTime::currentMSecsSinceEpoch() + 24 * 3600 * 1000LL);
    // The zone by its name, so that summer time is kept without the device;
    // the offset for a name this machine does not know.
    const QByteArray zone = json.value(QStringLiteral("zone")).toString().left(64).toLatin1();
    const int offset = json.value(QStringLiteral("offset")).toInt(0);
    if (!zone.isEmpty() && QTimeZone::isTimeZoneIdAvailable(zone)) {
        d->zone = QTimeZone(zone);
    } else if (offset >= -14 * 3600 && offset <= 14 * 3600) {
        d->zone = QTimeZone::fromSecondsAheadOfUtc(offset);
    }

    const QJsonObject place = json.value(QStringLiteral("place")).toObject();
    d->ownCountry = place.value(QStringLiteral("country")).toString().left(kTextMax);
    d->ownContinent = place.value(QStringLiteral("continent")).toString().left(2);

    const QJsonObject worked = json.value(QStringLiteral("worked")).toObject();
    if (worked.size() > kCountriesMax) {
        return fail("worked");
    }
    for (auto it = worked.begin(); it != worked.end(); ++it) {
        if (it.key().size() > kTextMax || !shortStrings(it.value())) {
            return fail("worked");
        }
        QSet<QString> bands;
        for (const QJsonValue& b : it.value().toArray()) {
            bands.insert(b.toString().toLower());
        }
        d->worked.insert(it.key(), bands);
    }

    // Four bytes a park, all of them as one Base64 text.
    const QByteArray parks = QByteArray::fromBase64(json.value(QStringLiteral("parks")).toString().toLatin1());
    if (parks.size() % 4 != 0 || parks.size() / 4 > kParksMax) {
        return fail("parks");
    }
    d->parks.reserve(parks.size() / 4);
    for (qsizetype i = 0; i < parks.size(); i += 4) {
        d->parks.insert(quint32(quint8(parks[i])) << 24 | quint32(quint8(parks[i + 1])) << 16
                       | quint32(quint8(parks[i + 2])) << 8 | quint8(parks[i + 3]));
    }
    return true;
}

std::optional<Device> readDevice(const QString& id, const QJsonObject& json, QString* why)
{
    const auto fail = [why](const char* what) -> std::optional<Device> {
        if (why) {
            *why = QString::fromLatin1(what);
        }
        return std::nullopt;
    };
    Device d;
    d.id = QUuid::fromString(id).toString(QUuid::WithoutBraces);
    if (d.id != id || QUuid::fromString(id).isNull()) {
        return fail("id");
    }
    d.platform = json.value(QStringLiteral("platform")).toString();
    d.token = json.value(QStringLiteral("token")).toString();
    if (!tokenFits(d.platform, d.token)) {
        return fail("token");
    }
    if (!readWishes(json, &d, why)) {
        return std::nullopt;
    }
    return d;
}

QJsonObject deviceToJson(const Device& d)
{
    QJsonObject worked;
    for (auto it = d.worked.begin(); it != d.worked.end(); ++it) {
        worked.insert(it.key(), QJsonArray::fromStringList(QStringList(it->begin(), it->end())));
    }
    QByteArray parks;
    parks.reserve(d.parks.size() * 4);
    for (const quint32 p : d.parks) {
        parks.append(char(p >> 24)).append(char(p >> 16)).append(char(p >> 8)).append(char(p));
    }
    const bool named = !d.zone.id().startsWith("UTC");
    return {{QStringLiteral("platform"), d.platform},
            {QStringLiteral("token"), d.token},
            {QStringLiteral("rules"), mobile::spotRulesToJson(d.rules)},
            {QStringLiteral("quiet"), QJsonObject{{QStringLiteral("on"), d.quiet.on},
                                                  {QStringLiteral("from"), d.quiet.fromMinute},
                                                  {QStringLiteral("to"), d.quiet.toMinute}}},
            {QStringLiteral("mutedUntil"), d.mutedUntilMs / 1000},
            {QStringLiteral("zone"), named ? QString::fromLatin1(d.zone.id()) : QString()},
            {QStringLiteral("offset"), d.zone.offsetFromUtc(QDateTime::currentDateTimeUtc())},
            {QStringLiteral("place"), QJsonObject{{QStringLiteral("country"), d.ownCountry},
                                                  {QStringLiteral("continent"), d.ownContinent}}},
            {QStringLiteral("worked"), worked},
            {QStringLiteral("parks"), QString::fromLatin1(parks.toBase64())}};
}

DeviceBook::DeviceBook(const QString& folder)
    : m_folder(folder)
{
    QDir().mkpath(folder);
    QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
}

QString DeviceBook::pathOf(const QString& id) const
{
    return m_folder + QLatin1Char('/') + id + QStringLiteral(".json");
}

int DeviceBook::load()
{
    int bad = 0;
    const QStringList files = QDir(m_folder).entryList({QStringLiteral("*.json")}, QDir::Files);
    for (const QString& name : files) {
        QFile f(m_folder + QLatin1Char('/') + name);
        const QJsonObject o = f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
        std::optional<Device> d = readDevice(name.chopped(5), o, nullptr);
        if (!d) {
            ++bad;
            continue;
        }
        d->secretHash = QByteArray::fromHex(o.value(QStringLiteral("secretHash")).toString().toLatin1());
        d->contactMs = qint64(o.value(QStringLiteral("contactMs")).toDouble());
        m_idByToken.insert(d->token, d->id);
        m_devices.insert(d->id, *d);
    }
    return bad;
}

const Device* DeviceBook::find(const QString& id) const
{
    const auto it = m_devices.constFind(id);
    return it == m_devices.constEnd() ? nullptr : &*it;
}

bool DeviceBook::put(const Device& d)
{
    QJsonObject o = deviceToJson(d);
    o.insert(QStringLiteral("secretHash"), QString::fromLatin1(d.secretHash.toHex()));
    o.insert(QStringLiteral("contactMs"), double(d.contactMs));
    QSaveFile f(pathOf(d.id));
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        || f.write(QJsonDocument(o).toJson(QJsonDocument::Compact)) < 0 || !f.commit()) {
        return false;
    }
    const QString older = m_idByToken.value(d.token);
    if (!older.isEmpty() && older != d.id) {
        remove(older);
    }
    if (const Device* was = find(d.id); was && was->token != d.token) {
        m_idByToken.remove(was->token);
    }
    m_idByToken.insert(d.token, d.id);
    m_devices.insert(d.id, d);
    return true;
}

bool DeviceBook::remove(const QString& id)
{
    const auto it = m_devices.constFind(id);
    if (it == m_devices.constEnd()) {
        return false;
    }
    if (m_idByToken.value(it->token) == id) {
        m_idByToken.remove(it->token);
    }
    m_devices.erase(it);
    return QFile::remove(pathOf(id));
}

int DeviceBook::removeOlderThan(qint64 ms)
{
    QStringList old;
    for (const Device& d : std::as_const(m_devices)) {
        if (d.contactMs < ms) {
            old << d.id;
        }
    }
    for (const QString& id : std::as_const(old)) {
        remove(id);
    }
    return int(old.size());
}

} // namespace AetherSDR::alertd
