#pragma once

// MAInputMsg (type 0x67, 0x38 bytes, vtable 0x00311b8c with 3 slots; unit
// G03, local/re/maps/gameobj.md 7, input.md 4.1): one action's event, posted
// by an MAInput to its MAPlayer every frame for every active action and once
// more with id 31 to end the frame. The queue delivers it after the frame's
// render, so input acts one frame late.

#include "engine/moe/MoeMsg.h"
#include "game/player/InputEvent.h"

#include <cstdint>

namespace ma::game {

class MAInputMsg : public engine::MoeMsg {
public:
    static constexpr std::int32_t kType = 0x67;

    // MA 0x00192870 MAInputMsg::MAInputMsg(receiver, sender): MoeMsg's with
    // the two swapped, the event's constructor, type 0x67, device 0.
    MAInputMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender);
    MAInputMsg(const MAInputMsg&) = default;
    MAInputMsg& operator=(const MAInputMsg&) = default;

    // slot 0 (+0x00) MA 0x00192940 (scalar deleting), MA 0x001928e0
    // MAInputMsg::~MAInputMsg.
    ~MAInputMsg() override;
    // slot 1 (+0x04) MA 0x00195180 MAMsg::IsValid (unit G28's, shared by
    // every MA message: MoeMsg::IsValid's answer): inherited.
    // slot 2 (+0x08) MA 0x00192960 MAInputMsg::Post: a copy (0x38 bytes from
    // the "Moe\MoeMsg" pool in the original) of every field goes to the
    // queue.
    void post() override;

    std::int32_t device() const { return m_device; }
    void setDevice(std::int32_t device) { m_device = device; }
    const InputEvent& event() const { return m_event; }
    InputEvent& event() { return m_event; }

private:
    std::int32_t m_device = 0; // +0x18 the MAInput's device (1-4)
    InputEvent m_event;        // +0x1c
};

} // namespace ma::game
