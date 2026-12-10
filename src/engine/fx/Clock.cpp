#include "engine/fx/Clock.h"

#include "engine/core/GameTimer.h"

namespace ma::engine::mgfx {

// MA 0x0005fee0 Clock::Clock
Clock::Clock() {
    const std::uint32_t now = gameTimer().gameTimeMs(); // 0x364608
    m_start = now;
    m_now = now;
    m_previous = now;
    m_state = kStopped;
}

// MA 0x0005fe40 Clock::Reset
void Clock::reset() {
    const std::uint32_t now = gameTimer().gameTimeMs();
    m_start = now;
    m_now = now;
    m_previous = now;
    m_state = kStopped;
}

// MA 0x0005fec0 Clock::Start
void Clock::start() {
    m_state = kRunning;
    const std::uint32_t now = gameTimer().gameTimeMs();
    m_start = now;
    m_now = now;
    m_previous = now;
}

// MA 0x0005fe60 Clock::Update
void Clock::update() {
    const std::uint32_t now = m_now;
    const std::uint32_t next = gameTimer().frameDtMs() + now; // 0x3645f8
    if (m_state == kStopped) {
        m_now = 0;
        m_previous = 0;
        m_start = 0;
    } else if (m_state == kRunning) {
        m_previous = now;
        m_now = next;
    } else if (m_state == kPaused) {
        const std::uint32_t step = next - now;
        m_start += step;
        m_previous += step;
        m_now = now + step;
    }
}

} // namespace ma::engine::mgfx
