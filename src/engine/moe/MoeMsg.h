#pragma once

// The Moe message queue (local/re/maps/gameobj.md 7, vtables.md 7.8).
//
// A message (MoeMsg, vtable 0x002eda08, 3 slots) carries a type, a sender and
// a receiver: the message interface (+0x24) of an entity, or a MoeSystem.
// Each message class's Post (slot 2) copies the message (in the original from
// the "Moe\MoeMsg" pool) and hands the copy to the queue; the caller keeps
// its own. The queue (the static object 0x003685e0) is a FIFO that
// MoeMsgQueue::DispatchAll empties once per frame after the Execute pass:
// messages posted by a handler are delivered in the same call, after those
// already queued, and a receiver whose IsExecuteEnabled is false (no flag
// 0x800) never sees its messages.

#include "engine/moe/MoeInterfaces.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>

namespace ma::engine {

class MoeMsg {
public:
    // +0x14: the value MA 0x000716c0 MoeMsg::IsValid checks.
    static constexpr std::uint32_t kMagic = 0x44ab0817;
    // +0x04: written by the constructor (a NaN bit pattern) and replaced by
    // the destructor; Post copies it.
    static constexpr std::uint32_t kAliveMarker = 0x7f800001;
    static constexpr std::uint32_t kDeadMarker = 0x807fffff;

    // MA 0x000716d0 MoeMsg::MoeMsg(sender, receiver): type 0. (The MA message
    // classes take (receiver, sender) and pass them on swapped.)
    MoeMsg(MoeMsgReceiver* sender, MoeMsgReceiver* receiver);
    MoeMsg(const MoeMsg&) = default;
    MoeMsg& operator=(const MoeMsg&) = default;

    // slot 0 (+0x00) MA 0x00071710 (scalar deleting), 0x00071700 (the
    // destructor: the marker becomes 0x807fffff).
    virtual ~MoeMsg();
    // slot 1 (+0x04) MA 0x000716c0 MoeMsg::IsValid: the magic is intact.
    virtual bool isValid() const;
    // slot 2 (+0x08) Post: _purecall in the base. A message class puts a copy
    // of itself on the queue (MoeMsgQueue::post).
    virtual void post() = 0;

    // MA 0x000716a0 MoeMsg::IsEngineType: the type is in 1..100 (the engine's
    // range; the game's messages are 0x65 and up).
    bool isEngineType() const;

    // +0x08, read and written through the folded "+8" accessors
    // (MA 0x00071640, 0x00071650).
    std::int32_t type() const { return m_type; }
    void setType(std::int32_t type) { m_type = type; }
    MoeMsgReceiver* sender() const { return m_sender; }
    // MA 0x00071670 (the folded "+0xc" setter): MAMech::OnDestroyedMsg, and
    // MAFlyer and MAVehicle (unit G10), keep a destroyed message with
    // themselves as its sender.
    void setSender(MoeMsgReceiver* sender) { m_sender = sender; }
    // +0x10, read through the folded "+0x10" getter MA 0x00071680 and
    // written through the folded setter MA 0x00071690 (MAPlayer forwards a
    // camera message to its vehicle with it).
    MoeMsgReceiver* receiver() const { return m_receiver; }
    void setReceiver(MoeMsgReceiver* receiver) { m_receiver = receiver; }
    std::uint32_t marker() const { return m_marker; }
    std::uint32_t magic() const { return m_magic; }

protected:
    std::uint32_t m_marker = kAliveMarker; // +0x04
    std::int32_t m_type = 0;               // +0x08
    MoeMsgReceiver* m_sender = nullptr;    // +0x0c
    MoeMsgReceiver* m_receiver = nullptr;  // +0x10
    std::uint32_t m_magic = kMagic;        // +0x14
};

class MoeMsgQueue {
public:
    // The hook DispatchOne calls for engine-range messages (+0x30; nothing in
    // retail sets it).
    using Hook = void (*)(MoeMsg& msg);

    // MA 0x0006f360 MoeMsgQueue::MoeMsgQueue: the marker, an empty deque
    // (MA 0x0006f0c0 sizes its map for 0 elements), count 0, no hook.
    MoeMsgQueue();
    // MA 0x0006f3d0 MoeMsgQueue::~MoeMsgQueue: Clear, the deque freed (MA
    // 0x0006f040), the marker replaced (also MA 0x0006efb0, which the
    // constructor's and destructor's unwinding call).
    ~MoeMsgQueue();
    MoeMsgQueue(const MoeMsgQueue&) = delete;
    MoeMsgQueue& operator=(const MoeMsgQueue&) = delete;

    // MA 0x0006b900 MoeMsgQueue::Get: the queue (the static 0x003685e0,
    // constructed by the static initialiser of slot 42).
    static MoeMsgQueue& get();
    // MA 0x00234620 StaticInit_Object_3685e0: constructs the queue (again).
    static void constructGlobal();

    // MA 0x0006f230 MoeMsgQueue::Post: appends a message the queue then owns.
    void post(std::unique_ptr<MoeMsg> msg);
    // MA 0x0006f2f0 MoeMsgQueue::DispatchOne: the front message, when valid,
    // goes to its receiver if the receiver is there and answers
    // IsExecuteEnabled; an engine-range message also goes to the hook. The
    // message is then deleted (MA 0x0006f1d0 MoeMsgQueue::PopFront). Answers
    // false when the message's type was 1. The queue must not be empty.
    bool dispatchOne();
    // MA 0x0006f420 MoeMsgQueue::DispatchAll: DispatchOne until the queue is
    // empty; false when any message had type 1.
    bool dispatchAll();
    // MA 0x0006f270 MoeMsgQueue::Clear: every message deleted, front first.
    void clear();
    // MA 0x0006f1d0 MoeMsgQueue::PopFront: deletes the front message.
    void popFront();

    std::size_t size() const { return m_queue.size(); } // +0x2c
    bool empty() const { return m_queue.empty(); }
    const MoeMsg* front() const { return m_queue.empty() ? nullptr : m_queue.front().get(); }
    Hook hook() const { return m_hook; }
    void setHook(Hook fn) { m_hook = fn; }
    std::uint32_t marker() const { return m_marker; }

private:
    std::uint32_t m_marker = MoeMsg::kAliveMarker; // +0x00
    std::deque<std::unique_ptr<MoeMsg>> m_queue;   // +0x04 .. +0x2c (STLport deque, count)
    Hook m_hook = nullptr;                         // +0x30
};

} // namespace ma::engine
