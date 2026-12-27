// The CW tuning indicator (roadmap 238, Sergio Landoni LU7YS; Setup › App,
// off by default): how far the slice is tuned from the CW signal it hears,
// measured as the desktop's indicator does (TuningIndicatorModel, AetherSDR's
// #1494) from the slice's receive audio before the noise reduction. Nothing
// is made or measured while it is off or the mode is another.

#include "MobileEngine.h"

#include "core/AppSettings.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TuningIndicatorModel.h"

#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
const QString kCwTuneKey = QStringLiteral("MobileCwTune");
} // namespace

bool MobileEngine::cwTune() const
{
    return AppSettings::instance().value(kCwTuneKey, QStringLiteral("False")).toString() == QLatin1String("True");
}

void MobileEngine::setCwTune(bool on)
{
    if (on == cwTune()) {
        return;
    }
    AppSettings::instance().setValue(kCwTuneKey, on ? QStringLiteral("True") : QStringLiteral("False"));
    AppSettings::instance().save();
    qCInfo(lcMobile) << "CW tuning indicator:" << (on ? "on" : "off");
    updateCwTune();
    emit cwTuneChanged();
}

void MobileEngine::updateCwTune()
{
    const bool run = m_connected && cwTune() && cwMode() && m_slice;
    if (run && !m_cwTune) {
        m_cwTune = std::make_unique<TuningIndicatorModel>(m_session.radioModel());
        connect(m_cwTune.get(), &TuningIndicatorModel::readingChanged, this, &MobileEngine::publishCwTune);
    }
    if (m_cwTune) {
        m_cwTune->setSlice(run ? m_slice.data() : nullptr);
        if (!run) {
            // Not from inside its own signal: this runs from the engine's.
            m_cwTune.reset();
        }
    }
    publishCwTune();
}

void MobileEngine::publishCwTune()
{
    using State = TuningIndicatorModel::State;
    const TuningIndicatorModel::Reading r = m_cwTune ? m_cwTune->reading() : TuningIndicatorModel::Reading{};
    const bool shown = m_cwTune != nullptr;
    const bool signal = shown && (r.state == State::Centered || r.state == State::Off);
    const QVariantMap now{{QStringLiteral("shown"), shown},
                          {QStringLiteral("signal"), signal},
                          {QStringLiteral("hz"), signal ? r.offsetHz : 0}};
    if (now != m_cwTuneNow) {
        m_cwTuneNow = now;
        emit cwTuneNowChanged();
    }
}

} // namespace AetherSDR::mobile
