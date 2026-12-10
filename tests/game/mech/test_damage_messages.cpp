// Unit G07: the damage and destroyed messages without game data: their
// constructors' values, Post's copy and the queue's delivery. Each test names
// the original function whose rule it checks.
#include "core/Pending.h"
#include "engine/moe/MoeMsg.h"
#include "game/mech/MAMessages.h"

#include <gtest/gtest.h>

#include <vector>

using namespace ma;
using namespace ma::game;
using engine::MoeMsg;
using engine::MoeMsgQueue;
using engine::MoeMsgReceiver;

namespace {

// A receiver that keeps what it was given (a corporal's message interface
// stands at +0x24 in the original; MoeMsgQueue::DispatchOne asks it slot 1,
// then hands it the message through slot 0).
struct Recorder final : MoeMsgReceiver {
    bool enabled = true;
    std::vector<MADamageMsg> damage;
    std::vector<MADestroyedMsg> destroyed;

    void handleMessage(MoeMsg& msg) override {
        if (const MADamageMsg* d = MADamageMsg::from(msg))
            damage.push_back(*d);
        if (const MADestroyedMsg* d = MADestroyedMsg::from(msg))
            destroyed.push_back(*d);
    }
    bool isExecuteEnabled() const override { return enabled; }
};

} // namespace

// MA 0x00188670 MADamageMsg::MADamageMsg(receiver, sender): MoeMsg's with the
// two swapped, type 0x65, an empty impact, not splash, direct.
TEST(G07Messages, DamageConstructor) {
    Recorder to;
    Recorder from;
    const MADamageMsg msg(&to, &from);
    EXPECT_EQ(msg.type(), 0x65);
    EXPECT_EQ(msg.receiver(), &to);
    EXPECT_EQ(msg.sender(), &from);
    EXPECT_EQ(msg.magic(), MoeMsg::kMagic);
    EXPECT_EQ(msg.marker(), MoeMsg::kAliveMarker);
    EXPECT_FALSE(msg.splash);
    EXPECT_TRUE(msg.direct);
    EXPECT_EQ(msg.impact.mass, 0.0f);
    EXPECT_EQ(msg.impact.amount, 0.0f);
    EXPECT_EQ(msg.impact.other, nullptr);
    EXPECT_EQ(msg.impact.contact, nullptr);
    // MA 0x00195180 MAMsg::IsValid (unit G28, pending): MoeMsg's check.
    EXPECT_TRUE(msg.isValid());
}

// MA 0x00186ed0 MADestroyedMsg::MADestroyedMsg: type 0x66, the flag at +0x18
// set, an empty impact.
TEST(G07Messages, DestroyedConstructor) {
    Recorder to;
    const MADestroyedMsg msg(&to, nullptr);
    EXPECT_EQ(msg.type(), 0x66);
    EXPECT_EQ(msg.receiver(), &to);
    EXPECT_EQ(msg.sender(), nullptr);
    EXPECT_TRUE(msg.flag18);
    EXPECT_EQ(msg.impact.mass, 0.0f);
    EXPECT_TRUE(msg.isValid());
    EXPECT_EQ(MADestroyedMsg::from(msg), &msg);
    EXPECT_EQ(MADamageMsg::from(msg), nullptr);
}

// MA 0x00188760 MADamageMsg::Send and MA 0x00186fc0 MADestroyedMsg::Post: a
// copy goes on the queue (the caller keeps its own); MoeMsgQueue::DispatchAll
// delivers the copies in order with every field, and drops the one whose
// receiver is not executing.
TEST(G07Messages, PostDispatchRoundTrip) {
    MoeMsgQueue& queue = MoeMsgQueue::get();
    queue.clear();
    Recorder target;
    Recorder attacker;
    Recorder asleep;
    asleep.enabled = false;

    MADamageMsg hit(&target, &attacker);
    hit.impact.amount = 37.5f;
    hit.impact.normal = Vec3{0.0f, 1.0f, 0.0f};
    hit.splash = true;
    hit.direct = false;
    hit.post();
    hit.impact.amount = 99.0f; // the queued copy keeps the values it was posted with

    MADestroyedMsg gone(&target, &attacker);
    gone.flag18 = false;
    gone.impact.mass = 12.0f;
    gone.post();

    MADamageMsg dropped(&asleep, &attacker);
    dropped.post();
    ASSERT_EQ(queue.size(), 3u);

    EXPECT_TRUE(queue.dispatchAll());
    EXPECT_TRUE(queue.empty());
    ASSERT_EQ(target.damage.size(), 1u);
    EXPECT_EQ(target.damage[0].impact.amount, 37.5f);
    EXPECT_EQ(target.damage[0].impact.normal, (Vec3{0.0f, 1.0f, 0.0f}));
    EXPECT_TRUE(target.damage[0].splash);
    EXPECT_FALSE(target.damage[0].direct);
    EXPECT_EQ(target.damage[0].sender(), &attacker);
    ASSERT_EQ(target.destroyed.size(), 1u);
    EXPECT_FALSE(target.destroyed[0].flag18);
    EXPECT_EQ(target.destroyed[0].impact.mass, 12.0f);
    EXPECT_TRUE(asleep.damage.empty()) << "a receiver without flag 0x800 never sees its message";
    EXPECT_EQ(hit.impact.amount, 99.0f);
}

// MoeMsgQueue::DispatchAll after a handler posted: the follow-up message is
// delivered in the same call, after those already queued (gameobj.md 7).
TEST(G07Messages, PostedByHandlerSameCall) {
    MoeMsgQueue& queue = MoeMsgQueue::get();
    queue.clear();
    struct Relay final : MoeMsgReceiver {
        MoeMsgReceiver* next = nullptr;
        int seen = 0;
        void handleMessage(MoeMsg& msg) override {
            ++seen;
            if (MADamageMsg::from(msg) != nullptr && next != nullptr) {
                MADestroyedMsg follow(next, this);
                follow.post();
            }
        }
        bool isExecuteEnabled() const override { return true; }
    };
    Recorder last;
    Relay relay;
    relay.next = &last;
    MADamageMsg(&relay, nullptr).post();
    MADamageMsg(&last, nullptr).post();
    EXPECT_TRUE(queue.dispatchAll());
    EXPECT_EQ(relay.seen, 1);
    EXPECT_EQ(last.damage.size(), 1u);
    EXPECT_EQ(last.destroyed.size(), 1u);
}
