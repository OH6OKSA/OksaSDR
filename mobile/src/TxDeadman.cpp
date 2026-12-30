#include "TxDeadman.h"

#include <chrono>
#include <utility>

namespace AetherSDR::mobile {

namespace {
std::int64_t nowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
} // namespace

void TxDeadman::arm(std::int64_t ms, std::function<void()> fire)
{
    disarm();
    m_fire = std::move(fire);
    m_at = nowMs() + ms;
    m_on = true;
    m_fired = false;
    m_thread = std::thread(&TxDeadman::run, this);
}

void TxDeadman::keep(std::int64_t ms)
{
    // The thread wakes at the old time at the latest, and sees the new one.
    const std::lock_guard<std::mutex> lock(m_lock);
    const std::int64_t at = nowMs() + ms;
    if (at < m_at) {
        m_wake.notify_one();
    }
    m_at = at;
}

bool TxDeadman::disarm()
{
    if (!m_thread.joinable()) {
        return false;
    }
    {
        const std::lock_guard<std::mutex> lock(m_lock);
        m_on = false;
        m_wake.notify_one();
    }
    m_thread.join();
    return m_fired;
}

void TxDeadman::run()
{
    std::unique_lock<std::mutex> lock(m_lock);
    while (m_on) {
        const std::int64_t left = m_at - nowMs();
        if (left <= 0) {
            m_fired = true;
            m_fire();
            return;
        }
        m_wake.wait_for(lock, std::chrono::milliseconds(left));
    }
}

} // namespace AetherSDR::mobile
