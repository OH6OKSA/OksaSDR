// The calls pad (Ian Gilchrist VK1HF): a scratch list of the stations being
// worked on a voice mode, for when there is no pen: up to five calls in net
// order, the one on air on a chip beside the frequency, one marked net
// control. Kept on the device across starts until cleared; never logged.
// The list itself is the QML's (CallChip.qml); this keeps it and the switch.

#include "MobileEngine.h"

#include "core/AppSettings.h"

#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kCallsPadKey = QStringLiteral("MobileCallsPad");
const QString kScratchCallsKey = QStringLiteral("MobileScratchCalls");
} // namespace

bool MobileEngine::callsPad() const
{
    return AppSettings::instance().value(kCallsPadKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setCallsPad(bool on)
{
    if (on == callsPad()) {
        return;
    }
    AppSettings::instance().setValue(kCallsPadKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "calls pad:" << (on ? "on" : "off");
    emit callsPadChanged();
}

QString MobileEngine::scratchCalls() const
{
    return AppSettings::instance().value(kScratchCallsKey).toString();
}

void MobileEngine::setScratchCalls(const QString& json)
{
    if (json == scratchCalls() || json.size() > 2000) {
        return;
    }
    AppSettings::instance().setValue(kScratchCallsKey, json);
    AppSettings::instance().save();
    emit scratchCallsChanged();
}

} // namespace AetherSDR::mobile
