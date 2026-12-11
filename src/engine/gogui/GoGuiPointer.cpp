#include "engine/gogui/GoGuiPointer.h"

#include <cmath>

namespace ma::engine {
namespace {

struct State {
    PointerFrame frame;
    bool lastLeft = false;
    bool lastRight = false;
    float wheel = 0.0f; // the turn not taken yet, fractions kept
    double sinceTake = 0.0;
    bool known = false; // frame.position is where the pointer was last seen (kept while unavailable)
    // A button held while the pointer was unavailable (fire while the game had the mouse, the click that
    // brought the window back): not a click, until it has been let go.
    bool heldLeft = false;
    bool heldRight = false;
    bool menuWantsPointer = false;
};

State& state() {
    static State s;
    return s;
}

void dropEdges(State& s) {
    s.frame.leftPresses = 0;
    s.frame.leftReleases = 0;
    s.frame.rightReleases = 0;
    s.frame.wheel = 0;
    s.frame.moved = false;
    s.wheel = 0.0f;
}

} // namespace

void GoGuiPointer::feed(bool available, Vec2 position, bool leftDown, bool leftPressed, bool rightDown,
                        bool rightPressed, float wheel, int port, double dt) {
    State& s = state();
    if (!available) {
        // Everything pending dropped; where the pointer was is kept, so that coming back where it was (after
        // a key capture, say) does not count as a move that takes the focus.
        const Vec2 last = s.frame.position;
        s.frame = {};
        s.frame.position = last;
        s.wheel = 0.0f;
        s.lastLeft = leftDown;
        s.lastRight = rightDown;
        s.heldLeft = leftDown;
        s.heldRight = rightDown;
        s.sinceTake = 0.0;
        return;
    }
    // A button held from before: its release is no click (a press after it is).
    if (s.heldLeft && (!leftDown || leftPressed)) {
        s.heldLeft = false;
        if (!leftPressed)
            s.lastLeft = false;
    }
    if (s.heldRight && (!rightDown || rightPressed)) {
        s.heldRight = false;
        if (!rightPressed)
            s.lastRight = false;
    }
    s.sinceTake += dt > 0.0 ? dt : 0.0;
    if (s.sinceTake > kMaxWindowSeconds) {
        dropEdges(s);
        s.sinceTake = 0.0;
    }
    if (!s.known || position.x != s.frame.position.x || position.y != s.frame.position.y)
        s.frame.moved = true;
    s.known = true;
    s.frame.available = true;
    s.frame.position = position;
    s.frame.port = port;
    // A press and its release in one drawn frame count as both.
    if (leftPressed || (leftDown && !s.lastLeft))
        ++s.frame.leftPresses;
    if (!leftDown && (s.lastLeft || leftPressed))
        ++s.frame.leftReleases;
    if (!rightDown && (s.lastRight || rightPressed))
        ++s.frame.rightReleases;
    s.frame.leftDown = leftDown;
    s.lastLeft = leftDown;
    s.lastRight = rightDown;
    if (std::isfinite(wheel))
        s.wheel += wheel;
    const float whole = std::trunc(s.wheel);
    s.frame.wheel += static_cast<int>(whole);
    s.wheel -= whole;
}

PointerFrame GoGuiPointer::take() {
    State& s = state();
    const PointerFrame out = s.frame;
    s.frame.leftPresses = 0;
    s.frame.leftReleases = 0;
    s.frame.rightReleases = 0;
    s.frame.wheel = 0;
    s.frame.moved = false;
    s.sinceTake = 0.0;
    return out;
}

const PointerFrame& GoGuiPointer::peek() {
    return state().frame;
}

void GoGuiPointer::reset() {
    State& s = state();
    const bool wants = s.menuWantsPointer;
    s = State{};
    s.menuWantsPointer = wants;
}

void GoGuiPointer::place(Vec2 position) {
    State& s = state();
    s.frame.position = position;
    s.known = true;
}

void GoGuiPointer::setMenuWantsPointer(bool on) {
    state().menuWantsPointer = on;
}

bool GoGuiPointer::menuWantsPointer() {
    return state().menuWantsPointer;
}

} // namespace ma::engine
