// OpenMA (frame rate, PLAN 4.11; docs/framerate.md 3.11) on the retail data:
// what is mounted on a moving 'Mech is drawn with it between game frames.
// The Cougar's model (Mission01's cougar.NODE: its nodes' places, without
// meshes) walks and turns under a carrier node, one game frame per 1001/30000
// s, as the frame-rate harness's scenario does; its fans spin at the rate
// cougar.mtb gives their MAModSubObjectRotate (69.81 radians a second, 133
// degrees a game frame: too far to blend), and MD_Coolant_Glow, the blue
// sprites cougar.mtb's MAModSubObjectEffect puts on CoolantFlushFXDummyR and
// L (attached, parameter 0x2a), runs through the effects manager after the
// scene's update, as Game::Update (MA 0x000cc3f0) runs them. Five drawn
// frames per game frame (about 150 a second) then measure, as
// tools/framerate/framelog.py's `parts` does on a whole run, how the drawn
// speed of each part and particle in the 'Mech's drawn frame changes from
// drawn frame to drawn frame: a part or particle drawn where the game frame
// put it while the 'Mech is drawn blended leads it by up to a game frame's
// move and falls back at each game frame (the fans by 30 units a second, the
// newborn sprites by as much). Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/Transform.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/Emitter.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/fx/Manager.h"
#include "engine/fx/ParticleModule.h"
#include "engine/fx/Sequencer.h"
#include "engine/fx/StdCtrlModule.h"
#include "engine/scene/SceneNode.h"
#include "fmt/RetailFiles.h"
#include "fmt/SceneFile.h"
#include "vfs/FileManager.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

constexpr double kGameFrame = 1001.0 / 30000.0;
constexpr int kDrawnPerGameFrame = 5;
// The fans' Rotation Speed in cougar.mtb (radians a second about X).
constexpr float kFanSpeed = 69.81317f;

// The model's nodes as plain scene nodes, placed as the file places them.
engine::SceneNode* buildNodes(const fmt::NodeDesc& d, std::map<std::string, engine::SceneNode*>& byName) {
    auto* node = new engine::SceneNode();
    node->setName(d.name);
    node->setPosition({d.transform.position[0], d.transform.position[1], d.transform.position[2]});
    if (d.transform.hasRotation()) {
        Transform rotation;
        rotation.setAxisAngle({d.transform.rotAxis[0], d.transform.rotAxis[1], d.transform.rotAxis[2]},
                              d.transform.rotAngle);
        node->setRotation(rotation);
    }
    node->setScale({d.transform.scale[0], d.transform.scale[1], d.transform.scale[2]});
    byName[d.name] = node;
    for (const fmt::NodeDesc& child : d.children)
        node->addChild(buildNodes(child, byName));
    return node;
}

// A drawn place in the carrier's drawn frame, per drawn frame.
struct Track {
    std::vector<std::pair<int, Vec3>> samples; // drawn frame, place
};

// The largest change of drawn speed (units a second) along a track.
double largestSpeedChange(const Track& t, double drawnStep) {
    double largest = 0.0;
    const auto& s = t.samples;
    for (std::size_t i = 2; i < s.size(); ++i) {
        if (s[i].first != s[i - 1].first + 1 || s[i - 1].first != s[i - 2].first + 1)
            continue;
        const Vec3 v0 = s[i - 1].second - s[i - 2].second;
        const Vec3 v1 = s[i].second - s[i - 1].second;
        largest = std::max(largest, static_cast<double>((v1 - v0).length()) / drawnStep);
    }
    return largest;
}

} // namespace

TEST(RetailDrawnParts, TheCougarsFansAndCoolantGlowMoveWithIt) {
    MA_REQUIRE_GAME_DATA();
    const test::ArchiveIndex* mission = test::archiveIndex("Mission01.mgf");
    ASSERT_NE(mission, nullptr);
    fmt::NodeSource source;
    source.read = [mission](const std::string& path) -> std::optional<std::vector<std::byte>> {
        const test::RetailFile* f = mission->find(path);
        if (f == nullptr)
            return std::nullopt;
        return test::readRetailFile(*f);
    };
    source.exists = [mission](const std::string& path) { return mission->find(path) != nullptr; };
    std::string error;
    const std::optional<fmt::NodeDesc> model =
        fmt::loadNodeTree("Models\\Mechs\\Medium\\Cougar\\model\\cougar.NODE", source, &error);
    ASSERT_TRUE(model) << error;

    std::map<std::string, engine::SceneNode*> parts;
    auto* carrier = new engine::SceneNode(); // the 'Mech's node
    carrier->addChild(buildNodes(*model, parts));
    for (const char* name : {"Cgr_torso", "Cgr_lfan", "Cgr_rfan", "cougar_li0", "cougar_lig",
                             "CoolantFlushFXDummyR", "CoolantFlushFXDummyL"})
        ASSERT_TRUE(parts.contains(name)) << name;

    // The effects manager with its two modules (World::InitFX, MA 0x000c7510).
    vfs::FileManager files;
    files.mapDrive('D', test::gameSource()->files);
    ASSERT_TRUE(files.addPackage("D:\\mission01.mgf"));
    mgfx::Manager manager;
    manager.setFileManager(&files);
    mgfx::StdCtrlModule controllers;
    mgfx::ParticleModule particles(nullptr, nullptr);
    manager.registerModule(&particles, 1);
    manager.registerModule(&controllers, 0);
    gameTimer().reset(0.0);
    // MAModSubObjectEffect (MA 0x00120e70): the effect at Offset (0, -0.15,
    // 0) on the dummy, no drift, started.
    std::vector<mgfx::SceneNode*> glows;
    for (const char* dummy : {"CoolantFlushFXDummyR", "CoolantFlushFXDummyL"}) {
        auto* fx = new mgfx::SceneNode(nullptr, nullptr, &manager);
        ASSERT_TRUE(fx->loadEffect("\\SpecialEffects\\MD_Coolant_Glow\\MD_Coolant_Glow.cfx", false));
        fx->setPosition({0.0f, -0.15f, 0.0f});
        fx->setDriftVelocity({0.0f, 0.0f, 0.0f});
        parts[dummy]->addChild(fx);
        fx->start();
        glows.push_back(fx);
    }

    // The walk: 30 units a second ahead, turning 0.6 radians a second, near
    // the place Mission01's walk passes; the fans' spin from their file
    // rotation (about X).
    const Vec3 start{1572.8f, 41.2f, 480.0f};
    float heading = 0.0f;
    Vec3 at = start;
    float spin = 0.0f;
    engine::SceneNode* lfan = parts["Cgr_lfan"];
    engine::SceneNode* rfan = parts["Cgr_rfan"];
    const float fanAngle = 0.13962643f;
    const auto gameFrame = [&]() {
        heading += static_cast<float>(0.6 * kGameFrame);
        at = at + Vec3{std::sin(heading), 0.0f, std::cos(heading)} * static_cast<float>(30.0 * kGameFrame);
        carrier->setPosition(at);
        Transform h;
        h.setEuler(heading, 0.0f, 0.0f);
        carrier->setRotation(h);
        spin += static_cast<float>(kFanSpeed * kGameFrame);
        for (engine::SceneNode* fan : {lfan, rfan}) {
            Transform t;
            t.setAxisAngle({1.0f, 0.0f, 0.0f}, fanAngle + spin);
            fan->setRotation(t);
        }
        gameTimer().step(kGameFrame, 0.0);
        carrier->updateTransforms(false); // the scene's update
        manager.update();                 // then the effects' (Game::Update)
        SceneNode::finishGameFrame();     // the frame driver (App::gameFrame)
    };
    carrier->updateTransforms(true);
    for (int frame = 0; frame < 30; ++frame) // the effect fills up
        gameFrame();

    std::map<std::string, Track> tracks;
    std::map<const mgfx::Particle*, std::pair<std::uint32_t, Track>> sprites; // by record and birth
    std::vector<Track> spriteTracks;
    int drawn = 0;
    int checkedAtOne = 0;
    for (int frame = 0; frame < 60; ++frame) {
        gameFrame();
        for (int k = 0; k < kDrawnPerGameFrame; ++k, ++drawn) {
            const float alpha = static_cast<float>(k) / kDrawnPerGameFrame;
            Mat44 toCarrier = carrier->drawWorld(alpha);
            toCarrier.invert();
            for (const char* name : {"Cgr_torso", "Cgr_lfan", "Cgr_rfan", "cougar_li0", "cougar_lig"})
                tracks[name].samples.emplace_back(
                    drawn, toCarrier.transformPoint(parts[name]->drawWorld(alpha).row(3)));
            for (const mgfx::SceneNode* fx : glows) {
                for (const mgfx::Emitter* e : fx->sequencer()->emitters()) {
                    const mgfx::Emitter::DrawnFrame f = e->drawnFrame(alpha);
                    for (const mgfx::Particle* p : e->particles()) {
                        if (p == nullptr)
                            continue;
                        auto& [born, track] = sprites[p];
                        if (born != p->bornFrame && !track.samples.empty()) {
                            spriteTracks.push_back(track); // the record was given out again
                            track.samples.clear();
                        }
                        born = p->bornFrame;
                        track.samples.emplace_back(
                            drawn, toCarrier.transformPoint(e->drawnParticle(*p, f).position));
                        // At alpha 1 (not drawn here) the game frame's state.
                        if (checkedAtOne < 50) {
                            EXPECT_EQ(e->drawnParticle(*p, e->drawnFrame(1.0f)).position, p->position);
                            ++checkedAtOne;
                        }
                    }
                }
            }
        }
    }
    for (auto& [p, entry] : sprites)
        spriteTracks.push_back(entry.second);

    const double step = kGameFrame / kDrawnPerGameFrame;
    const double torso = largestSpeedChange(tracks["Cgr_torso"], step);
    // The torso is rigid on the carrier: its drawn speed in the carrier's
    // frame changes only by the chord of the carrier's turn (0.1 units a
    // second). So do the fans and the lights (0.1; the fans drawn where the
    // game frame put them: 154).
    EXPECT_LT(torso, 0.5);
    for (const char* name : {"Cgr_lfan", "Cgr_rfan", "cougar_li0", "cougar_lig"}) {
        SCOPED_TRACE(name);
        EXPECT_LT(largestSpeedChange(tracks[name], step), 0.5) << "torso " << torso;
    }
    // The sprites move on their own (gravity 5, velocity jitter 0.75) and do
    // not turn with the 'Mech: 0.5 units a second at most, against 31 when a
    // newborn one is drawn where the game frame put it.
    double sprite = 0.0;
    std::size_t sampled = 0;
    for (const Track& t : spriteTracks) {
        sprite = std::max(sprite, largestSpeedChange(t, step));
        sampled += t.samples.size();
    }
    EXPECT_GT(sampled, 1000u);
    EXPECT_LT(sprite, 2.0);

    for (mgfx::SceneNode* fx : glows)
        fx->markStopped();
    carrier->destroyTree();
}
