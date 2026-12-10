// Unit E11 on the retail data (docs/parity/E11-fx-sequencer.md): every
// distinct effect file (.cfx) loaded by the sequencer to its end and
// compared with what the fmt reader makes of it; each one started and run
// on a fixed clock of 33 ms frames, the events its listener hears checked
// against the timed events and tracks of the file (census.md 4.9, fx.md 2).
// The manager here has no modules registered, so the sequencer makes no
// emitters or controllers (unit E12's, tested in test_retail_fx.cpp). Skips
// without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/Manager.h"
#include "engine/fx/Sequencer.h"
#include "engine/fx/SequencerInterfaces.h"
#include "fmt/EffectFile.h"
#include "fmt/RetailFiles.h"
#include "vfs/FileManager.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::mgfx;

namespace {

struct EventLog : SequencerListener {
    virtual ~EventLog() = default;
    std::vector<std::pair<int, std::int32_t>> events; // {frame, event}
    int frame = 0;
    void onSequencerEvent(std::int32_t event, std::int32_t, std::int32_t, std::int32_t) override {
        events.emplace_back(frame, event);
    }
};

// What the file says should be heard when `event` fires: the event, then
// the events its first track fires, depth first (written from the fmt
// reader's records, not from the sequencer).
void expand(const fmt::CfxFile& cfx, std::uint32_t event, int frame, int depth,
            std::vector<std::pair<int, std::int32_t>>& out) {
    out.emplace_back(frame, static_cast<std::int32_t>(event));
    if (depth > 16)
        return;
    for (const fmt::CfxTrack& track : cfx.tracks) {
        if (track.eventId != event)
            continue;
        for (const fmt::CfxAction& action : track.actions)
            if (action.action == 1)
                expand(cfx, action.index, frame, depth + 1, out);
        break;
    }
}

class RetailFxSequencer : public ::testing::Test {
protected:
    void SetUp() override { gameTimer().reset(0.0); }
    void TearDown() override { gameTimer().reset(0.0); }
};

std::string where(const test::RetailFile& f) {
    return f.archive + ":" + f.path;
}

} // namespace

// MA 0x0005fd70 Sequencer::Load, 0x0005f820 LoadChunk; 0x0005cf20 Start,
// 0x0005ee60 Update, 0x0005e450 UpdateTimedEvents, 0x0005e3d0 TriggerEvent,
// 0x0005e120 RunTrack.
TEST_F(RetailFxSequencer, EveryEffectLoadsAndRunsItsTimedEvents) {
    MA_REQUIRE_GAME_DATA();
    const auto files = test::distinctRetailFiles({".cfx"});
    EXPECT_EQ(files.size(), 223u);
    int withTimedEvents = 0;
    std::map<std::uint32_t, int> timedIds;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        const std::vector<std::byte> bytes = test::readRetailFile(f);
        const auto cfx = fmt::readCfx(bytes);
        ASSERT_TRUE(cfx);

        gameTimer().reset(0.0);
        Manager manager;
        auto* seq = new Sequencer(&manager);
        seq->load(bytes);
        manager.addSequencer(seq);
        ASSERT_EQ(seq->emitterTypes().size(), cfx->emitters.size());
        for (std::size_t i = 0; i < cfx->emitters.size(); ++i) {
            EXPECT_EQ(seq->emitterTypes()[i].module, cfx->emitters[i].module);
            EXPECT_EQ(seq->emitterTypes()[i].type, cfx->emitters[i].type);
        }
        ASSERT_EQ(seq->controllerTypes().size(), cfx->controllers.size());
        EXPECT_EQ(seq->controllers().size(), cfx->controllers.size());
        EXPECT_EQ(seq->emitters().size(), cfx->emitters.size());
        ASSERT_EQ(seq->timedEvents().size(), cfx->timedEvents.size());
        for (std::size_t i = 0; i < cfx->timedEvents.size(); ++i) {
            EXPECT_EQ(seq->timedEvents()[i].timeMs, cfx->timedEvents[i].timeMs);
            EXPECT_EQ(seq->timedEvents()[i].eventId, cfx->timedEvents[i].eventId);
            ++timedIds[cfx->timedEvents[i].eventId];
        }
        withTimedEvents += cfx->timedEvents.empty() ? 0 : 1;
        EXPECT_EQ(seq->paramLists().size(), cfx->paramLists.size());
        EXPECT_EQ(seq->tracks().size(), cfx->tracks.size());
        EXPECT_EQ(seq->strings(), cfx->strings);
        EXPECT_EQ(seq->models().size(), cfx->strings.size());
        EXPECT_EQ(seq->materials().size(), cfx->strings.size());
        EXPECT_EQ(seq->slots().size(), cfx->slotCount);

        // What loading did: event 0 and whatever its track fires. Only a
        // stop shows (the listener is added afterwards, as the effect node
        // does).
        std::vector<std::pair<int, std::int32_t>> atLoad;
        expand(*cfx, kEventStart, 0, 0, atLoad);
        bool stoppedAtLoad = false;
        for (const auto& e : atLoad)
            stoppedAtLoad = stoppedAtLoad || e.second == static_cast<std::int32_t>(kEventStop);
        EXPECT_EQ(seq->isStopping(), stoppedAtLoad);

        // Run 2 s of 33 ms frames.
        EventLog log;
        seq->addListener(&log);
        seq->start();
        std::vector<std::pair<int, std::int32_t>> expected;
        std::vector<bool> fired(cfx->timedEvents.size(), false);
        bool stopping = stoppedAtLoad;
        int finishedAt = -1;
        for (int frame = 1; frame <= 60; ++frame) {
            log.frame = frame;
            gameTimer().step(0.033, 0.0);
            const std::uint32_t elapsed = 33u * static_cast<std::uint32_t>(frame);
            const bool stoppingBefore = stopping;
            for (std::size_t i = 0; i < cfx->timedEvents.size(); ++i) {
                if (!fired[i] && cfx->timedEvents[i].timeMs <= elapsed) {
                    std::vector<std::pair<int, std::int32_t>> heard;
                    expand(*cfx, cfx->timedEvents[i].eventId, frame, 0, heard);
                    for (const auto& e : heard)
                        stopping = stopping || e.second == static_cast<std::int32_t>(kEventStop);
                    expected.insert(expected.end(), heard.begin(), heard.end());
                    fired[i] = true;
                }
            }
            manager.update();
            // Without modules no emitter has particles: a stopped sequencer
            // finishes in the frame after its stop.
            EXPECT_EQ(seq->isFinished(), stoppingBefore);
            if (seq->isFinished() && finishedAt < 0)
                finishedAt = frame;
        }
        EXPECT_EQ(log.events, expected);
        EXPECT_EQ(seq->clock().elapsedMs(), 33u * 60u);
        manager.destroySequencer(seq);
    }
    // fx.md 2: 124 files have timed events, always event 2.
    EXPECT_EQ(withTimedEvents, 124);
    EXPECT_EQ(timedIds.size(), 1u);
    EXPECT_EQ(timedIds.begin()->first, kEventStop);
}

// fx.md 2's example: Expl_sparks_md stops 100 ms after its start (in the
// fourth 33 ms frame) and, with no emitters (no modules), finishes in the
// fifth.
TEST_F(RetailFxSequencer, SparksStopAfterAHundredMilliseconds) {
    MA_REQUIRE_GAME_DATA();
    const test::RetailFile* sparks = nullptr;
    for (const auto& archive : test::archiveIndexes()) {
        for (const auto& f : archive.members) {
            if (str::iendsWith(f.path, "\\Expl_sparks_md.cfx")) {
                sparks = &f;
                break;
            }
        }
        if (sparks)
            break;
    }
    ASSERT_NE(sparks, nullptr);

    // Through the manager: the archive mounted, the file loaded by its path.
    vfs::FileManager files;
    files.mapDrive('D', test::gameSource()->files);
    ASSERT_TRUE(files.addPackage("D:\\" + sparks->archive));
    Manager manager;
    manager.setFileManager(&files);
    Sequencer* proto = manager.loadSequencer(sparks->path);
    ASSERT_NE(proto, nullptr);
    EXPECT_TRUE(str::iendsWith(proto->directory(), "\\Expl_sparks_md\\"));
    EXPECT_EQ(proto->strings(), (std::vector<std::string>{"Expl_sparks_md.mat"}));
    EXPECT_EQ(proto->emitters().size(), 1u);
    EXPECT_EQ(proto->controllers().size(), 5u);
    ASSERT_EQ(proto->timedEvents().size(), 1u);
    EXPECT_EQ(proto->timedEvents()[0].timeMs, 100u);

    // An instance, as every spawn makes one.
    gameTimer().reset(0.0);
    auto* seq = new Sequencer(&manager);
    seq->cloneFrom(*proto);
    manager.addSequencer(seq);
    EventLog log;
    seq->addListener(&log);
    seq->start();
    int finishedAt = 0;
    for (int frame = 1; frame <= 10 && finishedAt == 0; ++frame) {
        log.frame = frame;
        gameTimer().step(0.033, 0.0);
        manager.update();
        if (seq->isFinished())
            finishedAt = frame;
    }
    EXPECT_EQ(log.events, (std::vector<std::pair<int, std::int32_t>>{{4, 2}}));
    EXPECT_EQ(finishedAt, 5);
    manager.destroySequencer(seq);
    manager.destroySequencer(proto);
}
