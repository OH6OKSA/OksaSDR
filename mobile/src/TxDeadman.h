#pragma once

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>

namespace AetherSDR::mobile {

// Ends a transmission when nobody has said in time that it may go on, on a
// thread of its own. The app's main thread can stand still for seconds (a big
// page being built, a computer short of everything: 5 s and 36 s were seen in
// the watch's trials), and every timer of it that would let the transmitter go
// stands with it, while the connection's own thread keeps the radio content.
// The thread lives only while armed, and sleeps.
class TxDeadman {
public:
    ~TxDeadman() { disarm(); }
    // FIRE runs once, on the other thread, if keep() has not come in MS.
    void arm(std::int64_t ms, std::function<void()> fire);
    void keep(std::int64_t ms);     // MS more from now
    // True when it had fired. FIRE does not run any more once this returns.
    bool disarm();
    bool armed() const { return m_thread.joinable(); }

private:
    void run();

    std::thread m_thread;
    std::mutex m_lock;
    std::condition_variable m_wake;
    std::function<void()> m_fire;
    std::int64_t m_at = 0;
    bool m_on = false, m_fired = false;
};

} // namespace AetherSDR::mobile
