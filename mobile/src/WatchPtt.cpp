#include "WatchPtt.h"

#include <algorithm>

namespace AetherSDR::mobile {

WatchPtt::WatchPtt(std::uint32_t seed) : m_over(1 + std::int64_t(seed & 0x3fffffff)), m_stamp(1 + std::int64_t((seed * 2654435761U) >> 2)) {}

std::int64_t WatchPtt::stamp(std::int64_t nowMs)
{
    ++m_stamp;
    m_count = std::min<std::int64_t>(m_count + 1, std::int64_t(m_sent.size()));
    m_sent[std::size_t(m_stamp) % m_sent.size()] = nowMs;
    return m_stamp;
}

std::int64_t WatchPtt::sentAt(std::int64_t seen) const
{
    return seen > m_stamp || seen <= m_stamp - m_count ? -1 : m_sent[std::size_t(seen) % m_sent.size()];
}

WatchPtt::Order WatchPtt::close(End why)
{
    const bool was = m_keyed;
    m_keyed = false;
    m_end = why;
    ++m_over;
    return was ? Order::Unkey : Order::None;
}

WatchPtt::Order WatchPtt::heard(bool held, std::int64_t over, std::int64_t seen, std::int64_t nowMs, std::int64_t tap)
{
    // The time may have run out before this came: it is over, then.
    if (const Order o = tick(nowMs); o != Order::None) {
        return o;
    }
    if (over != m_over) {
        return Order::None;   // an over that has ended
    }
    if (!held) {
        // Before its press, too, when the two changed places on the way.
        return close(End::Released);
    }
    const std::int64_t sent = sentAt(seen);
    if (sent < 0) {
        return Order::None;
    }
    if (m_keyed) {
        m_gap = std::max(m_gap, nowMs - m_proof);
        m_proof = std::max(m_proof, sent);
        return Order::None;
    }
    if (nowMs - sent > kPressMs) {
        return Order::None;   // pressed too long ago: a late message keys nothing
    }
    if (tap) {
        // Its beats go on without a finger: its number is used up, or a link
        // that comes back would find them fresh again.
        const std::int64_t tappedAt = sentAt(tap);
        if (tappedAt < 0 || nowMs - tappedAt > kTapMs) {
            return close(End::LateTap);
        }
    }
    m_keyed = true;
    m_tapped = tap != 0;
    m_end = End::None;
    m_keyedAt = nowMs;
    m_proof = sent;
    m_gap = 0;
    return Order::Key;
}

WatchPtt::Order WatchPtt::heardVoice(std::int64_t over, std::int64_t seen, std::int64_t nowMs)
{
    return m_keyed && over == m_over ? heard(true, over, seen, nowMs) : Order::None;
}

WatchPtt::Order WatchPtt::tick(std::int64_t nowMs)
{
    if (!m_keyed) {
        return Order::None;
    }
    if (nowMs - m_proof > kSilentMs) {
        m_gap = std::max(m_gap, nowMs - m_proof);
        return close(End::Silent);
    }
    return nowMs - m_keyedAt > kLongestMs ? close(End::TooLong) : Order::None;
}

WatchPtt::Order WatchPtt::linkGone()
{
    return close(End::LinkGone);
}

void WatchPtt::ended()
{
    close(End::Ended);
}

} // namespace AetherSDR::mobile
