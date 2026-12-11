#include "game/camera/MACameraActiveMsg.h"

#include <memory>

namespace ma::game {

// MA 0x00192610 MACameraActiveMsg::MACameraActiveMsg
MACameraActiveMsg::MACameraActiveMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender)
    : MAMsg(sender, receiver) {
    setType(kType); // MA 0x00071650
}

// MA 0x00192670 MACameraActiveMsg::~MACameraActiveMsg, MA 0x00192680 (scalar
// deleting)
MACameraActiveMsg::~MACameraActiveMsg() = default;

// MA 0x001926a0 MACameraActiveMsg::Post. OpenMA: the C++ allocator instead of
// the "Moe\MoeMsg" pool, as the other message classes.
void MACameraActiveMsg::post() {
    engine::MoeMsgQueue::get().post(std::make_unique<MACameraActiveMsg>(*this));
}

const MACameraActiveMsg* MACameraActiveMsg::from(const engine::MoeMsg& msg) {
    return msg.type() == kType ? static_cast<const MACameraActiveMsg*>(&msg) : nullptr;
}

} // namespace ma::game
