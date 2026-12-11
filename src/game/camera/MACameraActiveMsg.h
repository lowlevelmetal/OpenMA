#pragma once

// MACameraActiveMsg (vtable 0x00311aa4, 3 slots, 0x1c bytes, type 0x68;
// local/re/maps/camera.md 2): what a camera posts to its parent when its view
// is enabled or disabled (MACamera::EnableView, DisableView). MAPlayer's
// handler (MA 0x000d3140) records the camera as the player's active one.
//
// Slot 1 is MA 0x00195180 MAMsg::IsValid, the slot every MA message shares.

#include "game/mission/triggers/MAMsg.h"

#include <cstdint>

namespace ma::game {

class MACameraActiveMsg final : public MAMsg {
public:
    static constexpr std::int32_t kType = 0x68;

    // MA 0x00192610 MACameraActiveMsg::MACameraActiveMsg(receiver, sender):
    // MoeMsg's with the two swapped, then the type 0x68 (through the folded
    // "+8" setter MA 0x00071650). The flag is not set by the constructor (its
    // callers set it; OpenMA: false).
    MACameraActiveMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender);
    MACameraActiveMsg(const MACameraActiveMsg&) = default;
    MACameraActiveMsg& operator=(const MACameraActiveMsg&) = default;

    // slot 0 (+0x00) MA 0x00192680 (unnamed: the scalar deleting destructor),
    // MA 0x00192670 MACameraActiveMsg::~MACameraActiveMsg (MoeMsg's).
    ~MACameraActiveMsg() override;
    // slot 2 (+0x08) MA 0x001926a0 MACameraActiveMsg::Post: a new message
    // (0x1c bytes from the "Moe\MoeMsg" pool, made with no receiver or
    // sender) takes this one's marker, type, sender, receiver, magic and flag
    // (+0x04..+0x18) and goes to the queue. The original answers true.
    void post() override;

    // The message as a camera message: null when its type is not 0x68.
    static const MACameraActiveMsg* from(const engine::MoeMsg& msg);

    bool active = false; // +0x18 the view was enabled (true) or disabled
};

} // namespace ma::game
