#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QQuickItem>
#include <QVector>
#include <QtQml/qqmlregistration.h>

#include <algorithm>
#include <array>
#include <vector>

#include "NoiseFloorTracker.h"
#include "core/dsp/SpectralEnvelope.h"
#include "gui/FftTraceDecomb.h"
#include "gui/WaterfallLevelMap.h"


namespace AetherSDR::mobile {

class MobileEngine;

class WaterfallTexture;

// Panadapter trace (top) and scrolling waterfall (bottom) for the active pan.
// The waterfall auto-ranges each row because Flex rows are radio intensities
// while seam backends deliver dBm.
//
// Drawn as scene graph nodes, so a frame redoes only what changed (battery:
// the whole item repainted on the CPU each frame cost a phone or a tablet
// much of its power, Mike VA3MW). The waterfall is a ring of rows in one
// texture: a new row is written at the ring's next place and only that row
// goes to the GPU, the picture shown as the ring's two parts one under the
// other. The trace and its fill are vertex geometry, the grid rectangles;
// the frequency scale and band plan strip are an image painted only when
// the view or the plan changes. The software renderer (screenshots without
// a GPU) has no vertex geometry: there the trace is painted into an image.
class SpectrumItem : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(AetherSDR::mobile::MobileEngine* engine READ engine WRITE setEngine NOTIFY engineChanged)
    Q_PROPERTY(double spectrumFraction READ spectrumFraction WRITE setSpectrumFraction NOTIFY spectrumFractionChanged)
    // Whether this item's size is the one the radio draws for (the main
    // display). A second view of the same pan (Big buttons' knob view,
    // roadmap 294) shows the data without telling the radio its own size.
    Q_PROPERTY(bool reportsPixels READ reportsPixels WRITE setReportsPixels NOTIFY reportsPixelsChanged)
    // Roadmap 269: the pan this view shows; empty (the default) follows the
    // pan in focus, as the one display always did. A view of a pan not in
    // focus (a large screen's second to fourth) takes that pan's frames, its
    // geometry and RF gain, tells the radio its own width, and draws in 2D.
    Q_PROPERTY(QString panId READ panId WRITE setPanId NOTIFY panIdChanged)
    // The trace's current scale (dBm at the top and bottom of the spectrum
    // area), for the dBm scale strip and its drag.
    Q_PROPERTY(double traceTopDbm READ traceTopDbm NOTIFY traceScaleChanged)
    Q_PROPERTY(double traceBottomDbm READ traceBottomDbm NOTIFY traceScaleChanged)
    // The tracked noise floor whatever the trace's mode (without the RF
    // gain), smoothed and in half-dB steps as the desktop's 3D floor anchor.
    // The 3D view takes it.
    Q_PROPERTY(double noiseFloorDbm READ noiseFloorDbm NOTIFY traceScaleChanged)
    // Height of the band plan strip at the bottom of the spectrum (0 when no
    // plan is shown): the 3D view ends above it.
    // A view of a pan not in focus whose trace is a Spectrum3DItem's over it
    // (roadmap 602); the main display follows the engine's spectrum3DShown.
    Q_PROPERTY(bool sideView3D READ sideView3D WRITE setSideView3D NOTIFY sideView3DChanged)
    Q_PROPERTY(double bandPlanHeight READ bandPlanHeight NOTIFY bandPlanHeightChanged)
    // Height of the frequency scale along the top of the waterfall: what is
    // laid over the waterfall's top (the CW strip) starts under it.
    Q_PROPERTY(double axisHeight READ axisHeight NOTIFY bandPlanHeightChanged)
    // Roadmap 498 (Vesa Laulumaa OH6HPS): FT8 / FT4 periods on the waterfall,
    // from each row's own time. periodMs 15000 / 7500 (0: none); wfPeriods
    // [{y, h, odd}] in pixels from the waterfall's top, newest first.
    Q_PROPERTY(int periodMs READ periodMs WRITE setPeriodMs NOTIFY wfPeriodsChanged)
    Q_PROPERTY(QVariantList wfPeriods READ wfPeriods NOTIFY wfPeriodsChanged)

public:
    explicit SpectrumItem(QQuickItem* parent = nullptr);
    ~SpectrumItem() override;
    QString panId() const { return m_panId; }
    void setPanId(const QString& panId);

    MobileEngine* engine() const { return m_engine; }
    void setEngine(MobileEngine* engine);
    double spectrumFraction() const { return m_spectrumFraction; }
    bool reportsPixels() const { return m_reportsPixels; }
    void setReportsPixels(bool on)
    {
        if (on != m_reportsPixels) {
            m_reportsPixels = on;
            emit reportsPixelsChanged();
        }
    }
    double traceTopDbm() const { return m_traceTop; }
    double traceBottomDbm() const { return m_traceBottom; }
    double noiseFloorDbm() const { return m_autoNoise; }
    double bandPlanHeight() const;
    // The trace's colour: the operator's choice (View › Spectrum, roadmap
    // 163), the desktop's blue by default.
    QColor traceColour() const;
    double axisHeight() const { return std::clamp(height() * 0.03, 16.0, 22.0); }
    void setSpectrumFraction(double fraction);
    bool sideView3D() const { return m_sideView3D; }
    void setSideView3D(bool on);
    int periodMs() const { return m_periodMs; }
    void setPeriodMs(int ms);
    QVariantList wfPeriods() const { return m_wfPeriods; }
    // CW autotune (a tap that misses a CW signal by a little): the
    // frequency of the strongest peak within halfHz either side of mhz
    // (0: about 14 px, at least 60 Hz), if it stands 8 dB or more over the
    // bins around it; else -1. Interpolated between bins, so it lands within
    // a few Hz.
    Q_INVOKABLE double cwPeakNear(double mhz, double halfHz = 0.0) const;
    // RTTY (a tap, a spot, Autotune): the mark of the RTTY signal near mhz,
    // two peaks shiftHz apart, the upper one the mark, with the pair within
    // halfHz of mhz (0: about 14 px, at least 100 Hz) and both 6 dB or more
    // over the bins around them; else -1. Too coarse a view to tell the two
    // apart (a wide span): the strongest peak, as the signal's centre, and
    // the mark half a shift above it.
    Q_INVOKABLE double rttyMarkNear(double mhz, double halfHz, double shiftHz) const;
    // PSK (a tap): the centre of the PSK signal near mhz, the strongest
    // within ±halfHz (0: a finger's width) and its power's centroid within
    // 1.5 baud of it, where the carrier sits (AFC does the rest); -1 with
    // nothing clearly over the noise there.
    Q_INVOKABLE double pskCentreNear(double mhz, double halfHz, double baudHz) const;

signals:
    void wfPeriodsChanged();
    void panIdChanged();
    void sideView3DChanged();
    void reportsPixelsChanged();
    void engineChanged();
    void spectrumFractionChanged();
    void traceScaleChanged();
    void bandPlanHeightChanged();

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void updatePolish() override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

private:
    // The pan shown: its geometry and RF gain (the focused pan's for the
    // main display), and whether the 3D view replaces the trace.
    double centerMhz() const;
    double bandwidthMhz() const;
    float gainDb() const;
    bool show3D() const;
    void connectEngine();
    // Roadmap 269: a view of a pan not in focus tells the engine its width
    // while it shows (0 when hidden or gone).
    void updateViewPixels();
    int m_viewPixelsSent{0};
    QString m_viewPixelsPan;
    // Roadmap 269: the picture moves with its pan. When this view's pan
    // changes (the focus moved: the main display and a second view swap
    // pans), it takes the waterfall from the view that showed that pan, or
    // one just left behind, instead of moving the old pan's rows onto it.
    void movePicture(const QString& toPanId);
    void adoptPicture(const QImage& rows, double lowMhz, double highMhz);
    QString m_panId;
    bool m_sideView3D{false};
    QString m_pictureOf;
    void onSpectrum(const QVector<float>& binsDbm);
    void onWaterfallRow(const QVector<float>& bins, double lowMhz, double highMhz);
    // Moves and stretches the waterfall history so it stays on the same
    // frequencies after the pan is retuned or zoomed.
    void followView();
    void reportPixels();
    // Scrolls the waterfall by one row coloured from bins over
    // lowMhz..highMhz by the desktop's waterfall level law.
    void pushRow(const QVector<float>& bins, double lowMhz, double highMhz,
                 const WaterfallLevelMap::Params& levels);
    WaterfallLevelMap::Params waterfallParams(float autoBlack) const;
    void drawFrequencyAxis(QPainter* painter, qreal w, qreal specH) const;
    void drawBandPlan(QPainter* painter, qreal w, qreal specH) const;
    // The trace (grid, fill, line, centre line) painted, for the software
    // renderer.
    void drawTrace(QPainter* painter, qreal w, qreal specH) const;
    // The waterfall rows, newest first (the ring unrolled).
    // Roadmap 498: each ring row's time (ms since the epoch; 0 unknown),
    // newest first as waterfallInOrder.
    QVector<qint64> rowMsInOrder() const;
    void updatePeriods(bool force);
    QImage waterfallInOrder() const;
    // Something the trace or the scale strip shows changed: draw it anew.
    void traceChanged();
    void stripChanged();
    double specHeight() const { return height() * m_spectrumFraction; }

    QPointer<MobileEngine> m_engine;
    QVector<float> m_spectrum;
    // FFT De-comb and FFT Smooth (roadmap 22, the desktop's Display panel):
    // a shaped copy of m_spectrum for drawing only; m_spectrum stays for the
    // levels, the noise floor and the peak finding. m_shaped is false when
    // both are off, and the trace is drawn from m_spectrum as before.
    void shapeTrace();
    const QVector<float>& drawnTrace() const { return m_shaped ? m_drawn : m_spectrum; }
    QVector<float> m_drawn;
    bool m_shaped{false};
    AetherSDR::SpectralEnvelope m_decombEnvelope;
    AetherSDR::DecombScratch m_decombScratch;
    std::vector<double> m_smoothScratch;
    // The waterfall ring: m_wfHead is the newest row, older rows follow it
    // (wrapping to the top). Rows written since the last frame wait in
    // m_wfDirtyRows for the GPU; m_wfFullUpload sends the whole picture.
    // Roadmap 498: the ring's row times (parallel to m_waterfall's rows).
    QVector<qint64> m_wfRowMs;
    QVector<qint64> m_wfRowMsBeforeResize;
    int m_periodMs{0};
    qint64 m_periodsUpdatedMs{0};
    QVariantList m_wfPeriods;
    QImage m_waterfall;
    int m_wfHead{0};
    QVector<int> m_wfDirtyRows;
    bool m_wfFullUpload{true};
    bool m_traceDirty{true};
    bool m_pictureNew{true};  // roadmap 163: the background picture's texture
    // The scale strip (frequency axis and band plan) as last painted, and
    // whether the view or the plan changed since.
    QImage m_strip;
    double m_stripTop{0.0};
    bool m_stripDirty{true};
    bool m_stripNew{false};
    // The waterfall as it was when a burst of resizes (a rotation) began.
    QImage m_waterfallBeforeResize;
    QElapsedTimer m_resizeBurst;
    std::array<QRgb, 256> m_palette{};
    NoiseFloorTracker m_noise;
    double m_frameCenterMhz{0.0};
    double m_frameBandwidthMhz{0.0};
    float m_anchor{-120.0f};
    bool m_anchorSeeded{false};
    qint64 m_lastTraceMs{0};
    float m_wfBlack{100.0f};
    bool m_wfBlackSeeded{false};
    bool m_wasTransmitting{false};
    qint64 m_txEndMs{0};
    double m_viewLowMhz{0.0};
    double m_viewHighMhz{0.0};
    float m_traceBottom{-130.0f};
    float m_traceTop{-40.0f};
    float m_autoNoise{-120.0f};
    float m_reportedNoise{0.0f};
    bool m_traceSeeded{false};
    float m_reportedTop{0.0f};
    float m_reportedBottom{0.0f};
    double m_spectrumFraction{0.4};
    bool m_reportsPixels{true};
    // The radio sends no waterfall rows while transmitting; the trace's
    // frames fill in, paced like the RX waterfall (as SpectrumWidget does).
    qint64 m_nextTxRowMs{0};
    qint64 m_nextLevelLogMs{0};
};

} // namespace AetherSDR::mobile
