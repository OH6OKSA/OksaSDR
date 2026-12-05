#pragma once

// Roadmap 319 a (the user, 2026-12-05: "onko oikeasti 70 päivityksestä
// sekunnissa mitään iloa"): one frame for everything that changed since the
// last one. Each source asked for its own frame at its own moment: the
// spectrum trace (25 a second by default), the waterfall's rows, the 3D
// view's glide (a 16 ms timer) and the meters. The user's phone drew 46-48
// frames a second in 2D and 60 in 3D with beta 134; what the eye gets is the
// trace's own rate.
//
// The spectrum frame is the clock: when one has come the engine calls
// flush(), and what waited is drawn in that same frame. Without spectrum
// frames (a paused or slow stream: the View tab's fps slider goes down to 5)
// what waits is drawn after kFallbackMs at the latest.
//
// GUI thread only.

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>

namespace AetherSDR::mobile {

class FramePacer : public QObject {
    Q_OBJECT

public:
    static FramePacer* instance();

    // The item is redrawn with the next spectrum frame.
    void request(QQuickItem* item);
    // tick() is wanted with the next spectrum frame (for a value handed to
    // QML then: a meter's reading).
    void requestTick();
    // A spectrum frame has come: everything asked for goes into this frame.
    void flush();

signals:
    // At every flush, after the items were asked to redraw.
    void tick();

private:
    explicit FramePacer(QObject* parent);
    void arm();

    static constexpr int kFallbackMs = 60;
    QList<QPointer<QQuickItem>> m_items;
    QTimer m_fallback;
};

} // namespace AetherSDR::mobile
