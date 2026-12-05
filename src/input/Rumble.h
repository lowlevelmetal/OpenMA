#pragma once

// The original's rumble effect mixer (`Rumble`, 0x1c680-0x1ca90; slots at
// 0x355b78; docs/parity/input.md): ten effect slots, each a
// port, a left and a right motor strength, a duration in game
// milliseconds and a sustain flag, mixed once per frame into
// XboxPad::SetRumble requests. The game's clock (gameTimeMs, 0x364608, the
// timer's ftol(gameTime x 1000)) is passed in where the original reads it.
// Each entry that sends (update, stopPort, stopAll) first lets the pad
// driver's requests in flight complete (XboxPad::completeRequests).

#include <array>
#include <cstdint>

namespace ma::input {

class XboxPad;

class Rumble {
public:
    static constexpr int kSlotCount = 10;
    static constexpr std::uint32_t kMaxDurationMs = 5000;

    // Rumble::Start's and Rumble::Modify's motor argument.
    enum Motor : int { kLeft = 0, kRight = 1, kBoth = 2 };

    struct Slot {
        bool sustain = false;         // +0x00
        int port = -1;                // +0x04, -1 = none
        std::uint32_t durationMs = 0; // +0x08, 0 = the slot is free
        std::uint32_t startMs = 0;    // +0x0c
        float left = 0.0f;            // +0x10
        float right = 0.0f;           // +0x14
    };

    explicit Rumble(XboxPad& pad) : m_pad(pad) {}

    // MA 0x0001c7e0 Rumble::Start: takes the first slot whose duration is 0
    // and returns its index (-1 when none is free). The strength is clamped
    // to at most 1; at or below 0 (or NaN) nothing is stored, though the
    // free slot's index is still returned. Motor 0 = left, 1 = right,
    // anything else = both. The duration is clamped to 5000 ms. (The
    // original's fourth argument is unused and left out.)
    int start(int port, int motor, float strength, std::uint32_t durationMs, bool sustain,
              std::uint32_t nowMs);
    // MA 0x0001c720 Rumble::Modify: only a sustained slot changes. The
    // strength is clamped to [0, 1]; motor as in start(); the duration is
    // clamped to 5000 ms, and 0 zeroes both strengths. Returns `slot`.
    int modify(int slot, int motor, float strength, std::uint32_t durationMs);
    // MA 0x0001c8d0 Rumble::StopPort: frees the port's slots, sending (0, 0)
    // to the port for each of them.
    void stopPort(int port);
    // MA 0x0001c6c0 Rumble::StopAll: (0, 0) to all four ports, every slot
    // freed.
    void stopAll();
    // MA 0x0001c680 Rumble::ClearEffects: every slot freed without a send.
    void clearEffects();
    // MA 0x0001c920 Rumble::Update, once per frame after the simulation.
    // Paused: the first paused frame sends (0, 0) to all four ports, then
    // nothing (the slots' time keeps running). Otherwise the slots in index
    // order raise ONE running maximum of left and right (not one per port:
    // a strong effect on one port raises a later slot's port too) and send
    // it to the slot's port; a timed slot past its duration is freed, sends
    // (0, 0) and resets the running maximum; a sustained slot with
    // duration 0 is freed after its send.
    void update(bool paused, std::uint32_t nowMs);

    const Slot& slot(int index) const;
    bool pauseLatched() const { return m_pauseLatch; }

private:
    static void freeSlot(Slot& s);

    XboxPad& m_pad;
    std::array<Slot, kSlotCount> m_slots{}; // 0x355b78
    bool m_pauseLatch = false;              // 0x356638
};

} // namespace ma::input
