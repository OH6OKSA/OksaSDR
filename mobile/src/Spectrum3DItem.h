#pragma once

#include <QElapsedTimer>
#include <QPointer>
#include <QQuickRhiItem>
#include <QTimer>
#include <QVector>
#include <QtCore/qfloat16.h>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <atomic>
#include <vector>

namespace AetherSDR::mobile {

class MobileEngine;

// GPU 3D stacked trace, the desktop's 3DSS (DssRenderer + dss_mesh shaders on
// main) brought to mobile: a ring of smoothed trace rows, one per waterfall
// line, each with its own frequency frame, in an RGBA16F texture (FFT dBm and
// coverage, the wider waterfall tile calibrated to dBm and its coverage). A
// static perspective mesh samples it; the surface glides between rows, the
// ridges are anti-aliased ribbons, the near rows widen over the side wedges
// from the tile, and the slices' passbands are darkened into the surface.
class Spectrum3DItem : public QQuickRhiItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(AetherSDR::mobile::MobileEngine* engine READ engine WRITE setEngine NOTIFY engineChanged)
    // The panadapter of a view not in focus (roadmap 602); empty: the one in
    // focus, as SpectrumItem.
    Q_PROPERTY(QString panId READ panId WRITE setPanId NOTIFY panIdChanged)
    // dBm at the baseline (the 3D zero), and the dB from there to full height.
    Q_PROPERTY(double floorDbm READ floorDbm WRITE setFloorDbm NOTIFY levelsChanged)
    Q_PROPERTY(double rangeDb READ rangeDb WRITE setRangeDb NOTIFY levelsChanged)
    // 0..100: the desktop's 3D Gain, the colour gamma (50 = linear).
    Q_PROPERTY(int colorGain READ colorGain WRITE setColorGain NOTIFY levelsChanged)

public:
    // The desktop's geometry and ring (DssRenderer.h). Columns (roadmap 23):
    // the desktop's 768 on a tablet or computer, 512 on a phone to spare its
    // GPU; a GPU too slow at 768 steps down to 512 before the view is
    // switched off. The mesh is sized so a widened row still samples every
    // column.
    static constexpr int kVisibleRows = 96;
    static constexpr int kTransitionRows = 8;
    static constexpr int kRows = kVisibleRows + kTransitionRows;  // rowFrames[104] in the shaders
    static constexpr int kMaxCols = 768;
    static constexpr int kPhoneCols = 512;
    static constexpr float kBackWidthFrac = 0.60f;
    static constexpr float kDepthSpanFrac = 0.58f;
    static constexpr float kFrontMaxRidgeFrac = 0.46f;
    static constexpr float kHaze = 0.16f;
    static constexpr float kColorSpanDb = 45.0f;
    static constexpr float kZCurve = 0.70f;
    static constexpr float kMaxRowSpanFactor = 1.0f / kBackWidthFrac;
    static constexpr int meshColsFor(int cols) { return static_cast<int>(cols * kMaxRowSpanFactor) + 1; }
    static constexpr int kShadowSlots = 8;

    explicit Spectrum3DItem(QQuickItem* parent = nullptr);
    ~Spectrum3DItem() override;

    MobileEngine* engine() const { return m_engine; }
    void setEngine(MobileEngine* engine);
    QString panId() const { return m_panId; }
    void setPanId(const QString& panId);
    double floorDbm() const { return m_floorDbm; }
    void setFloorDbm(double v);
    double rangeDb() const { return m_rangeDb; }
    void setRangeDb(double v);
    int colorGain() const { return m_colorGain; }
    void setColorGain(int v);

    QQuickRhiItemRenderer* createRenderer() override;

protected:
    // Roadmap 319 c: nothing of this view is made or drawn on the GPU while
    // it is not shown (a QQuickRhiItem makes its node and draws into its own
    // texture whether shown or not), and what was made is given back once it
    // has been out of sight for a while.
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    void itemChange(ItemChange change, const ItemChangeData& value) override;

signals:
    void engineChanged();
    void panIdChanged();
    void levelsChanged();

private:
    friend class Spectrum3DRenderer;
    using Row = std::array<float, kMaxCols>;
    using Coverage = std::array<quint8, kMaxCols>;

    void onSpectrum(const QVector<float>& binsDbm);
    void onGpuTooSlow(qint64 frameMs);
    void onWaterfallRow(const QVector<float>& bins, double lowMhz, double highMhz);
    // One new history row from the latest trace (and the tile, when it came
    // with a waterfall line).
    void pushRow(const QVector<float>& tile, double tileLowMhz, double tileHighMhz);
    void clearHistory();
    void connectEngine();
    double viewCenterMhz() const;
    double viewBandwidthMhz() const;
    // The columns in use: the device's own with one view, a phone's with
    // several, each of which is narrower. The rows kept are made over.
    void chooseColumns();
    // A panadapter's rows go with it when it moves from one view to another
    // (the one not in focus tapped), newest first.
    struct History {
        QString panId;
        int cols{0};
        std::vector<float> rows;
        std::vector<float> supplemental;
        std::vector<quint8> coverage;
        std::vector<std::array<double, 4>> frames; // centre and width, the tile's centre and width
        qint64 atMs{0};
    };
    History history() const;
    void adoptHistory(const History& h);
    void moveHistory(const QString& toPanId);
    void tick();
    float scrollProgressRows() const;
    // update(), only while shown (see updatePaintNode).
    void requestFrame();

    QPointer<MobileEngine> m_engine;
    QString m_panId;      // empty: the one in focus
    QString m_historyOf;  // whose rows these are
    static QList<Spectrum3DItem*> s_items;
    static QList<History> s_leftHistories; // for a few seconds
    // Columns in use (kMaxCols or kPhoneCols; the rows' first m_cols hold
    // data). Chosen when the item is made, lowered once by onGpuTooSlow.
    int m_cols{kPhoneCols};
    int m_deviceCols{kPhoneCols};
    double m_floorDbm{-120.0};
    double m_rangeDb{90.0};
    int m_colorGain{70};

    // Latest trace frame and the pan's frame when it came.
    QVector<float> m_fft;
    double m_fftCenterMhz{0.0};
    double m_fftBandwidthMhz{0.0};

    // The ring (newest at m_head), as DssRenderer.
    std::array<Row, kRows> m_rows{};
    std::array<Row, kRows> m_supplemental{};
    std::array<Coverage, kRows> m_supplementalCoverage{};
    std::array<double, kRows> m_rowCenterMhz{};
    std::array<double, kRows> m_rowBandwidthMhz{};
    std::array<double, kRows> m_supplementalCenterMhz{};
    std::array<double, kRows> m_supplementalBandwidthMhz{};
    int m_head{0};
    int m_count{0};
    quint64 m_rowGeneration{0};
    // When the oldest row not yet drawn arrived (steady-clock ms; 0: none):
    // the slow-GPU check measures from here, not from the last frame, so a
    // pause in the data (SmartLink sends in bursts) is not a slow frame.
    qint64 m_pendingSinceMs{0};
    // Until when (steady-clock ms) late frames are not counted against the
    // GPU: the app away from the front, or a profile load that keeps the GUI
    // thread busy (Mohammed A71AT's iPad mini A17 Pro, 2026-11-17: switched
    // to 2D twice, right after a global profile and a second after going
    // inactive). Written on the GUI thread, read in synchronize().
    qint64 m_judgeAfterMs{0};
    bool m_appActive{true};
    void holdSlowJudgement();
    // How long the last frame itself took, from the scene graph beginning it
    // to its end with the swap (the render thread's clock, ms): the GPU's own
    // share of a late frame. A row that waited over half a second counts
    // against the GPU only when the frames themselves take long; a frame
    // that was quick to draw came late because the GUI thread was busy, from
    // whatever cause (roadmap 181 c: Mattias SM6YEC's phone, beta 120,
    // switched to 2D eleven seconds after an audio route change, with no
    // profile load and the app in front, which is all holdSlowJudgement
    // knows of).
    std::atomic<qint64> m_frameBeginMs{0};
    std::atomic<int> m_frameDrawMs{0};
    QMetaObject::Connection m_frameBeginConnection;
    QMetaObject::Connection m_frameEndConnection;
    void watchFrames(QQuickWindow* window);
    // Smoothing state (median of three raw rows, then the temporal blend).
    Row m_rawPrev1{};
    Row m_rawPrev2{};
    int m_rawHistCount{0};
    Row m_supplementalPrev1{};
    Row m_supplementalPrev2{};
    int m_supplementalHistCount{0};

    // Rows arrive at the waterfall's line rate; between them the surface
    // moves toward the back (scrollProgressRows).
    QElapsedTimer m_rowClock;
    float m_msPerRow{100.0f};
    qint64 m_lastWaterfallRowMs{0};
    qint64 m_nextFftRowMs{0};
    float m_rowSpanFactor{1.0f};
    bool m_gliding{false};   // the surface moves between rows: a frame with each of the display's
    // Hidden this long, the node goes with its renderer: the pipelines, the
    // textures and the mesh's two vertex buffers (12 MB each on a phone, 18 MB
    // on a tablet). Long enough for a look at Big buttons or the 2D trace and
    // back without the mesh being made again.
    static constexpr int kReleaseAfterMs = 30000;
    QTimer m_releaseTimer;
    bool m_releaseWanted{false};   // read and cleared in updatePaintNode (the GUI thread waits then)
};

} // namespace AetherSDR::mobile
