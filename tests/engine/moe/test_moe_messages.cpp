// The Moe message queue (MA 0x0006f230 Post, 0x0006f2f0 DispatchOne,
// 0x0006f420 DispatchAll, 0x0006f270 Clear; local/re/maps/gameobj.md 7):
// FIFO delivery, messages posted by a handler delivered in the same
// DispatchAll after those already queued, receivers without flag 0x800
// skipped, type 1 reported.
#include "MoeTestSupport.h"
#include "engine/moe/MoeMsg.h"
#include "engine/moe/MoeSystem.h"

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

std::vector<std::string>* g_log = nullptr;

class TestMsg : public MoeMsg {
public:
    TestMsg(MoeMsgReceiver* receiver, int type, std::string text)
        : MoeMsg(nullptr, receiver), m_text(std::move(text)) {
        setType(type);
    }
    void post() override { MoeMsgQueue::get().post(std::make_unique<TestMsg>(*this)); }
    const std::string& text() const { return m_text; }
    void breakMagic() { m_magic = 0; }

private:
    std::string m_text;
};

// An entity that logs its messages and, for "ping", posts "pong" to itself.
class Listener : public MoeEntity {
public:
    void handleMessage(MoeMsg& msg) override {
        const auto& m = static_cast<TestMsg&>(msg);
        if (g_log)
            g_log->push_back(description() + ":" + m.text());
        if (m.text() == "ping")
            TestMsg(this, 0x70, "pong").post();
    }
};

class MoeMessages : public ::testing::Test {
protected:
    void SetUp() override {
        MoeMsgQueue::constructGlobal();
        g_log = &log;
        a.setDescription("a");
        b.setDescription("b");
        a.setExecuteEnabled(true);
        b.setExecuteEnabled(true);
    }
    void TearDown() override {
        MoeMsgQueue::get().clear();
        g_log = nullptr;
    }

    std::vector<std::string> log;
    Listener a;
    Listener b;
};

TEST_F(MoeMessages, ConstructorAndValidity) {
    TestMsg m(&a, 0x65, "x");
    EXPECT_EQ(m.marker(), MoeMsg::kAliveMarker);
    EXPECT_EQ(m.magic(), 0x44ab0817u);
    EXPECT_TRUE(m.isValid());
    EXPECT_EQ(m.receiver(), &a);
    EXPECT_EQ(m.sender(), nullptr);
    EXPECT_FALSE(m.isEngineType());
    m.setType(100);
    EXPECT_TRUE(m.isEngineType());
    m.setType(0);
    EXPECT_FALSE(m.isEngineType());
}

TEST_F(MoeMessages, RepostsAreDeliveredInTheSameCallAfterTheQueue) {
    TestMsg(&a, 0x70, "ping").post();
    TestMsg(&b, 0x70, "one").post();
    EXPECT_EQ(MoeMsgQueue::get().size(), 2u);
    EXPECT_TRUE(log.empty()) << "nothing is delivered before DispatchAll";
    EXPECT_TRUE(MoeMsgQueue::get().dispatchAll());
    EXPECT_EQ(log, (std::vector<std::string>{"a:ping", "b:one", "a:pong"}));
    EXPECT_TRUE(MoeMsgQueue::get().empty());
}

TEST_F(MoeMessages, InactiveReceiversDropTheirMessages) {
    b.setExecuteEnabled(false);
    TestMsg(&b, 0x70, "lost").post();
    TestMsg(nullptr, 0x70, "nobody").post();
    TestMsg broken(&a, 0x70, "broken");
    broken.breakMagic();
    broken.post();
    TestMsg(&a, 0x70, "kept").post();
    MoeMsgQueue::get().dispatchAll();
    EXPECT_EQ(log, std::vector<std::string>{"a:kept"});
    EXPECT_TRUE(MoeMsgQueue::get().empty());
}

// A type-1 message makes DispatchAll answer false (still delivering all).
TEST_F(MoeMessages, TypeOneIsReported) {
    TestMsg(&a, 1, "quit").post();
    TestMsg(&b, 0x70, "after").post();
    EXPECT_FALSE(MoeMsgQueue::get().dispatchAll());
    EXPECT_EQ(log, (std::vector<std::string>{"a:quit", "b:after"}));
}

// The hook sees engine-range messages, valid ones only, whether delivered
// or not.
TEST_F(MoeMessages, HookSeesEngineTypes) {
    static int hooked = 0;
    hooked = 0;
    MoeMsgQueue::get().setHook([](MoeMsg&) { ++hooked; });
    b.setExecuteEnabled(false);
    TestMsg(&b, 5, "engine").post();
    TestMsg(&a, 0x70, "game").post();
    MoeMsgQueue::get().dispatchAll();
    EXPECT_EQ(hooked, 1);
    MoeMsgQueue::get().setHook(nullptr);
}

// MoeSystem::Execute: the Execute pass on active entities, then the queue,
// then the deferred deletes.
TEST_F(MoeMessages, SystemExecuteRunsPassThenQueueThenDeletes) {
    test::registerMoeRuntime();
    struct Counter : MoeEntity {
        void execute(std::uint32_t dtMs) override {
            if (g_log)
                g_log->push_back(description() + ":execute " + std::to_string(dtMs));
        }
    };
    MoeSystem system;
    ASSERT_TRUE(system.createLibrary());
    MoeEntityLibrary& lib = *system.library();
    MoeEntity* root = lib.createEntity(classId("MoeEntity"));
    lib.setRoot(root);
    root->setExecuteEnabled(true);
    MoeEntity* victim = lib.createEntity(classId("MoeEntity"));
    victim->setUid(0x201);
    lib.registerUid(*victim);
    victim->attachTo(root, true);
    // Entities of the test's own class, owned by the test: the pass only
    // needs the tree. They leave it before the library goes.
    Counter on;
    on.setDescription("on");
    on.setExecuteEnabled(true);
    Counter off;
    off.setDescription("off");
    on.attachTo(root, true);
    off.attachTo(root, true);
    TestMsg(&a, 0x70, "msg").post();
    victim->setPendingDelete(true);

    EXPECT_TRUE(system.execute(33, 0, &MoeSystem::executeEnabledFilter));
    EXPECT_EQ(log, (std::vector<std::string>{"on:execute 33", "a:msg"}));
    EXPECT_EQ(lib.findByUid(0x201, true), nullptr) << "deleted at the end";
    EXPECT_EQ(root->child(), &on);
    on.unlink();
    off.unlink();
}

} // namespace
