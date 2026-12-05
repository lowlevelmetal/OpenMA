#include "input/Channels.h"

#include "input/Ftol.h"

namespace ma::input {
namespace {

bool validChannel(int channel) {
    return channel >= 0 && channel < kChannelCount;
}
bool validDevice(int device) {
    return device >= 0 && device < kDeviceCount;
}

// Channels 4-15: what the "any button" tests scan.
constexpr int kFirstButton = kChStart;
constexpr int kEndButton = kChLeftX;

} // namespace

void ChannelTable::setChannel(float value, int channel, int device) {
    // MA 0x0001cd50 Input::SetButtonValue.
    if (!validChannel(channel) || !validDevice(device))
        return; // OpenMA: the original writes wherever the indexes point
    ChannelState& c = m_live[static_cast<std::size_t>(device)][static_cast<std::size_t>(channel)];
    // Clamped to [-1, 1]; a NaN passes through.
    if (value > 1.0f)
        value = 1.0f;
    else if (value < -1.0f)
        value = -1.0f;
    // From zero: the press stamp when it becomes non-zero. From non-zero:
    // the release stamp when it becomes zero. (-0 counts as zero.)
    if (c.value == 0.0f) {
        if (value != 0.0f)
            c.pressStamp = m_stamp;
        c.value = value;
        return;
    }
    c.value = value;
    if (value == 0.0f)
        c.releaseStamp = m_stamp;
}

void ChannelTable::advanceStamp(double frameClockSeconds) {
    // MA 0x0001cf20 Input::Update, step 1: the frame clock (a double) times
    // 1000.0 at the FPU's 53-bit precision, truncated by _ftol2 and kept as
    // its low 32 bits; never at or below the last stamp (unsigned).
    const std::uint32_t previous = m_stamp;
    m_prevStamp = previous;
    m_stamp = static_cast<std::uint32_t>(detail::ftol(frameClockSeconds * 1000.0));
    if (m_stamp <= previous)
        m_stamp = previous + 1;
}

void ChannelTable::finishUpdate() {
    // MA 0x0001cf20 Input::Update, steps 4-6. The four ports' live values
    // are summed left to right on the x87 stack (53 bits, so as doubles),
    // stored as the float argument, and SetButtonValue clamps the sum.
    for (int ch = 0; ch < kChannelCount; ++ch) {
        const auto i = static_cast<std::size_t>(ch);
        const double sum = static_cast<double>(m_live[1][i].value) + static_cast<double>(m_live[2][i].value) +
                           static_cast<double>(m_live[3][i].value) + static_cast<double>(m_live[4][i].value);
        setChannel(static_cast<float>(sum), ch, 0);
    }
    m_snapshot = m_live;
    updateStickDirections();
}

void ChannelTable::updateStickDirections() {
    // MA 0x0001cac0 Input::UpdateStickDirections: from the snapshot's left
    // sticks, ports 4, 3, 2, 1 in that order. Device 0 takes every non-zero
    // result per axis, so the lowest-numbered deflected port wins (x and y
    // separately). A NaN reads as 0.
    m_previousDirections = m_directions;
    m_directions[0] = {};
    for (int device = kDeviceCount - 1; device >= 1; --device) {
        const auto d = static_cast<std::size_t>(device);
        StickDirection& dir = m_directions[d];
        const float y = m_snapshot[d][kChLeftY].value;
        if (y > kStickDigitise) {
            dir.y = 1;
            m_directions[0].y = 1;
        } else if (y < -kStickDigitise) {
            dir.y = -1;
            m_directions[0].y = -1;
        } else {
            dir.y = 0;
        }
        const float x = m_snapshot[d][kChLeftX].value;
        if (x > kStickDigitise) {
            dir.x = 1;
            m_directions[0].x = 1;
        } else if (x < -kStickDigitise) {
            dir.x = -1;
            m_directions[0].x = -1;
        } else {
            dir.x = 0;
        }
    }
}

const ChannelState* ChannelTable::get(int channel, int device) const {
    if (!validChannel(channel) || !validDevice(device))
        return nullptr;
    return &m_snapshot[static_cast<std::size_t>(device)][static_cast<std::size_t>(channel)];
}

const ChannelState* ChannelTable::live(int channel, int device) const {
    if (!validChannel(channel) || !validDevice(device))
        return nullptr;
    return &m_live[static_cast<std::size_t>(device)][static_cast<std::size_t>(channel)];
}

float ChannelTable::value(int channel, int device) const {
    const ChannelState* c = get(channel, device);
    return c ? c->value : 0.0f;
}

bool ChannelTable::wasPressed(int channel, int device) const {
    const ChannelState* c = get(channel, device);
    return c && c->pressStamp > m_prevStamp;
}

bool ChannelTable::wasReleased(int channel, int device) const {
    const ChannelState* c = get(channel, device);
    return c && c->releaseStamp > m_prevStamp;
}

bool ChannelTable::anyButtonPressed(int device) const {
    for (int ch = kFirstButton; ch < kEndButton; ++ch)
        if (wasPressed(ch, device))
            return true;
    return false;
}

bool ChannelTable::anyButtonReleased(int device) const {
    for (int ch = kFirstButton; ch < kEndButton; ++ch)
        if (wasReleased(ch, device))
            return true;
    return false;
}

double ChannelTable::stateDuration(int channel, int device) const {
    // MA 0x000b8b10 Input::GetChannelStateDuration: (now or the release
    // stamp) - the press stamp as a signed 32-bit difference loaded on the
    // x87 stack, plus 2^32 when negative, times 0.001f.
    const ChannelState* c = get(channel, device);
    if (!c)
        return 0.0;
    const std::uint32_t end = c->value != 0.0f ? m_stamp : c->releaseStamp;
    const auto diff = static_cast<std::int32_t>(end - c->pressStamp);
    double v = static_cast<double>(diff);
    if (diff < 0)
        v += static_cast<double>(4294967296.0f);
    return v * static_cast<double>(0.001f);
}

StickDirection ChannelTable::stickDirection(int device) const {
    return validDevice(device) ? m_directions[static_cast<std::size_t>(device)] : StickDirection{};
}

StickDirection ChannelTable::previousStickDirection(int device) const {
    return validDevice(device) ? m_previousDirections[static_cast<std::size_t>(device)] : StickDirection{};
}

// The menu helpers: "pressed" is the D-pad channel's press edge or the
// digitised stick entering the direction this frame; "held" is the D-pad
// channel non-zero or the stick in the direction.
bool ChannelTable::menuUpPressed(int device) const {
    return wasPressed(kChDpadUp, device) ||
           (stickDirection(device).y > 0 && previousStickDirection(device).y <= 0);
}

bool ChannelTable::menuUpHeld(int device) const {
    return value(kChDpadUp, device) != 0.0f || stickDirection(device).y > 0;
}

bool ChannelTable::menuDownPressed(int device) const {
    return wasPressed(kChDpadDown, device) ||
           (stickDirection(device).y < 0 && previousStickDirection(device).y >= 0);
}

bool ChannelTable::menuDownHeld(int device) const {
    return value(kChDpadDown, device) != 0.0f || stickDirection(device).y < 0;
}

bool ChannelTable::menuLeftPressed(int device) const {
    return wasPressed(kChDpadLeft, device) ||
           (stickDirection(device).x < 0 && previousStickDirection(device).x >= 0);
}

bool ChannelTable::menuLeftHeld(int device) const {
    return value(kChDpadLeft, device) != 0.0f || stickDirection(device).x < 0;
}

bool ChannelTable::menuRightPressed(int device) const {
    return wasPressed(kChDpadRight, device) ||
           (stickDirection(device).x > 0 && previousStickDirection(device).x <= 0);
}

bool ChannelTable::menuRightHeld(int device) const {
    return value(kChDpadRight, device) != 0.0f || stickDirection(device).x > 0;
}

void ChannelTable::reset() {
    *this = ChannelTable{};
}

bool MenuRepeat::step(bool pressed, bool isHeld, float dt) {
    // MA 0x000865a0 MAGoGui::HandleNavigation, per direction.
    if (pressed || kInterval <= held) {
        held = 0.0f;
        return true;
    }
    if (isHeld)
        held = dt + held;
    return false;
}

} // namespace ma::input
