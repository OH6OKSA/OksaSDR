#pragma once

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQuickWindow>
#include <QtQml/qqmlregistration.h>

namespace AetherSDR::mobile {

// Tells where the mouse is over a window and that something was pressed in
// it, and takes no part in either (roadmap 593).
//
// The explanation layer (WhatIsThis.qml) lies over the menus. In 1.1 (279)
// and (280) it had pointer handlers of its own for this, and with them there a
// press beside an open menu went past the menu: the menu stayed open and the
// tap reached the panadapter, which tuned the radio (the user, on a foldable,
// 2026-12-29). A filter on the window sees the same events and stands in
// nobody's way.
class PointerWatch : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY windowChanged)

public:
    explicit PointerWatch(QObject* parent = nullptr) : QObject(parent) {}

    QQuickWindow* window() const { return m_window; }
    void setWindow(QQuickWindow* window);

signals:
    void windowChanged();
    // A mouse or a trackpad with no button down, in the window's coordinates.
    void moved(qreal x, qreal y);
    void left();
    // Any press: a button, a finger or a pencil.
    void pressed();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QPointer<QQuickWindow> m_window;
};

} // namespace AetherSDR::mobile
