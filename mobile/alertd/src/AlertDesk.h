// Every spot against every device's rules: who is called, and with what
// words. Knows nothing of how a push is sent.
#pragma once

#include "DeviceBook.h"
#include "WatchedSpot.h"
#include "core/CtyDatParser.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QList>

#include <functional>

namespace AetherSDR::alertd {

struct AlertNote {
    QString title;    // "3Y0J 14.0235 CW"
    QString body;     // "20m. A new DXCC: Bouvet", "WWFF VKFF-1945. Australia"
    QString call;
    double mhz{0.0};
    QString mode;
    QString band;
    QString place;    // "WWFF VKFF-1945", "" for none
    QString why;
    qint64 atMs{0};
};

class AlertDesk {
public:
    // Both stay the caller's; the devices may change between the spots.
    AlertDesk(const QHash<QString, Device>& devices, const CtyDatParser& cty);

    // Each device that is to be called now.
    using Send = std::function<void(const Device&, const AlertNote&)>;
    void judge(const mobile::WatchedSpot& spot, const QDateTime& nowUtc, const Send& send);

    // The device's alerts of the last day, the quiet hours' too, newest first.
    QJsonArray recent(const QString& id, qint64 nowMs) const;
    void forget(const QString& id);
    // "Quiet 30 min" on an alert: in the list only until then.
    void snooze(const QString& id, qint64 untilMs);

    // Lets go of what is too old to matter.
    void tidy(qint64 nowMs);

private:
    struct Memory {
        QHash<QString, qint64> seen;   // call|band -> when it alerted
        QList<AlertNote> recent;
        qint64 hourStart{0};
        int inHour{0};
        qint64 snoozedMs{0};
    };

    const QHash<QString, Device>& m_devices;
    const CtyDatParser& m_cty;
    QHash<QString, Memory> m_memory;
};

} // namespace AetherSDR::alertd
