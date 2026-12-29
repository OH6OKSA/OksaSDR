#include "PointerWatch.h"

#include <QEvent>
#include <QMouseEvent>
#include <QPointingDevice>

namespace AetherSDR::mobile {

void PointerWatch::setWindow(QQuickWindow* window)
{
    if (window == m_window) {
        return;
    }
    if (m_window) {
        m_window->removeEventFilter(this);
    }
    m_window = window;
    if (m_window) {
        m_window->installEventFilter(this);
    }
    emit windowChanged();
}

bool PointerWatch::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_window) {
        return false;
    }
    switch (event->type()) {
    case QEvent::MouseMove: {
        const auto* mouse = static_cast<const QMouseEvent*>(event);
        const QInputDevice::DeviceType type = mouse->pointingDevice() ? mouse->pointingDevice()->type()
                                                                      : QInputDevice::DeviceType::Mouse;
        if (mouse->buttons() == Qt::NoButton
            && (type == QInputDevice::DeviceType::Mouse || type == QInputDevice::DeviceType::TouchPad)) {
            emit moved(mouse->position().x(), mouse->position().y());
        }
        break;
    }
    case QEvent::Leave:
        emit left();
        break;
    case QEvent::MouseButtonPress:
    case QEvent::TouchBegin:
    case QEvent::TabletPress:
        emit pressed();
        break;
    default:
        break;
    }
    return false;
}

} // namespace AetherSDR::mobile
