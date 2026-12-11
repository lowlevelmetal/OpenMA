#include "input/PointerLock.h"

#include <algorithm>

namespace ma::input {

bool PointerLock::update(const Inputs& in) {
    // The focus coming back opens the grace in which a click is taken for
    // the one that focused the window (SDL drops such clicks on some systems
    // only, and may deliver it a frame after the focus).
    if (in.focused && !m_focused)
        m_grace = kFocusGraceSeconds;
    else
        m_grace = std::max(0.0, m_grace - std::max(0.0, in.dt));
    m_focused = in.focused;
    m_gameplay = in.gameplay;
    m_menu = in.menu;
    const bool want = in.enabled && in.gameplay && in.focused && !in.overlay;
    if (want == m_captured)
        return false;
    m_captured = want;
    // A button held as the game takes the mouse (the click that closed a
    // menu or focused the window) stays the menu's until it is released.
    m_suppressed = want ? in.buttons : 0u;
    return true;
}

std::uint32_t PointerLock::filterButtons(std::uint32_t held) {
    m_suppressed &= held;
    if (m_captured && m_grace > 0.0)
        m_suppressed |= held & ~m_lastHeld;
    m_lastHeld = held;
    return held & ~m_suppressed;
}

} // namespace ma::input
