#pragma once

#include <QList>
#include <QObject>
#include <QPointer>

class QQuickItem;
class QQuickWindow;

namespace AetherSDR::mobile {

// A stylus (Apple Pencil, S Pen) tap beside an open menu closes it, as a
// finger's does (roadmap 587, Vesa Laulumaa OH6HPS).
//
// Qt sends a stylus as its own kind of event and makes a mouse press of it
// only when nothing takes that event. The panadapter's tap and drag handlers
// take it, also under an open menu, and Qt's popups close by a mouse press or
// a touch only: the menu stayed open and the tap went to the display. While a
// menu or a chooser that closes by a press outside is open, this filter leaves
// the stylus's events untaken, so Qt makes mouse presses of them.
class PencilMenus : public QObject {
public:
    explicit PencilMenus(QQuickWindow* window);

    // The popups open in WINDOW that a press outside closes.
    static QList<QObject*> closablePopups(QQuickWindow* window);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QPointer<QQuickWindow> m_window;
    bool m_asMouse{false};   // the stroke going on began with a menu open
};

} // namespace AetherSDR::mobile
