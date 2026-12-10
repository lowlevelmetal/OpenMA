#pragma once

// The game's Moe messages (local/re/maps/vtables.md 7.8, gameobj.md 7).
//
// MAMsg is the slot every MA message class shares: MA 0x00195180
// MAMsg::IsValid fills slot 1 of MADamageMsg, MADestroyedMsg, MAInputMsg,
// MACameraActiveMsg and MATriggerMsg. The original has no MAMsg class of its
// own (each message class derives from MoeMsg and names the shared body);
// OpenMA gives the shared slot a class so that those classes derive from it.
//
// MATriggerMsg (vtable 0x00311e1c, 3 slots, 0x18 bytes, type 0x6a) is what a
// fired trigger posts to each of its targets (MATrigger slot 22): the sender
// is the trigger's message interface (+0x24), the receiver the target's.

#include "engine/moe/MoeMsg.h"

#include <cstdint>

namespace ma::game {

class MAMsg : public engine::MoeMsg {
public:
    // slot 1 (+0x04) MA 0x00195180 MAMsg::IsValid: MoeMsg's answer (MA
    // 0x000716c0, the magic is intact) as a bool.
    bool isValid() const override;

protected:
    MAMsg(engine::MoeMsgReceiver* sender, engine::MoeMsgReceiver* receiver) : MoeMsg(sender, receiver) {}
    MAMsg(const MAMsg&) = default;
    MAMsg& operator=(const MAMsg&) = default;
};

class MATriggerMsg : public MAMsg {
public:
    // The message type the constructor sets (+0x08).
    static constexpr std::int32_t kType = 0x6a;

    // MA 0x00195110 MATriggerMsg::MATriggerMsg(receiver, sender): MoeMsg's
    // constructor with the two swapped, then the type 0x6a (through the
    // folded "+8" setter MA 0x00071650).
    MATriggerMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender);
    MATriggerMsg(const MATriggerMsg&) = default;
    MATriggerMsg& operator=(const MATriggerMsg&) = default;

    // slot 0 (+0x00) MA 0x00195190 (scalar deleting), MA 0x00195170 (the
    // destructor: MoeMsg's, MA 0x00071700).
    ~MATriggerMsg() override;
    // slot 2 (+0x08) MA 0x001951b0 MATriggerMsg::Post: a new MATriggerMsg
    // (0x18 bytes from the "Moe\MoeMsg" pool, made with no receiver or
    // sender) takes this message's marker, type, sender, receiver and magic
    // (+0x04..+0x14) and goes to the queue (MoeMsgQueue::Get, Post). The
    // original answers true.
    void post() override;
};

} // namespace ma::game
