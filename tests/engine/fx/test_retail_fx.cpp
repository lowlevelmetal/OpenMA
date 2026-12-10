// The mgFX library on the retail effects (unit E12; local/re/maps/fx.md 2,
// 6, 7). The sequencer that reads a .cfx and runs its tracks is unit E11's;
// these tests stand in for it with the file's records (fmt::readCfx): they
// create the effect's controllers and emitters through the two modules and
// apply the parameter lists of its track 0 the way Sequencer::ApplyParamList
// (MA 0x0005e060) does. Reference values are computed from the data and the
// listing's rules; nothing of the files goes into the source.

#include "FxTestSupport.h"
#include "TestData.h"
#include "core/Random.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/Controller.h"
#include "engine/fx/Emitter.h"
#include "engine/fx/ParticleModule.h"
#include "engine/fx/StdCtrlModule.h"
#include "fmt/EffectFile.h"
#include "fmt/RetailFiles.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

namespace ma::engine::mgfx {
namespace {

using test::crtStateAfter;
using test::TestEmitter;

// Applies parameter list `list` of `file` to `target` (an emitter or a
// controller) as the sequencer does: constants set, controllers bound (an
// emitter keeps ids from 0x10 as curves; `curve` stands in for the
// sequencer's GetController), input slots ignored by every emitter.
template <typename SetCurve>
void applyList(const fmt::CfxFile& file, std::size_t list, ParameterInterface& target, SetCurve&& curve) {
    ASSERT_LT(list, file.paramLists.size());
    for (const fmt::CfxParam& p : file.paramLists[list]) {
        if (p.kind == 0)
            target.setParameter(p.param, &p.value);
        else if (p.kind == 1)
            curve(p.param, p.index);
    }
}

TEST(RetailFx, EveryEffectBuildsItsControllersAndEmitters) {
    MA_REQUIRE_GAME_DATA();
    const auto files = ma::test::distinctRetailFiles({".cfx"});
    EXPECT_EQ(files.size(), 223u); // fx.md 2
    auto particles = std::make_unique<ParticleModule>(nullptr, nullptr);
    auto controllers = std::make_unique<StdCtrlModule>();
    std::size_t emitterCount = 0;
    std::size_t controllerCount = 0;
    std::size_t curveBindings = 0;
    gameTimer().reset(0.0);
    for (const auto& f : files) {
        SCOPED_TRACE(f.archive + f.path);
        const auto data = ma::test::readRetailFile(f);
        std::string error;
        const auto cfx = fmt::readCfx(data, &error);
        ASSERT_TRUE(cfx) << error;

        // The controllers: each exponential fade draws two rand() values.
        std::vector<Controller*> made;
        int expFades = 0;
        const std::uint32_t before = crtRand().state();
        for (const fmt::CfxObjectType& t : cfx->controllers) {
            EXPECT_EQ(t.module, 0);
            Controller* c = nullptr;
            controllers->createController(nullptr, static_cast<std::int16_t>(t.type), &c);
            ASSERT_NE(c, nullptr) << t.type;
            expFades += t.type == 2 ? 1 : 0;
            made.push_back(c);
        }
        EXPECT_EQ(crtRand().state(), crtStateAfter(before, 2 * expFades));
        controllerCount += made.size();

        // The emitters, every one of the three types.
        std::vector<Emitter*> emitters;
        for (const fmt::CfxObjectType& t : cfx->emitters) {
            EXPECT_EQ(t.module, 1);
            Emitter* e = nullptr;
            particles->createEmitter(nullptr, static_cast<std::int16_t>(t.type), &e);
            ASSERT_NE(e, nullptr) << t.type;
            emitters.push_back(e);
        }
        emitterCount += emitters.size();

        // Track 0's lists: every controller binding of the retail data is a
        // per-particle curve of an emitter (an id from 0x10 to 0x17).
        for (const fmt::CfxTrack& track : cfx->tracks) {
            if (track.eventId != 0)
                continue;
            for (const fmt::CfxAction& a : track.actions) {
                if (a.action != 0)
                    continue;
                ParameterInterface* target = nullptr;
                if (a.targetIsController == 0) {
                    ASSERT_LT(a.index, emitters.size());
                    void* out = nullptr;
                    emitters[a.index]->queryInterface(&iid::kParameters, &out);
                    target = static_cast<ParameterInterface*>(out);
                } else {
                    ASSERT_LT(a.index, made.size());
                    target = made[a.index];
                }
                ASSERT_NE(target, nullptr);
                applyList(*cfx, a.paramList, *target, [&](std::uint32_t id, std::uint32_t index) {
                    EXPECT_EQ(a.targetIsController, 0);
                    EXPECT_GE(id, param::kFirstCurve);
                    EXPECT_LT(id, param::kFirstCurve + param::kCurveCount);
                    EXPECT_LT(index, made.size());
                    EXPECT_FALSE(target->bindController(id, static_cast<std::int32_t>(index)));
                    ++curveBindings;
                });
            }
            break;
        }

        // A few frames of every emitter (no curves: the sequencer that hands
        // them out is pending), then everything back to the pool.
        gameTimer().step(1.0 / 30.0, 1.0);
        for (std::uint32_t t = 33; t <= 330; t += 33) {
            for (Emitter* e : emitters)
                e->update(t);
        }
        for (Emitter* e : emitters)
            e->destroy();
        for (Controller* c : made)
            c->destroy();
        EXPECT_EQ(particles->freeCount(), ParticleModule::kPoolSize);
    }
    EXPECT_GT(emitterCount, 0u);
    EXPECT_GT(controllerCount, 0u);
    EXPECT_GT(curveBindings, 0u);
}

// BD_DustBurst_MD (Mission01): one type-0 emitter (rate 80 per second,
// lifetime 0.7 s, gravity 25, size and alpha on linear curves) whose timed
// event 2 at 100 ms sets the rate to 0. Run for 60 game frames of 33 ms.
TEST(RetailFx, DustBurstRunsSixtyFrames) {
    MA_REQUIRE_GAME_DATA();
    const ma::test::ArchiveIndex* mission = ma::test::archiveIndex("Mission01.mgf");
    ASSERT_NE(mission, nullptr);
    const ma::test::RetailFile* file = mission->find("SpecialEffects\\BD_DustBurst_MD\\BD_DustBurst_MD.cfx");
    ASSERT_NE(file, nullptr);
    const auto cfx = fmt::readCfx(ma::test::readRetailFile(*file));
    ASSERT_TRUE(cfx);
    ASSERT_EQ(cfx->emitters.size(), 1u);
    ASSERT_EQ(cfx->timedEvents.size(), 1u);

    auto module = std::make_unique<ParticleModule>(nullptr, nullptr);
    StdCtrlModule controllers;
    std::vector<std::unique_ptr<Controller>> made;
    for (const fmt::CfxObjectType& t : cfx->controllers) {
        Controller* c = nullptr;
        controllers.createController(nullptr, static_cast<std::int16_t>(t.type), &c);
        made.emplace_back(c);
    }
    TestEmitter emitter(nullptr, nullptr, nullptr, module.get());

    // The tracks of an event: lists applied to the emitter or a controller.
    const auto runTrack = [&](std::uint32_t event) {
        for (const fmt::CfxTrack& track : cfx->tracks) {
            if (track.eventId != event)
                continue;
            for (const fmt::CfxAction& a : track.actions) {
                if (a.action != 0)
                    continue;
                if (a.targetIsController == 0)
                    applyList(*cfx, a.paramList, emitter, [&](std::uint32_t id, std::uint32_t index) {
                        if (id >= param::kFirstCurve)
                            emitter.setCurve(id, made[index].get());
                    });
                else
                    applyList(*cfx, a.paramList, *made[a.index], [](std::uint32_t, std::uint32_t) {});
            }
            return;
        }
    };
    runTrack(0);
    EXPECT_EQ(emitter.rate(), 80.0f);

    gameTimer().reset(0.0);
    gameTimer().step(1.0 / 30.0, 1.0);
    const auto dt = static_cast<float>(gameTimer().frameDt());
    std::size_t emitted = 0;
    bool stopped = false;
    for (std::uint32_t frame = 1; frame <= 60; ++frame) {
        const std::uint32_t t = 33 * frame;
        // The sequencer's timed events come before its emitters.
        if (!stopped && t >= cfx->timedEvents[0].timeMs) {
            ASSERT_EQ(cfx->timedEvents[0].eventId, 2u);
            runTrack(2);
            emitter.stop();
            stopped = true;
        }
        // The ages and the curves of the live particles, from their state
        // before the update.
        struct Before {
            Particle* p;
            float age;
        };
        std::vector<Before> live;
        for (Particle* p : emitter.particles())
            if (p != nullptr)
                live.push_back({p, p->age});
        const std::uint32_t before = crtRand().state();
        emitter.update(t);
        for (const Before& b : live) {
            const auto age = static_cast<float>(static_cast<X87>(dt) * b.p->ageRate + b.age);
            EXPECT_EQ(b.p->age, age);
            if (age >= 1.0f)
                continue;
            // Alpha: the linear fade 255 -> 0; size: 0.9 -> 4.
            EXPECT_EQ(b.p->color[kAlpha], static_cast<std::uint8_t>(fistpNearest(
                                              static_cast<X87>(age) * 1.0f * (0.0 - 255.0f) + 255.0f)));
            EXPECT_EQ(b.p->size, static_cast<float>(
                                     static_cast<X87>(age) * 1.0f * (static_cast<X87>(4.0f) - 0.9f) + 0.9f));
        }
        // No sine curve: 12 rand() per new particle and nothing else.
        int draws = 0;
        while (crtStateAfter(before, draws) != crtRand().state() && draws < 12 * 1000)
            ++draws;
        EXPECT_EQ(draws % 12, 0);
        emitted += static_cast<std::size_t>(draws / 12);
    }
    // round(80 * 0.033) = 3 in each of the three frames before the stop.
    EXPECT_EQ(emitted, 9u);
    // Two seconds later every particle is gone and back in the pool.
    EXPECT_TRUE(emitter.isEmpty());
    EXPECT_EQ(emitter.particleCount(), 0);
    EXPECT_EQ(module->freeCount(), ParticleModule::kPoolSize);
}

} // namespace
} // namespace ma::engine::mgfx
