#include "game/player/MAInputMsg.h"

#include <memory>

namespace ma::game {

// MA 0x00192870 MAInputMsg::MAInputMsg
MAInputMsg::MAInputMsg(engine::MoeMsgReceiver* receiver, engine::MoeMsgReceiver* sender)
    : MoeMsg(sender, receiver) {
    m_type = kType;
}

// MA 0x001928e0 MAInputMsg::~MAInputMsg (the event's destructor, MA
// 0x000117e0, is a no-op; then MoeMsg's)
MAInputMsg::~MAInputMsg() = default;

// MA 0x00192960 MAInputMsg::Post
void MAInputMsg::post() {
    engine::MoeMsgQueue::get().post(std::make_unique<MAInputMsg>(*this));
}

} // namespace ma::game
