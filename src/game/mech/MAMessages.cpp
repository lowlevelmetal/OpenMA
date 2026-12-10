#include "game/mech/MAMessages.h"

#include "engine/moe/MoeEntity.h"
#include "game/mech/G07Pending.h"

#include <memory>

namespace ma::game {

namespace pending = g07_pending;

namespace {

engine::MoeMsgReceiver* receiverOf(engine::MoeEntity* entity) {
    return entity ? static_cast<engine::MoeMsgReceiver*>(entity) : nullptr;
}

} // namespace

// --- MADamageMsg -------------------------------------------------------------------------------

// MA 0x00188670 MADamageMsg::MADamageMsg
MADamageMsg::MADamageMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender)
    : engine::MoeMsg(sender, receiver) {
    impact.initFromBody(nullptr); // MA 0x0021b030
    splash = false;
    direct = true;
    setType(kType);
}

MADamageMsg::MADamageMsg(engine::MoeEntity* receiver, engine::MoeEntity* sender)
    : MADamageMsg(receiverOf(receiver), receiverOf(sender)) {}

// MA 0x001886e0, MA 0x00188740 (scalar deleting)
MADamageMsg::~MADamageMsg() = default;

// MA 0x00195180 MAMsg::IsValid
bool MADamageMsg::isValid() const {
    return pending::MAMsg_isValid(*this);
}

// MA 0x00188760 MADamageMsg::Send
void MADamageMsg::post() {
    // The copy keeps the marker, type, sender, receiver and magic (a member
    // copy here), the impact and both flags.
    engine::MoeMsgQueue::get().post(std::make_unique<MADamageMsg>(*this));
}

const MADamageMsg* MADamageMsg::from(const engine::MoeMsg& msg) {
    return msg.type() == kType ? static_cast<const MADamageMsg*>(&msg) : nullptr;
}

// --- MADestroyedMsg ----------------------------------------------------------------------------

// MA 0x00186ed0 MADestroyedMsg::MADestroyedMsg
MADestroyedMsg::MADestroyedMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender)
    : engine::MoeMsg(sender, receiver) {
    flag18 = true;
    impact.initFromBody(nullptr); // MA 0x0021b030
    setType(kType);
}

MADestroyedMsg::MADestroyedMsg(engine::MoeEntity* receiver, engine::MoeEntity* sender)
    : MADestroyedMsg(receiverOf(receiver), receiverOf(sender)) {}

// MA 0x00186f40 MADestroyedMsg::~MADestroyedMsg, MA 0x00186fa0 (scalar
// deleting)
MADestroyedMsg::~MADestroyedMsg() = default;

// MA 0x00195180 MAMsg::IsValid
bool MADestroyedMsg::isValid() const {
    return pending::MAMsg_isValid(*this);
}

// MA 0x00186fc0 MADestroyedMsg::Post
void MADestroyedMsg::post() {
    engine::MoeMsgQueue::get().post(std::make_unique<MADestroyedMsg>(*this));
}

const MADestroyedMsg* MADestroyedMsg::from(const engine::MoeMsg& msg) {
    return msg.type() == kType ? static_cast<const MADestroyedMsg*>(&msg) : nullptr;
}

} // namespace ma::game
