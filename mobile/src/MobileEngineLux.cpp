// Roadmap 480 (Dan Weite, the OksaSDR Users group; "480 kyllä", the user
// 2026-12-22): a KM3KM Mercury LUX amplifier on this computer's USB serial
// port, experimental: its protocol is known only from Rick N0VT's capture of
// KM3KM's own software (upstream #5003; MercuryLux.h). Readings (forward and
// reflected power, SWR, current, voltage, temperature, band, antenna,
// Operate / Standby, transmit) for the Amp tab and the meters; with Control
// on, Operate / Standby and the antenna, never while the radio transmits.
// Desktop only (Linux, Windows, macOS): a phone or a tablet has no serial
// port.
#include "MobileEngine.h"

#include "MercuryLux.h"
#include "SerialLink.h"
#include "core/AppSettings.h"

#include <QDateTime>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kLuxPortKey = QStringLiteral("MobileLuxPort");
const QString kLuxOnKey = QStringLiteral("MobileLuxOn");
const QString kLuxControlKey = QStringLiteral("MobileLuxControl");
constexpr qint64 kLuxMetersFreshMs = 1500;
bool luxFlag(const QString& key, bool fallback)
{
    return AppSettings::instance().value(key, fallback ? QStringLiteral("True") : QStringLiteral("False")).toString()
           == QLatin1String("True");
}
void luxSetFlag(const QString& key, bool on)
{
    AppSettings::instance().setValue(key, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
}
} // namespace

bool MobileEngine::serialSupported() const
{
    return SerialLink::supported();
}

bool MobileEngine::hasLux() const
{
    return SerialLink::supported() && !AppSettings::instance().value(kLuxPortKey).toString().trimmed().isEmpty();
}

QStringList MobileEngine::luxPorts() const
{
    return SerialLink::ports();
}

void MobileEngine::setLuxPort(const QString& port)
{
    AppSettings::instance().setValue(kLuxPortKey, port.trimmed());
    AppSettings::instance().save();
    qCInfo(lcMobile).noquote() << "Mercury LUX: port" << (port.trimmed().isEmpty() ? QStringLiteral("forgotten") : port.trimmed());
    updateLuxLink();
    emit luxChanged();
}

void MobileEngine::setLuxOn(bool on)
{
    luxSetFlag(kLuxOnKey, on);
    updateLuxLink();
    emit luxChanged();
}

void MobileEngine::setLuxControl(bool on)
{
    luxSetFlag(kLuxControlKey, on);
    emit luxChanged();
}

void MobileEngine::updateLuxLink()
{
    const QString port = AppSettings::instance().value(kLuxPortKey).toString().trimmed();
    const bool want = hasLux() && luxFlag(kLuxOnKey, true) && m_connected;
    if (!want) {
        if (m_luxLink && m_luxLink->isOpen()) {
            m_luxLink->write(Lux::kStop);
            m_luxLink->close();
            qCInfo(lcMobile) << "Mercury LUX: closed";
        }
        m_luxState = hasLux() ? QStringLiteral("off") : QString();
        m_luxHasStatus = false;
        emit luxChanged();
        return;
    }
    if (!m_luxLink) {
        m_luxLink = new SerialLink(this);
        connect(m_luxLink, &SerialLink::received, this, [this](const QByteArray& data) {
            m_luxBuf += data;
            if (m_luxBuf.size() > 4096) {
                m_luxBuf = m_luxBuf.right(512);
            }
            qsizetype i;
            bool changed = false;
            while ((i = m_luxBuf.indexOf("\r\n")) >= 0) {
                const QByteArray line = m_luxBuf.left(i);
                m_luxBuf.remove(0, i + 2);
                Lux::Status s;
                Lux::Meters mt;
                if (Lux::parseStatus(line, &s)) {
                    const bool first = !m_luxHasStatus;
                    if (first || s.standby != m_luxStatus.standby || s.antenna != m_luxStatus.antenna || s.band != m_luxStatus.band) {
                        qCInfo(lcMobile).noquote() << QStringLiteral("Mercury LUX: %1, %2, ANT %3, %4 °C, %5 V%6")
                                                          .arg(s.standby ? "Standby" : "Operate", Lux::bandName(s.band))
                                                          .arg(s.antenna).arg(s.tempC).arg(s.volts, 0, 'f', 1)
                                                          .arg(s.tx ? ", transmitting" : "");
                    }
                    m_luxStatus = s;
                    m_luxHasStatus = true;
                    m_luxState = QStringLiteral("connected");
                    changed = true;
                } else if (Lux::parseMeters(line, &mt)) {
                    m_luxMeters = mt;
                    m_luxMetersMs = QDateTime::currentMSecsSinceEpoch();
                    changed = true;
                }
            }
            if (changed) {
                emit luxChanged();
            }
        });
        connect(m_luxLink, &SerialLink::lost, this, [this](const QString& why) {
            m_luxState = QStringLiteral("failed");
            m_luxError = why;
            m_luxHasStatus = false;
            qCInfo(lcMobile).noquote() << "Mercury LUX:" << why;
            emit luxChanged();
        });
    }
    if (m_luxLink->isOpen() && m_luxLink->portName() == port) {
        return;
    }
    m_luxBuf.clear();
    if (!m_luxLink->open(port, Lux::kBaud)) {
        m_luxState = QStringLiteral("failed");
        m_luxError = m_luxLink->error();
        qCInfo(lcMobile).noquote() << "Mercury LUX:" << m_luxError;
        emit luxChanged();
        return;
    }
    m_luxState = QStringLiteral("connecting");
    m_luxError.clear();
    m_luxLink->write(Lux::kStart);
    qCInfo(lcMobile).noquote() << "Mercury LUX: opened" << port << "at 115200 8N1, asked for its status";
    emit luxChanged();
}

bool MobileEngine::luxCommandAllowed(const char* what)
{
    if (!m_luxLink || !m_luxLink->isOpen() || !m_luxHasStatus) {
        setLastError(tr("The Mercury LUX is not connected."));
        return false;
    }
    if (!luxFlag(kLuxControlKey, false)) {
        setLastError(tr("Turn Control on in Radio Setup › Amp first."));
        return false;
    }
    if (radioTransmitting() || m_pttHeld) {
        setLastError(tr("Not while transmitting: the amplifier's relays must not switch with RF on them."));
        return false;
    }
    qCInfo(lcMobile).noquote() << "Mercury LUX:" << what;
    return true;
}

void MobileEngine::luxSetOperate(bool operate)
{
    if (luxCommandAllowed(operate ? "Operate" : "Standby")) {
        m_luxLink->write(operate ? Lux::kOperate : Lux::kStandby);
    }
}

void MobileEngine::luxSelectAntenna(int number)
{
    if (number >= 1 && number <= 3 && luxCommandAllowed(QStringLiteral("antenna %1").arg(number).toLatin1().constData())) {
        m_luxLink->write(Lux::antenna(number));
    }
}

QVariantMap MobileEngine::lux() const
{
    const QString port = AppSettings::instance().value(kLuxPortKey).toString().trimmed();
    QVariantMap m{{QStringLiteral("set"), hasLux()},
                  {QStringLiteral("model"), QStringLiteral("Mercury LUX")},
                  {QStringLiteral("device"), QStringLiteral("KM3KM Mercury LUX")},
                  {QStringLiteral("port"), port},
                  {QStringLiteral("target"), port},
                  {QStringLiteral("on"), luxFlag(kLuxOnKey, true)},
                  {QStringLiteral("control"), luxFlag(kLuxControlKey, false)},
                  {QStringLiteral("state"), m_luxState},
                  {QStringLiteral("error"), m_luxError},
                  {QStringLiteral("experimental"), true}};
    if (!m_luxHasStatus) {
        return m;
    }
    m.insert(QStringLiteral("temp"), m_luxStatus.tempC);
    m.insert(QStringLiteral("volts"), m_luxStatus.volts);
    m.insert(QStringLiteral("band"), Lux::bandName(m_luxStatus.band));
    m.insert(QStringLiteral("antenna"), m_luxStatus.antenna);
    m.insert(QStringLiteral("operate"), m_luxStatus.standby ? QStringLiteral("STANDBY") : QStringLiteral("OPERATE"));
    m.insert(QStringLiteral("transmitting"), m_luxStatus.tx);
    const bool fresh = m_luxStatus.tx && QDateTime::currentMSecsSinceEpoch() - m_luxMetersMs <= kLuxMetersFreshMs;
    m.insert(QStringLiteral("fwd"), fresh ? m_luxMeters.fwdW : 0.0);
    m.insert(QStringLiteral("refl"), fresh ? m_luxMeters.reflW : 0.0);
    if (fresh) {
        m.insert(QStringLiteral("swr"), m_luxMeters.swr);
    }
    m.insert(QStringLiteral("amps"), fresh ? m_luxMeters.amps : 0.0);
    return m;
}

} // namespace AetherSDR::mobile
