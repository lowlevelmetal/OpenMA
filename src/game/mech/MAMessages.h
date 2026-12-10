#pragma once

// The damage and destroyed messages (unit G07; local/re/maps/gameobj.md 7,
// mech.md 6.1, vtables.md 7.8): MADamageMsg (type 0x65, vtable 0x00311628,
// 0x6c bytes) carries the impact that caused the damage and two flags;
// MADestroyedMsg (type 0x66, vtable 0x00311600, 0x6c bytes) follows when the
// damage destroyed the receiver, and also tells cameras, spawners and the
// network game. Both are built by the caller (receiver first, then sender,
// the reverse of MoeMsg's order), filled in, and posted: Post (slot 2) puts a
// copy on the message queue, which delivers it after the Execute pass to the
// receiver's MACorporal::OnMessage.
//
// Slot 1 of both vtables is MA 0x00195180 MAMsg::IsValid, which every MA
// message shares (unit G28): MoeMsg's magic check.

#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoeImpactInfo.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class MADamageMsg final : public engine::MoeMsg {
public:
    static constexpr std::int32_t kType = 0x65;

    // MA 0x00188670 MADamageMsg::MADamageMsg(receiver, sender): MoeMsg's with
    // the two swapped, an empty impact (MoeImpactInfo::InitFromBody(null)),
    // not splash, direct, type 0x65.
    MADamageMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender);
    // The same with the entities whose message interfaces (+0x24) the
    // original passes (OpenMA convenience).
    MADamageMsg(engine::MoeEntity* receiver, engine::MoeEntity* sender);
    MADamageMsg(const MADamageMsg&) = default;
    MADamageMsg& operator=(const MADamageMsg&) = default;

    // slot 0 (+0x00) MA 0x00188740 (scalar deleting), MA 0x001886e0 (the
    // destructor: the impact's no-op destructor, then MoeMsg's).
    ~MADamageMsg() override;
    // slot 1 (+0x04) MA 0x00195180 MAMsg::IsValid (unit G28).
    bool isValid() const override;
    // slot 2 (+0x08) MA 0x00188760 MADamageMsg::Send: a copy (0x6c bytes from
    // the "Moe\MoeMsg" pool in the original) with the marker, type, sender,
    // receiver, magic, impact and both flags goes on the queue.
    void post() override;

    // The message as a damage message: null when its type is not 0x65.
    static const MADamageMsg* from(const engine::MoeMsg& msg);

    engine::MoeImpactInfo impact; // +0x18
    bool splash = false;          // +0x68 (the splash amounts apply)
    bool direct = true;           // +0x69
};

class MADestroyedMsg final : public engine::MoeMsg {
public:
    static constexpr std::int32_t kType = 0x66;

    // MA 0x00186ed0 MADestroyedMsg::MADestroyedMsg(receiver, sender): MoeMsg's
    // with the two swapped, the flag at +0x18 set, an empty impact, type 0x66.
    MADestroyedMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender);
    MADestroyedMsg(engine::MoeEntity* receiver, engine::MoeEntity* sender);
    MADestroyedMsg(const MADestroyedMsg&) = default;
    MADestroyedMsg& operator=(const MADestroyedMsg&) = default;

    // slot 0 (+0x00) MA 0x00186fa0 MADestroyedMsg::ScalarDeletingDtor, MA
    // 0x00186f40 MADestroyedMsg::~MADestroyedMsg.
    ~MADestroyedMsg() override;
    // slot 1 (+0x04) MA 0x00195180 MAMsg::IsValid (unit G28).
    bool isValid() const override;
    // slot 2 (+0x08) MA 0x00186fc0 MADestroyedMsg::Post: a copy with the
    // marker, type, sender, receiver, magic, flag and impact goes on the
    // queue.
    void post() override;

    // The message as a destroyed message: null when its type is not 0x66.
    static const MADestroyedMsg* from(const engine::MoeMsg& msg);

    bool flag18 = true;           // +0x18 (MACorporal::OnDestroyedMessage spawns the effects only when set)
    engine::MoeImpactInfo impact; // +0x1c
};

} // namespace ma::game
