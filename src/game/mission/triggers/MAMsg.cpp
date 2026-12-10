#include "game/mission/triggers/MAMsg.h"

#include <memory>

namespace ma::game {

// MA 0x00195180 MAMsg::IsValid
bool MAMsg::isValid() const {
    return MoeMsg::isValid(); // MA 0x000716c0
}

// MA 0x00195110 MATriggerMsg::MATriggerMsg
MATriggerMsg::MATriggerMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender)
    : MAMsg(sender, receiver) {
    setType(kType); // MA 0x00071650
}

// MA 0x00195190 (scalar deleting), MA 0x00195170 (the destructor)
MATriggerMsg::~MATriggerMsg() = default;

// MA 0x001951b0 MATriggerMsg::Post. OpenMA: the C++ allocator instead of the
// "Moe\MoeMsg" pool (memory only); the copy takes the five fields as the
// original's member-wise copy does.
void MATriggerMsg::post() {
    engine::MoeMsgQueue::get().post(std::make_unique<MATriggerMsg>(*this)); // MA 0x0006b900, 0x0006f230
}

} // namespace ma::game
