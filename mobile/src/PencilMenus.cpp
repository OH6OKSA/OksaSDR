#include "PencilMenus.h"

#include <QEvent>
#include <QLoggingCategory>
#include <QQuickItem>
#include <QQuickWindow>

Q_DECLARE_LOGGING_CATEGORY(lcMobile)

namespace AetherSDR::mobile {

namespace {
// QQuickPopup::ClosePolicyFlag, a press or a release outside the popup (the
// class is private to Qt Quick Controls).
constexpr int kCloseByPressOutside = 0x01 | 0x02 | 0x04 | 0x08;
} // namespace

PencilMenus::PencilMenus(QQuickWindow* window)
    : QObject(window)
    , m_window(window)
{
    window->installEventFilter(this);
}

// The open popups are the visible children of the window's overlay; the popup
// itself is the QObject parent of its content or background, which its QML
// declares.
QList<QObject*> PencilMenus::closablePopups(QQuickWindow* window)
{
    QList<QObject*> open;
    if (!window) {
        return open;
    }
    const QList<QQuickItem*> layers = window->contentItem()->parentItem() ? window->contentItem()->parentItem()->childItems()
                                                                         : window->contentItem()->childItems();
    for (const QQuickItem* layer : layers) {
        if (!layer->inherits("QQuickOverlay")) {
            continue;
        }
        const QList<QQuickItem*> shown = layer->childItems();
        for (const QQuickItem* item : shown) {
            if (!item->isVisible()) {
                continue;
            }
            const QList<QQuickItem*> parts = item->childItems();
            for (const QQuickItem* part : parts) {
                QObject* popup = part->parent();
                if (popup && popup->inherits("QQuickPopup")) {
                    if (popup->property("closePolicy").toInt() & kCloseByPressOutside) {
                        open << popup;
                    }
                    break;
                }
            }
        }
    }
    return open;
}

bool PencilMenus::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_window) {
        return false;
    }
    switch (event->type()) {
    case QEvent::TabletPress:
        m_asMouse = !closablePopups(m_window).isEmpty();
        if (m_asMouse) {
            qCInfo(lcMobile) << "stylus: a menu is open, the press goes to it as a mouse's";
        }
        break;
    case QEvent::TabletMove:
    case QEvent::TabletRelease:
        break;
    default:
        return false;
    }
    if (!m_asMouse) {
        return false;
    }
    if (event->type() == QEvent::TabletRelease) {
        m_asMouse = false;
    }
    event->ignore();
    return true;
}

} // namespace AetherSDR::mobile
