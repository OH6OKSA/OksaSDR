// Roadmap 425: a club station's drive limit, locked by an admin PIN (the
// user, 2026-12-15, on Kari Gustafsson SM0HRP's question in FlexRadio
// Enthusiasts: "How do you Flexradio club users avoid members unintentionally
// transmitting with more than ~15 W into the PGXL and burning suddenly 2+ kW
// into the antenna system?"; the answers there: the radio's own limits, all
// easy to override).
//
// Radio Setup › Amp keeps a limit in watts for each band (160-6 m) and one
// for the digital modes (DIGU, DIGL, RTTY), changed only after the admin
// PIN. While the limit is on and an amplifier is in Operate:
//  1. this app's RF power and tune power stay at or under the band's limit;
//  2. the radio's own Max power (transmit max_power_level) is set to it, so
//     the radio holds every client to it, and put back when the amplifier
//     leaves Operate, with the bands' RF and tune powers the radio lowered
//     to it (the values they had are kept in the settings, so a later
//     session puts them back if this one ended first);
//  3. as a guard, if the radio's Max power is raised over the limit by
//     another client, or the radio's forward power reads well over it while
//     transmitting, the amplifier goes to Standby and the reason is said.
// Nothing runs while the limit is off.

#include "MobileEngine.h"
#include "QsoLog.h"

#include "core/AppSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>
#include <QRandomGenerator>
#include <QTimer>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kOnKey = QStringLiteral("MobileDriveLimitOn");
const QString kPinKey = QStringLiteral("MobileDriveLimitPin");
const QString kLimitsKey = QStringLiteral("MobileDriveLimits");
const QString kRadioMaxKey = QStringLiteral("MobileDriveLimitRadioMax");
// Each band's RF and tune power before the limit: the radio lowers them to
// a lowered Max power and keeps them so (measured on the FLEX-6600M,
// 2026-12-18: 20 m's rfpower 100 stayed 10 after Max power went back).
const QString kBandPowerKey = QStringLiteral("MobileDriveLimitBandPower");
const QString kDigiKey = QStringLiteral("digi");
const QStringList kLimitBands = {QStringLiteral("160m"), QStringLiteral("80m"), QStringLiteral("60m"),
                                 QStringLiteral("40m"),  QStringLiteral("30m"), QStringLiteral("20m"),
                                 QStringLiteral("17m"),  QStringLiteral("15m"), QStringLiteral("12m"),
                                 QStringLiteral("10m"),  QStringLiteral("6m")};

// The defaults offered before an admin sets them: a typical drive for a
// legal-limit amplifier (Kari's ~15 W), less on the higher bands.
int defaultWatts(const QString& key)
{
    if (key == QLatin1String("12m") || key == QLatin1String("10m")) {
        return 12;
    }
    if (key == QLatin1String("6m") || key == kDigiKey) {
        return 10;
    }
    return 15;
}

QString pinHash(const QString& salt, const QString& pin)
{
    return QString::fromLatin1(
        QCryptographicHash::hash((salt + QLatin1Char(':') + pin).toUtf8(), QCryptographicHash::Sha256).toHex());
}

bool digitalMode(const QString& mode)
{
    return mode == QLatin1String("DIGU") || mode == QLatin1String("DIGL") || mode == QLatin1String("RTTY");
}
} // namespace

QVariantMap MobileEngine::driveLimitWatts() const
{
    const QJsonObject saved =
        QJsonDocument::fromJson(AppSettings::instance().value(kLimitsKey).toString().toUtf8()).object();
    QVariantMap limits;
    for (const QString& band : kLimitBands) {
        limits.insert(band, saved.contains(band) ? saved.value(band).toInt() : defaultWatts(band));
    }
    limits.insert(kDigiKey, saved.contains(kDigiKey) ? saved.value(kDigiKey).toInt() : defaultWatts(kDigiKey));
    return limits;
}

QVariantMap MobileEngine::driveLimit() const
{
    const AppSettings& s = AppSettings::instance();
    return {{QStringLiteral("on"), s.value(kOnKey, QStringLiteral("False")).toString() == QLatin1String("True")},
            {QStringLiteral("hasPin"), !s.value(kPinKey).toString().isEmpty()},
            {QStringLiteral("unlocked"), m_driveLimitUnlocked},
            {QStringLiteral("bands"), kLimitBands},
            {QStringLiteral("limits"), driveLimitWatts()},
            {QStringLiteral("active"), m_driveLimitApplied >= 0},
            {QStringLiteral("band"), m_driveLimitBand},
            {QStringLiteral("limitW"), m_driveLimitApplied >= 0 ? m_driveLimitW : 0},
            {QStringLiteral("maxW"), rfPowerIsPercent() ? 500 : 100},
            {QStringLiteral("note"), m_driveLimitNote}};
}

bool MobileEngine::driveLimitUnlock(const QString& pin)
{
    const QString stored = AppSettings::instance().value(kPinKey).toString();
    const QString salt = stored.section(QLatin1Char(':'), 0, 0);
    if (stored.isEmpty() || pinHash(salt, pin.trimmed()) != stored.section(QLatin1Char(':'), 1)) {
        qCInfo(lcMobile) << "drive limit: unlock refused (wrong PIN)";
        return false;
    }
    m_driveLimitUnlocked = true;
    qCInfo(lcMobile) << "drive limit: unlocked";
    emit driveLimitChanged();
    return true;
}

bool MobileEngine::driveLimitSetPin(const QString& pin)
{
    const QString p = pin.trimmed();
    const bool hasPin = !AppSettings::instance().value(kPinKey).toString().isEmpty();
    if ((hasPin && !m_driveLimitUnlocked) || p.size() < 4) {
        return false;
    }
    const QString salt = QString::number(QRandomGenerator::system()->generate64(), 16);
    AppSettings::instance().setValue(kPinKey, salt + QLatin1Char(':') + pinHash(salt, p));
    AppSettings::instance().save();
    m_driveLimitUnlocked = true;
    qCInfo(lcMobile) << "drive limit: admin PIN" << (hasPin ? "changed" : "set");
    emit driveLimitChanged();
    return true;
}

void MobileEngine::driveLimitLock()
{
    if (m_driveLimitUnlocked) {
        m_driveLimitUnlocked = false;
        qCInfo(lcMobile) << "drive limit: locked";
        emit driveLimitChanged();
    }
}

void MobileEngine::setDriveLimitOn(bool on)
{
    if (!m_driveLimitUnlocked || AppSettings::instance().value(kPinKey).toString().isEmpty()) {
        return;
    }
    AppSettings::instance().setValue(kOnKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "drive limit:" << (on ? "on" : "off");
    m_driveLimitNote.clear();
    emit driveLimitChanged();
    driveLimitCheck(QStringLiteral("turned ") + (on ? QStringLiteral("on") : QStringLiteral("off")));
}

void MobileEngine::setDriveLimitWatts(const QString& key, int watts)
{
    if (!m_driveLimitUnlocked || (key != kDigiKey && !kLimitBands.contains(key))) {
        return;
    }
    QJsonObject saved = QJsonDocument::fromJson(AppSettings::instance().value(kLimitsKey).toString().toUtf8()).object();
    saved.insert(key, std::clamp(watts, 1, rfPowerIsPercent() ? 500 : 100));
    AppSettings::instance().setValue(kLimitsKey, QString::fromUtf8(QJsonDocument(saved).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << QStringLiteral("drive limit: %1 = %2 W").arg(key).arg(saved.value(key).toInt());
    emit driveLimitChanged();
    driveLimitCheck(QStringLiteral("a limit changed"));
}

// Called on every change that can move the limit: the amplifier's Operate,
// the TX slice's band or mode, the radio's power settings, the connection.
void MobileEngine::driveLimitCheck(const QString& why)
{
    AppSettings& settings = AppSettings::instance();
    const bool on = settings.value(kOnKey, QStringLiteral("False")).toString() == QLatin1String("True");
    const int radioMaxSaved = settings.value(kRadioMaxKey, QStringLiteral("-1")).toInt();
    RadioModel& rm = m_session.radioModel();
    const bool flex = m_connected && m_caps.canTransmit;
    if (!on && radioMaxSaved < 0 && m_driveLimitApplied < 0) {
        return;  // off and nothing to put back: nothing runs
    }
    TransmitModel& tx = rm.transmitModel();

    QString band;
    bool digital = false;
    for (SliceModel* s : rm.slices()) {
        if (s && s->isTxSlice()) {
            band = QsoLog::bandOf(s->frequency());
            digital = digitalMode(s->mode());
            break;
        }
    }
    const QVariantMap limits = driveLimitWatts();
    int limitW = band.isEmpty() || !limits.contains(band) ? 0 : limits.value(band).toInt();
    if (digital && limitW > 0) {
        limitW = std::min(limitW, limits.value(kDigiKey).toInt());
    }
    const bool active = on && flex && m_devFlags.operating && limitW > 0;

    if (!active) {
        // The radio's own Max power back as it was, once.
        if (flex && radioMaxSaved >= 0) {
            rm.sendCommand(QStringLiteral("transmit set max_power_level=%1").arg(radioMaxSaved));
            qCInfo(lcMobile).noquote() << QStringLiteral("drive limit: the radio's Max power back to %1 (%2)").arg(radioMaxSaved).arg(why);
            // The bands' powers the limit lowered, back to what they were
            // (one raised since is left as it is).
            const QJsonObject before = QJsonDocument::fromJson(settings.value(kBandPowerKey).toString().toUtf8()).object();
            QStringList back;
            for (auto it = before.constBegin(); it != before.constEnd(); ++it) {
                const int id = it.key().toInt();
                const QJsonArray was = it.value().toArray();
                const auto now = rm.txBandSettings().constFind(id);
                if (now == rm.txBandSettings().constEnd() || was.size() < 2) {
                    continue;
                }
                if (now->rfPower < was.at(0).toInt()) {
                    rm.sendCommand(QStringLiteral("transmit bandset %1 rfpower=%2").arg(id).arg(was.at(0).toInt()));
                    back << QStringLiteral("%1 m RF %2").arg(now->bandName).arg(was.at(0).toInt());
                }
                if (now->tunePower < was.at(1).toInt()) {
                    rm.sendCommand(QStringLiteral("transmit bandset %1 tunepower=%2").arg(id).arg(was.at(1).toInt()));
                    back << QStringLiteral("%1 m tune %2").arg(now->bandName).arg(was.at(1).toInt());
                }
            }
            if (!back.isEmpty()) {
                qCInfo(lcMobile).noquote() << "drive limit: band powers back:" << back.join(QStringLiteral(", "));
            }
            settings.setValue(kRadioMaxKey, QStringLiteral("-1"));
            settings.setValue(kBandPowerKey, QString());
            settings.save();
        }
        if (m_driveLimitApplied >= 0 || !m_driveLimitBand.isEmpty()) {
            m_driveLimitApplied = -1;
            m_driveLimitBand.clear();
            m_driveLimitOver = 0;
            emit driveLimitChanged();
        }
        return;
    }

    // The limit in the radio's power units: watts, or % of 500 W on an Aurora.
    const int units = rfPowerIsPercent() ? std::max(1, limitW / 5) : limitW;
    // Guard (3): another client raised the radio's Max power over the limit
    // after this app set it.
    if (m_driveLimitApplied >= 0 && m_driveLimitApplied == units && tx.maxPowerLevel() > units + 1
        && why == QLatin1String("max power")) {
        driveLimitGuard(tr("another client raised the radio's Max power to %1 on %2 (limit %3 W)")
                            .arg(tx.maxPowerLevel()).arg(band).arg(limitW));
    }
    if (radioMaxSaved < 0) {
        settings.setValue(kRadioMaxKey, QString::number(tx.maxPowerLevel()));
        QJsonObject before;
        for (auto it = rm.txBandSettings().constBegin(); it != rm.txBandSettings().constEnd(); ++it) {
            before.insert(QString::number(it.key()), QJsonArray{it->rfPower, it->tunePower});
        }
        settings.setValue(kBandPowerKey, QString::fromUtf8(QJsonDocument(before).toJson(QJsonDocument::Compact)));
        settings.save();
    }
    if (tx.maxPowerLevel() != units) {
        rm.sendCommand(QStringLiteral("transmit set max_power_level=%1").arg(units));
    }
    if (rfPower() > units) {
        setRfPower(units);
    }
    if (tunePower() > units) {
        setTunePower(units);
    }
    if (m_driveLimitApplied != units || m_driveLimitBand != band || m_driveLimitW != limitW) {
        qCInfo(lcMobile).noquote() << QStringLiteral("drive limit: %1 at %2 W%3, the radio's Max power %4 (%5)")
                                          .arg(band).arg(limitW).arg(digital ? QStringLiteral(" (digital)") : QString())
                                          .arg(units).arg(why);
        m_driveLimitApplied = units;
        m_driveLimitBand = band;
        m_driveLimitW = limitW;
        emit driveLimitChanged();
    }
}

// The radio's forward power while transmitting, against the limit: well over
// it (25 % and 2 W) on two readings running, the amplifier to Standby.
void MobileEngine::driveLimitWatchPower(double forwardW)
{
    if (m_driveLimitApplied < 0 || m_driveLimitW <= 0) {
        return;
    }
    if (forwardW > m_driveLimitW * 1.25 + 2.0) {
        if (++m_driveLimitOver >= 2) {
            driveLimitGuard(tr("%1 W forward on %2 (limit %3 W)").arg(std::lround(forwardW)).arg(m_driveLimitBand).arg(m_driveLimitW));
        }
    } else {
        m_driveLimitOver = 0;
    }
}

void MobileEngine::driveLimitGuard(const QString& reason)
{
    m_driveLimitOver = 0;
    // This app's own transmission ends first: the RF2K-S and KPA commands
    // are refused while the radio transmits (their relays must not switch
    // with RF on them); the Power Genius XL takes Standby at once.
    if (radioTransmitting()) {
        stopTransmit(QStringLiteral("drive limit"));
    }
    const auto standby = [this]() {
        QStringList sent;
        if (hasPgxl()) { pgxlSetOperate(false); sent << QStringLiteral("Power Genius XL"); }
        if (hasKpa()) { kpaSetOperate(false); sent << QStringLiteral("KPA1500"); }
        if (hasKpa500()) { kpa500SetOperate(false); sent << QStringLiteral("KPA500"); }
        if (hasAmp()) { ampSetOperate(false); sent << QStringLiteral("RF2K-S"); }
        return sent;
    };
    const QStringList sent = standby();
    m_driveLimitNote = tr("Drive limit: %1; the amplifier to Standby.").arg(reason);
    qCWarning(lcMobile).noquote() << "drive limit:" << reason << "- Standby sent to"
                                  << (sent.isEmpty() ? QStringLiteral("no amplifier") : sent.join(QStringLiteral(", ")));
    setLastError(m_driveLimitNote);
    emit driveLimitChanged();
    // Again once the radio is in receive, and said if the amplifier stays in
    // Operate (its Control off in Radio Setup › Amp, or no answer).
    QTimer::singleShot(800, this, [this, standby] {
        if (m_devFlags.operating) {
            standby();
        }
    });
    QTimer::singleShot(3000, this, [this] {
        if (m_devFlags.operating) {
            m_driveLimitNote = tr("Drive limit: the amplifier did not go to Standby. Turn on its Control in Radio Setup › Amp.");
            qCWarning(lcMobile) << "drive limit: the amplifier is still in Operate after the Standby";
            setLastError(m_driveLimitNote);
            emit driveLimitChanged();
        }
    });
}

} // namespace AetherSDR::mobile
