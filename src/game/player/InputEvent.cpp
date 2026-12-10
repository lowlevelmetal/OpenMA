#include "game/player/InputEvent.h"

#include "core/X87.h"

namespace ma::game {

namespace {

// MA 0x002e98bc (2^32 as a float) and MA 0x002e9b94 (0.001f).
constexpr float kTwoTo32 = 4294967296.0f;
constexpr float kMsToSeconds = 0.001f;

// The stamp difference as the original converts it: FILD of the signed
// difference, plus 2^32 when it is negative, times 0.001f.
X87 secondsSince(std::uint32_t nowMs, std::uint32_t thenMs) {
    const auto elapsed = static_cast<std::int32_t>(nowMs - thenMs);
    X87 seconds = static_cast<X87>(elapsed);
    if (elapsed < 0)
        seconds += static_cast<X87>(kTwoTo32);
    return seconds * static_cast<X87>(kMsToSeconds);
}

} // namespace

// MA 0x00183d70 InputEvent::Update
void InputEvent::update(float v, std::uint32_t nowMs) {
    // NaN compares unequal to zero, as FCOMP's unordered result does.
    if ((value == 0.0f) != (v == 0.0f))
        lastEdgeMs = nowMs;
    if (v == 0.0f) {
        heldSeconds = 0.0f;
        releasedSeconds = static_cast<float>(secondsSince(nowMs, lastEdgeMs));
    } else {
        releasedSeconds = 0.0f;
        heldSeconds = static_cast<float>(secondsSince(nowMs, lastEdgeMs));
    }
    const X87 change = static_cast<X87>(value) - static_cast<X87>(previousValue);
    previousValue = value;
    value = v;
    delta = static_cast<float>(change);
}

// MA 0x000d2350 InputEvent::WasPressed
bool InputEvent::wasPressed() const {
    return !(value == 0.0f) && previousValue == 0.0f;
}

} // namespace ma::game
