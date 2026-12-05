#include "input/Rumble.h"

#include "input/XboxPad.h"

namespace ma::input {

void Rumble::freeSlot(Slot& s) {
    s.sustain = false;
    s.left = 0.0f;
    s.right = 0.0f;
    s.durationMs = 0;
    s.startMs = 0;
}

int Rumble::start(int port, int motor, float strength, std::uint32_t durationMs, bool sustain,
                  std::uint32_t nowMs) {
    // MA 0x0001c7e0 Rumble::Start.
    int index = -1;
    for (int i = 0; i < kSlotCount; ++i) {
        if (m_slots[static_cast<std::size_t>(i)].durationMs == 0) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return -1;
    if (strength > 1.0f)
        strength = 1.0f;
    else if (!(strength > 0.0f))
        return index; // nothing stored, yet the index of the free slot comes back
    Slot& s = m_slots[static_cast<std::size_t>(index)];
    if (motor == kLeft) {
        s.left = strength;
    } else if (motor == kRight) {
        s.right = strength;
    } else {
        s.left = strength;
        s.right = strength;
    }
    s.sustain = sustain;
    s.port = port;
    s.durationMs = durationMs > kMaxDurationMs ? kMaxDurationMs : durationMs;
    s.startMs = nowMs;
    return index;
}

int Rumble::modify(int slot, int motor, float strength, std::uint32_t durationMs) {
    // MA 0x0001c720 Rumble::Modify.
    if (slot < 0 || slot >= kSlotCount)
        return slot; // the original tests -1 only and indexes anything else unchecked
    Slot& s = m_slots[static_cast<std::size_t>(slot)];
    if (!s.sustain)
        return slot;
    // Clamped to [0, 1]; a NaN passes through.
    if (strength > 1.0f)
        strength = 1.0f;
    else if (strength < 0.0f)
        strength = 0.0f;
    if (motor == kLeft) {
        s.left = strength;
    } else if (motor == kRight) {
        s.right = strength;
    } else {
        s.left = strength;
        s.right = strength;
    }
    s.durationMs = durationMs > kMaxDurationMs ? kMaxDurationMs : durationMs;
    if (s.durationMs == 0) {
        s.left = 0.0f;
        s.right = 0.0f;
    }
    return slot;
}

void Rumble::stopPort(int port) {
    // MA 0x0001c8d0 Rumble::StopPort. stopPort(-1) frees the slots without
    // a port, sending nothing.
    m_pad.completeRequests(); // OpenMA: see XboxPad::completeRequests
    for (Slot& s : m_slots) {
        if (s.port != port)
            continue;
        freeSlot(s);
        if (s.port != -1)
            m_pad.setRumble(0.0f, 0.0f, s.port);
        s.port = -1;
    }
}

void Rumble::stopAll() {
    // MA 0x0001c6c0 Rumble::StopAll. OpenMA: the requests of the last
    // Rumble::Update have completed (XboxPad::completeRequests), so the
    // stop at the end of a game session (App::GameSession calls StopAll
    // right after the last frame's Rumble::Update) reaches the motors.
    m_pad.completeRequests();
    for (int p = 0; p < 4; ++p)
        m_pad.setRumble(0.0f, 0.0f, p);
    clearEffects();
}

void Rumble::clearEffects() {
    // MA 0x0001c680 Rumble::ClearEffects. (It and StopAll also zero two
    // dwords at 0x356630 / 0x356634 that nothing reads.)
    for (Slot& s : m_slots) {
        freeSlot(s);
        s.port = -1;
    }
}

void Rumble::update(bool paused, std::uint32_t nowMs) {
    // MA 0x0001c920 Rumble::Update.
    m_pad.completeRequests(); // OpenMA: see XboxPad::completeRequests
    if (paused) {
        if (!m_pauseLatch) {
            m_pauseLatch = true;
            for (int p = 0; p < 4; ++p)
                m_pad.setRumble(0.0f, 0.0f, p);
        }
        return;
    }
    m_pauseLatch = false;
    float left = 0.0f;
    float right = 0.0f;
    for (Slot& s : m_slots) {
        if (!s.sustain) {
            if (s.durationMs == 0)
                continue; // free
            if (nowMs - s.startMs >= s.durationMs) {
                // Expired: freed, and the running maximum starts again.
                const int port = s.port;
                freeSlot(s);
                left = 0.0f;
                right = 0.0f;
                if (port != -1)
                    m_pad.setRumble(0.0f, 0.0f, port);
                s.port = -1;
                continue;
            }
            if (s.left > left)
                left = s.left;
            if (s.right > right)
                right = s.right;
            if (s.port != -1)
                m_pad.setRumble(left, right, s.port);
            continue;
        }
        if (s.left > left)
            left = s.left;
        if (s.right > right)
            right = s.right;
        if (s.port != -1)
            m_pad.setRumble(left, right, s.port);
        if (s.durationMs == 0) {
            freeSlot(s);
            s.port = -1;
        }
    }
}

const Rumble::Slot& Rumble::slot(int index) const {
    static const Slot kNone{};
    return index >= 0 && index < kSlotCount ? m_slots[static_cast<std::size_t>(index)] : kNone;
}

} // namespace ma::input
