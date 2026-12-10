// Unit E11: the effects manager, the sequencer and its clock on synthetic
// .cfx files (docs/parity/E11-fx-sequencer.md). The emitters, controllers
// and modules are unit E12's and still pending, so the sequencers here have
// none (null entries); what is checked is the script: chunks, events,
// tracks, timed events, parameter lists, bindings, the clock and the
// manager's lists. No retail data needed.
#include "TestData.h"
#include "core/File.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/Clock.h"
#include "engine/fx/Manager.h"
#include "engine/fx/Sequencer.h"
#include "engine/fx/SequencerInterfaces.h"
#include "engine/scene/SceneNode.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::mgfx;

namespace {

struct CfxBuilder {
    std::vector<std::byte> out;
    void u32(std::uint32_t v) { raw(&v, 4); }
    void u16(std::uint16_t v) { raw(&v, 2); }
    void u8(std::uint8_t v) { raw(&v, 1); }
    void f32(float v) { raw(&v, 4); }
    void raw(const void* p, std::size_t n) {
        const auto* b = static_cast<const std::byte*>(p);
        out.insert(out.end(), b, b + n);
    }
    void chunk(std::uint32_t type, std::uint32_t size) {
        u32(type);
        u32(size);
    }
    void param(std::uint16_t id, std::uint8_t kind, std::uint8_t index, float value) {
        u16(id);
        u8(kind);
        u8(index);
        f32(value);
    }
    struct Action {
        std::uint8_t action;
        std::uint8_t toController;
        std::uint16_t list;
        std::uint32_t index;
    };
    void track(std::uint32_t event, const std::vector<Action>& actions) {
        chunk(5, static_cast<std::uint32_t>(4 + 8 * actions.size()));
        u32(event);
        for (const Action& a : actions) {
            u8(a.action);
            u8(a.toController);
            u16(a.list);
            u32(a.index);
        }
    }
};

// Two emitters, three controllers, timed events {100 ms: 2} and {300 ms: 9},
// two names, two parameter lists (the first binds controller 1 and reads
// input slot 2), and the tracks 0 -> fire 5, 5 -> apply list 1 to emitter 0
// and fire 6, 9 -> fire 2.
std::vector<std::byte> sampleCfx() {
    CfxBuilder b;
    b.u32(0x101);
    b.chunk(2, 8);
    b.u16(1);
    b.u16(0);
    b.u16(1);
    b.u16(1);
    b.chunk(1, 12);
    b.u16(0);
    b.u16(1);
    b.u16(0);
    b.u16(2);
    b.u16(0);
    b.u16(0);
    b.chunk(3, 16);
    b.u32(100);
    b.u32(2);
    b.u32(300);
    b.u32(9);
    const char names[] = "a.mat\0b.node\0";
    b.chunk(0x45, sizeof(names) - 1);
    b.raw(names, sizeof(names) - 1);
    b.chunk(4, 16);
    b.param(0x10, 1, 1, 0.0f);
    b.param(0x01, 2, 2, 0.0f);
    b.chunk(4, 8);
    b.param(0x00, 0, 0, 5.0f);
    b.track(0, {{1, 0, 0, 5}});
    b.track(5, {{0, 0, 1, 0}, {1, 0, 0, 6}});
    b.track(9, {{1, 0, 0, 2}});
    return std::move(b.out);
}

// Records the events a sequencer tells its listeners.
struct EventLog : SequencerListener {
    virtual ~EventLog() = default;
    std::vector<std::int32_t> events;
    void onSequencerEvent(std::int32_t event, std::int32_t a, std::int32_t b, std::int32_t c) override {
        EXPECT_EQ(a, 0);
        EXPECT_EQ(b, 0);
        EXPECT_EQ(c, 0);
        events.push_back(event);
    }
};

// Records what a sequencer sets and binds.
struct Target : ParameterInterface {
    virtual ~Target() = default;
    struct Set {
        std::uint32_t id;
        float value;
        const float* where;
    };
    std::vector<Set> sets;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> binds;
    std::int32_t queryInterface(const std::int32_t*, void** out) override {
        *out = this;
        return 0;
    }
    std::int32_t getParameter(std::uint32_t, float* out) override {
        *out = 0.0f;
        return 0;
    }
    std::int32_t setParameter(std::uint32_t id, const float* value) override {
        sets.push_back({id, *value, value});
        return 0;
    }
    // As the emitters: only parameters below 0x10 are driven by the sequencer.
    bool bindController(std::uint32_t id, std::uint32_t index) override {
        binds.emplace_back(id, index);
        return id < 0x10;
    }
};

class FxSequencer : public ::testing::Test {
protected:
    void SetUp() override { gameTimer().reset(1.0); } // 1000 ms
    void TearDown() override { gameTimer().reset(0.0); }
    // One game frame of `seconds` (whole milliseconds as binary fractions).
    static void frame(double seconds) { gameTimer().step(seconds, 0.0); }
};

} // namespace

// MA 0x0005fee0 Clock::Clock, 0x0005fe40 Reset, 0x0005fec0 Start, 0x0005fe60
// Update, 0x0005fe10 GetElapsedMs.
TEST_F(FxSequencer, ClockCountsTheGameTimersMilliseconds) {
    Clock clock;
    EXPECT_EQ(clock.state(), Clock::kStopped);
    EXPECT_EQ(clock.now(), 1000u);
    EXPECT_EQ(clock.previous(), 1000u);
    EXPECT_EQ(clock.startTime(), 1000u);
    frame(0.125);
    clock.update(); // stopped: everything 0
    EXPECT_EQ(clock.now(), 0u);
    EXPECT_EQ(clock.startTime(), 0u);
    clock.start(); // at 1125
    EXPECT_EQ(clock.state(), Clock::kRunning);
    EXPECT_EQ(clock.startTime(), 1125u);
    frame(0.125);
    clock.update();
    EXPECT_EQ(clock.previous(), 1125u);
    EXPECT_EQ(clock.now(), 1250u);
    EXPECT_EQ(clock.elapsedMs(), 125u);
    frame(0.0625); // 62 ms
    clock.update();
    EXPECT_EQ(clock.elapsedMs(), 187u);
    clock.reset();
    EXPECT_EQ(clock.state(), Clock::kStopped);
    EXPECT_EQ(clock.elapsedMs(), 0u);
}

// MA 0x0005cab0 Manager::Manager, 0x0005ca30 RegisterModule
TEST_F(FxSequencer, ModulesRegisterOncePerSlot) {
    Manager manager;
    for (std::size_t i = 0; i < Manager::kModuleSlots; ++i)
        EXPECT_EQ(manager.module(static_cast<std::uint8_t>(i)), nullptr);
    // Modules are unit E12's; only their addresses matter here.
    int a = 0, b = 0;
    auto* first = reinterpret_cast<Module*>(&a);
    auto* second = reinterpret_cast<Module*>(&b);
    EXPECT_EQ(manager.registerModule(nullptr, 1), 0);
    EXPECT_EQ(manager.module(1), nullptr);
    manager.registerModule(first, 1);
    manager.registerModule(second, 1); // the slot is taken
    EXPECT_EQ(manager.module(1), first);
    manager.registerModule(second, 0);
    EXPECT_EQ(manager.module(0), second);
}

// MA 0x0005fd70 Sequencer::Load, 0x0005f820 LoadChunk: the records, the
// caches sized by the names, the input slots, then event 0 (track 0 fires
// 5, whose track fires 6).
TEST_F(FxSequencer, LoadMakesTheScriptAndFiresEventZero) {
    Manager manager;
    Sequencer seq(&manager);
    seq.load(sampleCfx());
    ASSERT_EQ(seq.emitterTypes().size(), 2u);
    EXPECT_EQ(seq.emitterTypes()[1].module, 1u);
    EXPECT_EQ(seq.emitterTypes()[1].type, 1u);
    EXPECT_EQ(seq.emitters().size(), 2u); // no module: null emitters
    EXPECT_EQ(seq.emitterCount(), 2);
    ASSERT_EQ(seq.controllerTypes().size(), 3u);
    EXPECT_EQ(seq.controllerTypes()[1].type, 2u);
    ASSERT_EQ(seq.controllers().size(), 3u);
    EXPECT_TRUE(seq.controllers()[0].bindings.empty());
    ASSERT_EQ(seq.timedEvents().size(), 2u);
    EXPECT_EQ(seq.timedEvents()[0].timeMs, 100u);
    EXPECT_EQ(seq.timedEvents()[0].eventId, 2u);
    EXPECT_FALSE(seq.timedEvents()[0].fired);
    ASSERT_EQ(seq.timedEventRecords().size(), 2u);
    EXPECT_EQ(seq.timedEventRecords()[1].eventId, 9u); // kept the other way round
    EXPECT_EQ(seq.timedEventRecords()[1].timeMs, 300u);
    EXPECT_EQ(seq.strings(), (std::vector<std::string>{"a.mat", "b.node"}));
    EXPECT_EQ(seq.models().size(), 2u);
    EXPECT_EQ(seq.materials().size(), 2u);
    EXPECT_EQ(seq.paramLists().size(), 2u);
    EXPECT_EQ(seq.tracks().size(), 3u);
    EXPECT_EQ(seq.slots().size(), 3u); // kind-2 index 2
    EXPECT_EQ(seq.clock().state(), Clock::kStopped);
    EXPECT_FALSE(seq.isStopping());
    EXPECT_FALSE(seq.isFinished());
    EXPECT_EQ(seq.getEmitter(5), nullptr);
    EXPECT_EQ(seq.getController(-1), nullptr);
}

// MA 0x0005fd70: another version loads nothing and fires nothing.
TEST_F(FxSequencer, OtherVersionsLoadNothing) {
    CfxBuilder b;
    b.u32(0x100);
    b.track(0, {{1, 0, 0, 2}});
    Manager manager;
    Sequencer seq(&manager);
    seq.load(b.out);
    EXPECT_TRUE(seq.tracks().empty());
    EXPECT_FALSE(seq.isStopping());
}

// MA 0x0005cf20 Start, 0x0005cbe0 Manager::Update, 0x0005ee60 Update,
// 0x0005e450 UpdateTimedEvents, 0x0005e3d0 TriggerEvent: a fixed clock of
// 125 ms frames and the events the listener hears.
TEST_F(FxSequencer, TimedEventsFireOnceInFileOrder) {
    Manager manager;
    auto* seq = new Sequencer(&manager);
    seq->load(sampleCfx());
    manager.addSequencer(seq);
    EXPECT_EQ(manager.idle().size(), 1u);
    EventLog log;
    seq->addListener(&log);
    seq->start();
    EXPECT_EQ(manager.running().size(), 1u);
    EXPECT_TRUE(manager.idle().empty());

    frame(0.125);
    manager.update(); // elapsed 125: {100: 2}
    EXPECT_EQ(log.events, (std::vector<std::int32_t>{2}));
    EXPECT_TRUE(seq->isStopping());
    EXPECT_FALSE(seq->isFinished()); // stopping only counts from the next frame
    EXPECT_TRUE(seq->timedEvents()[0].fired);

    frame(0.125);
    manager.update(); // 250: finished (no emitter has particles)
    EXPECT_TRUE(seq->isFinished());
    EXPECT_EQ(manager.running().size(), 1u); // no holder: it stays

    frame(0.125);
    manager.update(); // 375: {300: 9} fires 9, whose track fires 2
    EXPECT_EQ(log.events, (std::vector<std::int32_t>{2, 9, 2}));
    for (int i = 0; i < 4; ++i) {
        frame(0.125);
        manager.update();
    }
    EXPECT_EQ(log.events.size(), 3u);

    // A restart keeps the fired flags and the stop.
    seq->start();
    frame(0.125);
    manager.update();
    EXPECT_EQ(log.events.size(), 3u);
    EXPECT_TRUE(seq->isStopping());
    manager.destroySequencer(seq);
    EXPECT_TRUE(manager.running().empty());
}

// MA 0x0005ee60: a stopped clock keeps the sequencer without updating it.
TEST_F(FxSequencer, OnlyRunningClocksUpdate) {
    Manager manager;
    Sequencer seq(&manager);
    seq.load(sampleCfx());
    frame(0.5);
    EXPECT_TRUE(seq.update());
    EXPECT_FALSE(seq.timedEvents()[0].fired);
}

// MA 0x0005e060 ApplyParamList, 0x0005df90 BindController, 0x0005d040
// UpdateControllers.
TEST_F(FxSequencer, ParameterListsSetBindAndReadSlots) {
    Manager manager;
    Sequencer seq(&manager);
    seq.load(sampleCfx());
    Target target;
    seq.applyParamList(1, &target);
    ASSERT_EQ(target.sets.size(), 1u);
    EXPECT_EQ(target.sets[0].id, 0u);
    EXPECT_EQ(target.sets[0].value, 5.0f);

    target.sets.clear();
    seq.applyParamList(0, &target);
    // 0x10 is asked for and refused (a per-particle curve): no binding.
    ASSERT_EQ(target.binds.size(), 1u);
    EXPECT_EQ(target.binds[0], (std::pair<std::uint32_t, std::uint32_t>{0x10, 1}));
    EXPECT_TRUE(seq.controllers()[1].bindings.empty());
    // Slot 2 holds 0 and 3 > 0: set, by the slot's address.
    ASSERT_EQ(target.sets.size(), 1u);
    EXPECT_EQ(target.sets[0].id, 1u);
    EXPECT_EQ(target.sets[0].where, &seq.slots()[2]);

    // The comparison is against the slot's value, not its index.
    target.sets.clear();
    seq.slots()[2] = 3.0f;
    seq.applyParamList(0, &target);
    EXPECT_TRUE(target.sets.empty());
    seq.slots()[2] = std::numeric_limits<float>::quiet_NaN();
    seq.applyParamList(0, &target);
    EXPECT_TRUE(target.sets.empty());
    seq.slots()[2] = 2.5f;
    seq.applyParamList(0, &target);
    EXPECT_EQ(target.sets.size(), 1u);

    // An out-of-range list (0xffff in retail tracks) does nothing.
    target.sets.clear();
    seq.applyParamList(0xffff, &target);
    EXPECT_TRUE(target.sets.empty());

    // A parameter below 0x10 binds; the running sequencer pushes the
    // controller's value (0 while the controllers are pending) every frame.
    seq.bindController(&target, 0x05, 2);
    ASSERT_EQ(seq.controllers()[2].bindings.size(), 1u);
    EXPECT_EQ(seq.controllers()[2].bindings[0].target, &target);
    EXPECT_EQ(seq.controllers()[2].bindings[0].parameter, 5u);
    seq.start();
    target.sets.clear();
    frame(0.125);
    seq.update();
    ASSERT_EQ(target.sets.size(), 1u);
    EXPECT_EQ(target.sets[0].id, 5u);
    EXPECT_EQ(target.sets[0].value, 0.0f);
}

// MA 0x0005e3d0: tracks that fire their own event. OpenMA stops after 256
// levels where the original would overflow its stack.
TEST_F(FxSequencer, RecursiveTracksStop) {
    CfxBuilder b;
    b.u32(0x101);
    b.track(3, {{1, 0, 0, 3}});
    Manager manager;
    Sequencer seq(&manager);
    seq.load(b.out);
    EventLog log;
    seq.addListener(&log);
    seq.triggerEvent(3);
    EXPECT_EQ(log.events.size(), 256u);
}

// MA 0x0005f1d0 Sequencer::CloneFrom: the prototype's script, nothing fired,
// owner and holder copied, track 0 run (here: stop).
TEST_F(FxSequencer, ClonesCopyTheScriptAndRunTrackZero) {
    CfxBuilder b;
    b.u32(0x101);
    b.chunk(1, 4);
    b.u16(0);
    b.u16(2);
    b.chunk(3, 8);
    b.u32(50);
    b.u32(7);
    const char names[] = "x.node";
    b.chunk(0x45, sizeof(names));
    b.raw(names, sizeof(names));
    b.chunk(4, 8);
    b.param(0x02, 2, 0, 0.0f);
    b.track(0, {{1, 0, 0, 2}});
    Manager manager;
    Sequencer proto(&manager);
    proto.load(b.out);
    EXPECT_TRUE(proto.isStopping());
    proto.setDirectory("\\fx\\");
    SceneNode owner;
    proto.setOwnerNode(&owner);
    proto.start();
    frame(0.125);
    proto.update();
    ASSERT_TRUE(proto.timedEvents()[0].fired);

    Sequencer clone(&manager);
    clone.cloneFrom(proto);
    EXPECT_EQ(clone.controllerTypes().size(), 1u);
    EXPECT_EQ(clone.controllers().size(), 1u);
    ASSERT_EQ(clone.timedEvents().size(), 1u);
    EXPECT_FALSE(clone.timedEvents()[0].fired);
    EXPECT_EQ(clone.timedEvents()[0].timeMs, 50u);
    EXPECT_EQ(clone.timedEvents()[0].eventId, 7u);
    EXPECT_EQ(clone.strings(), proto.strings());
    EXPECT_EQ(clone.models().size(), 1u);
    EXPECT_EQ(clone.slots().size(), 1u);
    EXPECT_EQ(clone.directory(), "\\fx\\");
    EXPECT_EQ(clone.ownerNode(), &owner);
    EXPECT_TRUE(clone.isStopping()); // its track 0
    EXPECT_EQ(clone.clock().state(), Clock::kStopped);
}

// MA 0x0005cd70 Manager::LoadSequencer, 0x0005cd20 RelinkSequencer,
// 0x0005cb80 DestroySequencer: through the file manager, the folder kept for
// the names.
TEST_F(FxSequencer, ManagerLoadsFilesThroughItsFolder) {
    auto files = std::make_unique<vfs::FileManager>();
    auto image = vfs::XdvdfsImage::openImage(
        std::make_shared<MemoryFile>(test::makeXdvdfsImage(
            {{"test.mgf", test::makeMgfArchive({{"\\SpecialEffects\\Boom\\Boom.cfx", sampleCfx()}})}})),
        "test");
    ASSERT_TRUE(image);
    files->mapDrive('D', image);
    ASSERT_TRUE(files->addPackage("D:\\test.mgf"));

    Manager manager;
    EXPECT_EQ(manager.loadSequencer("\\SpecialEffects\\Boom\\Boom.cfx"), nullptr); // no file manager
    manager.setFileManager(files.get());
    const std::size_t depth = files->currentDirectory().depth();
    EXPECT_EQ(manager.loadSequencer("\\SpecialEffects\\Boom\\Missing.cfx"), nullptr);
    EXPECT_EQ(files->currentDirectory().depth(), depth);
    Sequencer* seq = manager.loadSequencer("\\SpecialEffects\\Boom\\Boom.cfx");
    ASSERT_NE(seq, nullptr);
    EXPECT_EQ(files->currentDirectory().depth(), depth);
    EXPECT_EQ(seq->directory(), "\\SpecialEffects\\Boom\\");
    EXPECT_EQ(seq->manager(), &manager);
    EXPECT_EQ(seq->tracks().size(), 3u);
    ASSERT_EQ(manager.idle().size(), 1u);
    EXPECT_TRUE(manager.running().empty());
    seq->start();
    EXPECT_TRUE(manager.idle().empty());
    ASSERT_EQ(manager.running().size(), 1u);
    seq->start(); // running already: not relinked again
    EXPECT_EQ(manager.running().size(), 1u);
    manager.destroySequencer(seq);
    EXPECT_TRUE(manager.running().empty());
    EXPECT_TRUE(manager.idle().empty());
}

// MA 0x0005d010 Sequencer::Render and 0x0005d0d0 / 0x0005d130 with nothing
// to load them with: no crash, nothing cached.
TEST_F(FxSequencer, ModelsAndMaterialsNeedTheirLoaders) {
    Manager manager;
    Sequencer seq(&manager);
    seq.load(sampleCfx());
    EXPECT_EQ(seq.getModel(1, nullptr), nullptr);
    EXPECT_EQ(seq.getMaterial(0, nullptr), nullptr);
    EXPECT_EQ(seq.getModel(7, nullptr), nullptr);
    EXPECT_EQ(seq.maxEmitterRadius(), 0.0f);
    seq.render();
}
