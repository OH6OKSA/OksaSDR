#include "FramePacer.h"

#include <QCoreApplication>

namespace AetherSDR::mobile {

FramePacer* FramePacer::instance()
{
    static FramePacer* pacer = new FramePacer(QCoreApplication::instance());
    return pacer;
}

FramePacer::FramePacer(QObject* parent)
    : QObject(parent)
{
    m_fallback.setSingleShot(true);
    m_fallback.setInterval(kFallbackMs);
    connect(&m_fallback, &QTimer::timeout, this, &FramePacer::flush);
}

void FramePacer::arm()
{
    if (!m_fallback.isActive()) {
        m_fallback.start();
    }
}

void FramePacer::request(QQuickItem* item)
{
    if (!item) {
        return;
    }
    bool waiting = false;
    for (const QPointer<QQuickItem>& i : std::as_const(m_items)) {
        if (i == item) {
            waiting = true;
            break;
        }
    }
    if (!waiting) {
        m_items.append(item);
    }
    arm();
}

void FramePacer::requestTick()
{
    arm();
}

void FramePacer::flush()
{
    m_fallback.stop();
    const QList<QPointer<QQuickItem>> items = std::exchange(m_items, {});
    for (const QPointer<QQuickItem>& item : items) {
        if (item) {
            item->update();
        }
    }
    emit tick();
}

} // namespace AetherSDR::mobile
