// Roadmap 382: the desktop's Adaptive RX filter (src/core/AdaptiveFilterEngine,
// RFC #3878) in OksaSDR. For an SSB slice it measures the tuned station's
// occupied bandwidth in every FFT frame and fits the receive filter to it,
// within the operator's bounds, stably and with a glide, falling back to the
// chosen filter when no fit is sure. It is no signal DSP: it moves the
// radio's filter edges, so it costs one look at each frame while it is on and
// nothing while it is off.
//
// The user, 2026-12-14, on the pictures ("382 A"): Auto in the filter
// chooser's title row beside Close; a hold on Auto opens its settings (the
// lowest low cut, the highest high cut, sensitivity, response, splatter);
// the info panel's filter width reads A and the fitted width while it fits.
// A width picked by hand turns Auto off (the engine's own rule: a manual
// edit wins). The choice and the settings are kept for the next session.

#include "MobileEngine.h"

#include "core/AdaptiveFilterEngine.h"
#include "core/AppSettings.h"
#include "gui/NoiseFloorEstimator.h"
#include "models/PanadapterModel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLoggingCategory>

#include <span>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {

const QString kAdaptiveKey = QStringLiteral("MobileAdaptiveFilter");

// The desktop's choices for each setting (SliceModel's comments), and its
// defaults.
QJsonObject adaptiveStore()
{
    QJsonObject o = QJsonDocument::fromJson(AppSettings::instance().value(kAdaptiveKey).toString().toUtf8()).object();
    const QJsonObject defaults{{QStringLiteral("on"), false},
                               {QStringLiteral("minLowCut"), 0},
                               {QStringLiteral("maxHighCut"), 4000},
                               {QStringLiteral("minSnr"), 1},
                               {QStringLiteral("response"), 1},
                               {QStringLiteral("splatter"), 1}};
    for (auto it = defaults.begin(); it != defaults.end(); ++it) {
        if (!o.contains(it.key())) {
            o.insert(it.key(), it.value());
        }
    }
    return o;
}

void saveAdaptiveStore(const QJsonObject& o)
{
    AppSettings::instance().setValue(kAdaptiveKey, QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
    AppSettings::instance().save();
}

bool allowedValue(const QString& key, int v)
{
    if (key == QLatin1String("minLowCut")) {
        return v == 0 || v == 50 || v == 100 || v == 200;
    }
    if (key == QLatin1String("maxHighCut")) {
        return v == 3000 || v == 3500 || v == 4000 || v == 6000;
    }
    if (key == QLatin1String("minSnr") || key == QLatin1String("response") || key == QLatin1String("splatter")) {
        return v >= 0 && v <= 2;
    }
    return false;
}

} // namespace

bool MobileEngine::adaptiveFilter() const
{
    return m_slice ? m_slice->adaptiveFilterEnabled() : adaptiveStore().value(QStringLiteral("on")).toBool();
}

bool MobileEngine::adaptiveFilterActive() const
{
    return m_slice && m_slice->adaptiveFilterEnabled() && m_slice->adaptiveActive();
}

QVariantMap MobileEngine::adaptiveFilterSettings() const
{
    return adaptiveStore().toVariantMap();
}

void MobileEngine::setAdaptiveFilter(bool on)
{
    QJsonObject o = adaptiveStore();
    o.insert(QStringLiteral("on"), on);
    saveAdaptiveStore(o);
    if (m_slice) {
        applyAdaptiveSettings(m_slice);
        m_slice->setAdaptiveFilterEnabled(on);
    }
    qCInfo(lcMobile).noquote() << "adaptive RX filter:" << (on ? "on" : "off");
    emit adaptiveFilterChanged();
}

void MobileEngine::setAdaptiveFilterSetting(const QString& key, int value)
{
    if (!allowedValue(key, value)) {
        return;
    }
    QJsonObject o = adaptiveStore();
    o.insert(key, value);
    saveAdaptiveStore(o);
    if (m_slice) {
        applyAdaptiveSettings(m_slice);
    }
    emit adaptiveFilterChanged();
}

void MobileEngine::applyAdaptiveSettings(SliceModel* slice)
{
    if (!slice) {
        return;
    }
    const QJsonObject o = adaptiveStore();
    slice->setAdaptiveMinLowCut(o.value(QStringLiteral("minLowCut")).toInt());
    slice->setAdaptiveMaxHighCut(o.value(QStringLiteral("maxHighCut")).toInt());
    slice->setAdaptiveMinSnr(o.value(QStringLiteral("minSnr")).toInt());
    slice->setAdaptiveResponse(o.value(QStringLiteral("response")).toInt());
    slice->setAdaptiveSplatter(o.value(QStringLiteral("splatter")).toInt());
}

// The slice the app uses gets the kept choice; its own changes (the engine
// turning Auto off after a width picked by hand, the fit engaging) reach the
// filter chooser and the info panel.
void MobileEngine::bindAdaptiveSlice(SliceModel* slice)
{
    if (!slice) {
        return;
    }
    applyAdaptiveSettings(slice);
    slice->setAdaptiveFilterEnabled(adaptiveStore().value(QStringLiteral("on")).toBool());
    m_sliceConnections << connect(slice, &SliceModel::adaptiveFilterEnabledChanged, this, [this](bool on) {
        QJsonObject o = adaptiveStore();
        if (o.value(QStringLiteral("on")).toBool() != on) {
            o.insert(QStringLiteral("on"), on);
            saveAdaptiveStore(o);
            if (!on) {
                qCInfo(lcMobile).noquote() << "adaptive RX filter: off (a width picked by hand, or the slice left)";
            }
        }
        emit adaptiveFilterChanged();
    });
    m_sliceConnections << connect(slice, &SliceModel::adaptiveActiveChanged, this, &MobileEngine::adaptiveFilterChanged);
    emit adaptiveFilterChanged();
}

// One FFT frame of the app's pan. Only slices with Auto on are measured, plus
// one last frame after it goes off (the engine then puts the chosen filter
// back). While transmitting the pan shows the transmit signal: the fit holds.
void MobileEngine::feedAdaptiveFilter(const QVector<float>& bins, qint64 emittedNs)
{
    if (!m_pan) {
        return;
    }
    RadioModel& rm = m_session.radioModel();
    if (rm.isRadioTransmitting()) {
        return;
    }
    float floorDbm = -1000.0f;
    bool floorRead = false;
    for (SliceModel* s : rm.slices()) {
        if (!s || s->panId() != m_pan->panId()) {
            continue;
        }
        const int id = s->sliceId();
        const bool on = s->adaptiveFilterEnabled();
        if (!on && !m_adaptiveFed.contains(id)) {
            continue;
        }
        if (!floorRead) {
            floorDbm = estimateNoiseFloorDbm(std::span<const float>(bins.constData(), static_cast<size_t>(bins.size())));
            floorRead = true;
        }
        if (!m_adaptiveEngine) {
            m_adaptiveEngine = new AdaptiveFilterEngine(this);
        }
        m_adaptiveEngine->processFrame(s, m_pan->centerMhz(), m_pan->bandwidthMhz(), bins, floorDbm, emittedNs);
        if (on) {
            m_adaptiveFed.insert(id);
        } else {
            m_adaptiveFed.remove(id);
        }
    }
}

} // namespace AetherSDR::mobile
