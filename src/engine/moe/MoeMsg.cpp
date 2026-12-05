#include "engine/moe/MoeMsg.h"

#include <optional>

namespace ma::engine {
namespace {

// The static object 0x003685e0.
std::optional<MoeMsgQueue>& globalQueue() {
    static std::optional<MoeMsgQueue> queue;
    return queue;
}

} // namespace

// MA 0x000716d0 MoeMsg::MoeMsg
MoeMsg::MoeMsg(MoeMsgReceiver* sender, MoeMsgReceiver* receiver) : m_sender(sender), m_receiver(receiver) {}

// MA 0x00071700 (the destructor)
MoeMsg::~MoeMsg() {
    m_marker = kDeadMarker;
}

// MA 0x000716c0 MoeMsg::IsValid
bool MoeMsg::isValid() const {
    return m_magic == kMagic;
}

// MA 0x000716a0 MoeMsg::IsEngineType
bool MoeMsg::isEngineType() const {
    return m_type >= 1 && m_type <= 100;
}

// MA 0x0006f360 MoeMsgQueue::MoeMsgQueue
MoeMsgQueue::MoeMsgQueue() = default;

// MA 0x0006f3d0 MoeMsgQueue::~MoeMsgQueue
MoeMsgQueue::~MoeMsgQueue() {
    clear();
    m_marker = MoeMsg::kDeadMarker; // MA 0x0006efb0
}

// MA 0x0006b900 MoeMsgQueue::Get. Used before the static initialiser ran,
// the queue is constructed then (as the static initialiser leaves it).
MoeMsgQueue& MoeMsgQueue::get() {
    auto& queue = globalQueue();
    if (!queue)
        queue.emplace();
    return *queue;
}

// MA 0x00234620 StaticInit_Object_3685e0: MoeMsgQueue::MoeMsgQueue on the
// static object (and its destructor registered with atexit, MA 0x00238000,
// which the port's object lifetime replaces). Run again (a relaunch), the
// queue is made anew.
void MoeMsgQueue::constructGlobal() {
    auto& queue = globalQueue();
    queue.reset();
    queue.emplace();
}

// MA 0x0006f230 MoeMsgQueue::Post
void MoeMsgQueue::post(std::unique_ptr<MoeMsg> msg) {
    m_queue.push_back(std::move(msg));
}

// MA 0x0006f2f0 MoeMsgQueue::DispatchOne. The type is read first; messages a
// handler posts go to the back and leave the front in place.
bool MoeMsgQueue::dispatchOne() {
    MoeMsg& msg = *m_queue.front();
    const std::int32_t type = msg.type();
    if (msg.isValid()) {
        MoeMsgReceiver* receiver = msg.receiver();
        if (receiver && receiver->isExecuteEnabled())
            receiver->handleMessage(msg);
        if (msg.isEngineType() && m_hook)
            m_hook(msg);
    }
    popFront();
    return type != 1;
}

// MA 0x0006f420 MoeMsgQueue::DispatchAll
bool MoeMsgQueue::dispatchAll() {
    bool sawTypeOne = false;
    while (!m_queue.empty()) {
        if (!dispatchOne())
            sawTypeOne = true;
    }
    return !sawTypeOne;
}

// MA 0x0006f270 MoeMsgQueue::Clear
void MoeMsgQueue::clear() {
    while (!m_queue.empty())
        popFront();
}

// MA 0x0006f1d0 MoeMsgQueue::PopFront: the message deleted (its slot 0 with
// 1), then the front advanced (the deque's node freed when emptied).
void MoeMsgQueue::popFront() {
    m_queue.front().reset();
    m_queue.pop_front();
}

} // namespace ma::engine
