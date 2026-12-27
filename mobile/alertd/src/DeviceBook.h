// The devices that asked OksaSDR Alert to call them: where a push goes and
// by which rules. One small file per device, so that turning Alert off
// removes everything that was kept of it. No name, callsign or address is
// asked for or kept.
#pragma once

#include "SpotRules.h"

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QTimeZone>

#include <optional>

namespace AetherSDR::alertd {

struct Device {
    QString id;                  // chosen by the device, a UUID
    QByteArray secretHash;       // SHA-256 of the secret only the device knows
    QString platform;            // "apple" or "google"
    QString token;               // the push address
    QList<mobile::SpotRule> rules;
    mobile::QuietHours quiet;
    QTimeZone zone{QTimeZone::UTC};
    QString ownCountry;          // cty.dat's primary prefix, "" not told
    QString ownContinent;
    QHash<QString, QSet<QString>> worked;   // primary prefix -> bands
    QSet<quint32> parks;         // parkMark() of the parks hunted
    qint64 contactMs{0};         // the device last wrote

    int needed(const QString& country, const QString& band) const;
};

// A park's reference as a short mark: the device does not have to tell which
// parks its owner has hunted, and the list stays small.
quint32 parkMark(const QString& reference);

// What a device sends, read strictly: an unknown shape is refused whole.
std::optional<Device> readDevice(const QString& id, const QJsonObject& json, QString* why);
QJsonObject deviceToJson(const Device& d);

class DeviceBook {
public:
    explicit DeviceBook(const QString& folder);

    // The devices on disk; what cannot be read is left alone and counted.
    int load();

    const QHash<QString, Device>& all() const { return m_devices; }
    const Device* find(const QString& id) const;

    // false when it could not be written. An older entry with the same push
    // address (the app installed again) goes: one alert, not two.
    bool put(const Device& d);
    bool remove(const QString& id);
    // Not heard of for so long: an app gone without a word.
    int removeOlderThan(qint64 ms);

private:
    QString pathOf(const QString& id) const;

    QString m_folder;
    QHash<QString, Device> m_devices;
    QHash<QString, QString> m_idByToken;
};

} // namespace AetherSDR::alertd
