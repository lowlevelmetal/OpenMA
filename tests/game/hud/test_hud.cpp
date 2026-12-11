// Unit G14: the player's targeting HUD without game data: the engage cone
// and cylinder, the target finder's validity rules, filters and sort, the
// reticle caster, the reticle's tables and markers, the HUD's defaults,
// slots, rays, carat bob and the target acquisition on a synthetic target
// set. Each test names the original function whose rule it checks.
//
// The target list is unit G43's TargetList.
#include "core/Math.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/core/StlSort.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/hud/EngageVolumes.h"
#include "game/hud/MAPlayerHUD.h"
#include "game/hud/Reticle.h"
#include "game/hud/ReticleCaster.h"
#include "game/hud/TargetFinder.h"
#include "game/mech/MAMover.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/TargetList.h"
#include "game/world/World.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>

using namespace ma;
using namespace ma::game;

namespace {

// A mover whose protected state the tests set, with a scene node of its own
// at its position (its target point).
struct TestMover : MAMover {
    TestMover(const Vec3& position, std::int32_t nation) {
        setPosition(position);
        m_nation = nation;
        node = std::make_unique<engine::SceneNode>();
        node->setOwner(this);
        node->setPosition(position);
        node->updateTransforms(true);
        m_node = node.get();
        m_targetNode = node.get();
        setExecuteEnabled(true);
    }
    ~TestMover() override {
        m_node = nullptr;
        m_targetNode = nullptr;
    }
    void setDefenseState(std::int32_t type, float cloak) {
        m_moverFlags |= mover_flag::DefenseOn;
        m_defenseType = type;
        m_cloakAlpha = cloak;
    }
    void setHits(std::int32_t hp) { m_hitPoints = hp; }
    void setIndestructibleFlag(bool on) { m_indestructible = on; }
    void clearTargetable() { m_corporalFlags &= ~0x4000u; }
    std::unique_ptr<engine::SceneNode> node;
};

constexpr std::int32_t kOwnNation = 1;
constexpr std::int32_t kEnemyNation = 2;

} // namespace

// --- EngageCone, EngageCylinder ------------------------------------------------------------

// MA 0x0019ab10 EngageCone::Set: the axis normalized, the end point, the
// length squared, the half angle wrapped to [-180, 180] and its cosine.
TEST(G14Engage, ConeSet) {
    EngageCone cone;
    cone.set(Vec3{1.0f, 2.0f, 3.0f}, Vec3{0.0f, 0.0f, 2.0f}, 10.0f, 364.0f);
    EXPECT_EQ(cone.apex, (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(cone.axis, (Vec3{0.0f, 0.0f, 1.0f}));
    EXPECT_EQ(cone.length, 10.0f);
    EXPECT_EQ(cone.halfAngle, 4.0f);
    EXPECT_EQ(cone.lengthSquared, 100.0f);
    EXPECT_EQ(cone.end, (Vec3{1.0f, 2.0f, 13.0f}));
    EXPECT_NEAR(cone.cosHalfAngle, 0.99756405f, 1e-7f);
}

// MA 0x0019ac00 EngageCone::Contains: the distance is compared with the
// length squared (a point 50 away from a cone 10 long is inside, one 150
// away is not), the angle with the half angle; the cosine is reported.
TEST(G14Engage, ConeContains) {
    EngageCone cone;
    cone.set(Vec3{0.0f, 0.0f, 0.0f}, Vec3{0.0f, 0.0f, 1.0f}, 10.0f, 4.0f);
    float cosine = -2.0f;
    EXPECT_TRUE(cone.contains(Vec3{0.0f, 0.0f, 50.0f}, &cosine));
    EXPECT_EQ(cosine, 1.0f);
    EXPECT_FALSE(cone.contains(Vec3{0.0f, 0.0f, 150.0f}, nullptr));
    EXPECT_FALSE(cone.contains(Vec3{10.0f, 0.0f, 10.0f}, nullptr)) << "45 degrees off the axis";
    EXPECT_TRUE(cone.contains(Vec3{0.5f, 0.0f, 10.0f}, nullptr)) << "about 2.9 degrees off";
    EXPECT_FALSE(cone.contains(Vec3{0.0f, 0.0f, -5.0f}, nullptr)) << "behind the apex";
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_TRUE(cone.contains(Vec3{nan, 0.0f, 5.0f}, nullptr)) << "a NaN passes both tests";
}

// MA 0x0019ada0 EngageCylinder::Set, MA 0x0019ac90 EngageCylinder::Contains:
// the squared distance to the axis line, at most the radius squared. The
// projection divides by Math::FastLength3 of the unit axis (0.9398 for an
// axis along z), so the closest point overshoots along the axis: a point on
// the axis 10 away is about 0.64 off it, one 100 away 6.4 (outside a radius
// of 2).
TEST(G14Engage, Cylinder) {
    EngageCylinder cylinder;
    cylinder.set(Vec3{0.0f, 0.0f, 0.0f}, Vec3{0.0f, 0.0f, 5.0f}, 2.0f);
    EXPECT_EQ(cylinder.axis.dir, (Vec3{0.0f, 0.0f, 1.0f}));
    EXPECT_EQ(cylinder.radius, 2.0f);
    EXPECT_EQ(cylinder.radiusSquared, 4.0f);
    float d = -1.0f;
    EXPECT_TRUE(cylinder.contains(Vec3{1.0f, 1.0f, 0.0f}, &d));
    EXPECT_EQ(d, 2.0f);
    EXPECT_TRUE(cylinder.contains(Vec3{2.0f, 0.0f, 0.0f}, &d)) << "the radius itself is inside";
    EXPECT_EQ(d, 4.0f);
    EXPECT_FALSE(cylinder.contains(Vec3{2.1f, 0.0f, 0.0f}, &d));
    EXPECT_TRUE(cylinder.contains(Vec3{0.0f, 0.0f, 10.0f}, &d));
    const float overshoot = 10.0f / 0.9398f - 10.0f;
    EXPECT_NEAR(d, overshoot * overshoot, 1e-4f);
    EXPECT_FALSE(cylinder.contains(Vec3{0.0f, 0.0f, 100.0f}, &d));
}

// --- TargetFinder ----------------------------------------------------------------------------

class G14TargetFinder : public ::testing::Test {
protected:
    void SetUp() override { game::registerAll(engine::registry()); }
    TestMover vehicle{Vec3{0.0f, 0.0f, 0.0f}, kOwnNation};
};

// MA 0x001997e0 TargetFinder::IsEnemy: nations 0 and 6 and the vehicle's are
// no enemies; without a vehicle nobody is.
TEST_F(G14TargetFinder, IsEnemy) {
    TargetFinder finder(&vehicle);
    EXPECT_TRUE(finder.isEnemy(TestMover(Vec3{}, kEnemyNation)));
    EXPECT_FALSE(finder.isEnemy(TestMover(Vec3{}, kOwnNation)));
    EXPECT_FALSE(finder.isEnemy(TestMover(Vec3{}, 0)));
    EXPECT_FALSE(finder.isEnemy(TestMover(Vec3{}, 6)));
    TargetFinder alone(nullptr);
    EXPECT_FALSE(alone.isEnemy(TestMover(Vec3{}, kEnemyNation)));
}

// MA 0x00199cd0 TargetFinder::IsValidTarget, MA 0x00199990 IsInFront.
TEST_F(G14TargetFinder, IsValidTarget) {
    TargetFinder finder(&vehicle);
    TestMover ahead(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    EXPECT_TRUE(finder.isValidTarget(&ahead, 100.0f));
    EXPECT_TRUE(finder.isValidTarget(&ahead, 50.0f)) << "the range itself is inside";
    EXPECT_FALSE(finder.isValidTarget(&ahead, 40.0f)) << "out of range";
    EXPECT_FALSE(finder.isValidTarget(&vehicle, 100.0f)) << "the vehicle itself";

    TestMover behind(Vec3{0.0f, 0.0f, -50.0f}, kEnemyNation);
    EXPECT_FALSE(finder.isValidTarget(&behind, 100.0f)) << "behind the vehicle's node";
    TestMover beside(Vec3{50.0f, 0.0f, 0.0f}, kEnemyNation);
    EXPECT_TRUE(finder.isValidTarget(&beside, 100.0f)) << "a dot product of 0 is in front";

    TestMover friendly(Vec3{0.0f, 0.0f, 50.0f}, kOwnNation);
    EXPECT_FALSE(finder.isValidTarget(&friendly, 100.0f));

    TestMover dead(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    dead.setHits(0);
    EXPECT_FALSE(finder.isValidTarget(&dead, 100.0f));
    TestMover tough(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    tough.setIndestructibleFlag(true);
    EXPECT_FALSE(finder.isValidTarget(&tough, 100.0f));
    TestMover untargetable(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    untargetable.clearTargetable();
    EXPECT_FALSE(finder.isValidTarget(&untargetable, 100.0f));
    TestMover idle(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    idle.setFlags(idle.flags() & ~engine::moe_flag::ExecuteEnabled);
    EXPECT_FALSE(finder.isValidTarget(&idle, 100.0f));

    TestMover jammed(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    jammed.setDefenseState(defense_type::TargetJammer, 1.0f);
    EXPECT_FALSE(finder.isValidTarget(&jammed, 100.0f));
    TestMover cloaked(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    cloaked.setDefenseState(defense_type::NullSignature, 0.25f);
    EXPECT_FALSE(finder.isValidTarget(&cloaked, 100.0f)) << "cloaked to 0.25 or less";
    TestMover fading(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    fading.setDefenseState(defense_type::NullSignature, 0.3f);
    EXPECT_TRUE(finder.isValidTarget(&fading, 100.0f));
    TestMover shielded(Vec3{0.0f, 0.0f, 50.0f}, kEnemyNation);
    shielded.setDefenseState(defense_type::Shield, 0.0f);
    EXPECT_TRUE(finder.isValidTarget(&shielded, 100.0f));
}

// MA 0x0019a790 FilterByCone, MA 0x0019a6a0 FilterByCylinder, MA 0x0019a640
// SortCandidates: the valid targets in the cone, then in the cylinder scored
// by their squared distance to the axis, sorted by score.
TEST_F(G14TargetFinder, FiltersAndSort) {
    TargetFinder finder(&vehicle);
    TestMover near(Vec3{1.0f, 0.0f, 20.0f}, kEnemyNation);
    TestMover centre(Vec3{0.0f, 0.0f, 30.0f}, kEnemyNation);
    TestMover wide(Vec3{30.0f, 0.0f, 30.0f}, kEnemyNation);
    TestMover friendly(Vec3{0.0f, 0.0f, 25.0f}, kOwnNation);
    std::vector<void*> nodes = {near.node.get(), wide.node.get(), friendly.node.get(), centre.node.get()};

    EngageCone cone;
    cone.set(Vec3{0.0f, 0.0f, 0.0f}, Vec3{0.0f, 0.0f, 1.0f}, 100.0f, 10.0f);
    std::vector<TargetCandidate> inCone;
    EXPECT_EQ(finder.filterByCone(cone, 200.0f, nodes, inCone), 2);
    ASSERT_EQ(inCone.size(), 2u);
    EXPECT_EQ(inCone[0].entity, &near);
    EXPECT_EQ(inCone[0].uid, near.uid());
    EXPECT_EQ(inCone[0].aimPoint, (Vec3{1.0f, 0.0f, 20.0f}));
    EXPECT_EQ(inCone[1].entity, &centre);

    EngageCylinder cylinder;
    cylinder.set(Vec3{0.0f, 0.0f, 0.0f}, Vec3{0.0f, 0.0f, 1.0f}, 12.0f);
    std::vector<TargetCandidate> out;
    TargetList targets; // empty: no previous targets
    EXPECT_EQ(finder.filterByCylinder(cylinder, inCone, out, &targets), 2);
    ASSERT_EQ(out.size(), 2u);
    // The shipped projection overshoots by 1/0.9398 along the axis (see
    // G14Engage.Cylinder): the target 1 off the axis at 20 scores better
    // than the one on the axis at 30.
    const auto overshoot = [](float along) { return along / 0.9398f - along; };
    EXPECT_NEAR(out[0].score, 1.0f + overshoot(20.0f) * overshoot(20.0f), 1e-4f);
    EXPECT_NEAR(out[1].score, overshoot(30.0f) * overshoot(30.0f), 1e-4f);
    EXPECT_EQ(inCone[0].score, out[0].score) << "the cone list's record is scored in place";
    TargetFinder::sortCandidates(out);
    EXPECT_EQ(out[0].entity, &near);
    EXPECT_EQ(out[1].entity, &centre);

    // MA 0x00199b80 TargetFinder::ContainsUID
    std::vector<TargetCandidate> listed(2);
    listed[0].uid = 5;
    listed[1].uid = 9;
    EXPECT_TRUE(TargetFinder::containsUid(listed, 9));
    EXPECT_FALSE(TargetFinder::containsUid(listed, 6));
}

// MA 0x0019a640: STLport's sort keeps the order its introsort leaves equal
// scores in (17 and more records take the unguarded insertion path).
TEST_F(G14TargetFinder, SortIsStlport) {
    std::vector<TargetCandidate> list;
    for (std::uint32_t i = 0; i < 40; ++i) {
        TargetCandidate c;
        c.uid = i;
        c.score = static_cast<float>((i * 7) % 5);
        list.push_back(c);
    }
    std::vector<TargetCandidate> expected = list;
    engine::stlport::sort(
        expected.begin(), expected.end(),
        [](const TargetCandidate& a, const TargetCandidate& b) { return a.score < b.score; });
    TargetFinder::sortCandidates(list);
    for (std::size_t i = 0; i < list.size(); ++i) {
        EXPECT_EQ(list[i].uid, expected[i].uid) << i;
        if (i > 0) {
            EXPECT_LE(list[i - 1].score, list[i].score);
        }
    }
}

// MA 0x00199e10 TargetFinder::AssignTargets: with no scene to query, every
// candidate has a line of fire (unit G43's MAWpnGrp::HasLineOfFire); the
// first `maxTargets` go to the list and the input scale drops.
TEST_F(G14TargetFinder, AssignWithoutAScene) {
    TargetFinder finder(&vehicle);
    std::vector<TargetCandidate> list(3);
    float scale = 1.0f;
    Ray ray;
    TargetList targets;
    EXPECT_EQ(finder.assignTargets(ray, list, 2, &targets, &scale), 2);
    EXPECT_EQ(targets.current().size(), 2u);
    EXPECT_NE(scale, 1.0f);
}

// MA 0x00199aa0 TargetFinder::InCone, MA 0x00199b10 InCylinder: the target
// point (the target node), else the body's position; nothing without either.
TEST_F(G14TargetFinder, InConeAndCylinder) {
    TestMover target(Vec3{0.0f, 0.0f, 30.0f}, kEnemyNation);
    EngageCone cone;
    cone.set(Vec3{}, Vec3{0.0f, 0.0f, 1.0f}, 100.0f, 5.0f);
    EngageCylinder cylinder;
    cylinder.set(Vec3{}, Vec3{0.0f, 0.0f, 1.0f}, 12.0f);
    float cosine = 0.0f;
    EXPECT_TRUE(TargetFinder::inCone(cone, target, &cosine));
    EXPECT_EQ(cosine, 1.0f);
    EXPECT_TRUE(TargetFinder::inCylinder(cylinder, target));

    MAMover bare; // no node, no body
    EXPECT_FALSE(TargetFinder::inCone(cone, bare, nullptr));
    EXPECT_FALSE(TargetFinder::inCylinder(cylinder, bare));
    bare.setPosition(Vec3{0.0f, 0.0f, 40.0f});
    bare.createPhysicsBody();
    EXPECT_TRUE(TargetFinder::inCone(cone, bare, nullptr)) << "the body's position";
}

// --- ReticleCaster ------------------------------------------------------------------------------

// MA 0x00197b90 ReticleCaster::IsFriendly; MA 0x00197cd0 GetAimPoint without
// a scene (OpenMA) and with a target: its target point.
TEST(G14ReticleCaster, FriendlyAndAimPoint) {
    TestMover vehicle(Vec3{}, kOwnNation);
    ReticleCaster caster(nullptr, &vehicle);
    EXPECT_TRUE(caster.isFriendly(TestMover(Vec3{}, kOwnNation)));
    EXPECT_TRUE(caster.isFriendly(TestMover(Vec3{}, 6)));
    EXPECT_FALSE(caster.isFriendly(TestMover(Vec3{}, kEnemyNation)));
    ReticleCaster lone(nullptr, nullptr);
    EXPECT_TRUE(lone.isFriendly(TestMover(Vec3{}, kEnemyNation)));

    Ray ray;
    ray.set(Vec3{0.0f, 1.0f, 0.0f}, Vec3{0.0f, 0.0f, 1.0f});
    Vec3 point;
    bool damageable = true;
    bool friendly = true;
    std::uint32_t uid = 7;
    EXPECT_FALSE(caster.getAimPoint(ray, 100.0f, nullptr, &point, &damageable, &friendly, &uid));
    EXPECT_EQ(point, (Vec3{0.0f, 1.0f, 100.0f})) << "the ray's end";
    EXPECT_FALSE(damageable);
    EXPECT_FALSE(friendly);
    EXPECT_EQ(uid, 7u) << "untouched without a hit";

    TestMover target(Vec3{5.0f, 0.0f, 60.0f}, kEnemyNation);
    damageable = true;
    friendly = true;
    EXPECT_TRUE(caster.getAimPoint(ray, 100.0f, &target, &point, &damageable, &friendly, &uid));
    EXPECT_EQ(point, (Vec3{5.0f, 0.0f, 60.0f}));
    EXPECT_TRUE(damageable) << "only the friendly flag is cleared for a target";
    EXPECT_FALSE(friendly);
}

// --- Reticle -------------------------------------------------------------------------------------

// MA 0x00197ff0 Reticle::Reticle, MA 0x00197fc0 SetShellGroup, MA 0x00197e40
// FindFarthestCarat, MA 0x00197f40 PlaceMarker.
TEST(G14Reticle, ShellsCaratsAndMarkers) {
    Reticle reticle;
    EXPECT_EQ(reticle.shellGroup(), 0);
    for (int i = 0; i < Reticle::kCaratCount; ++i)
        EXPECT_EQ(std::bit_cast<std::uint32_t>(reticle.caratDistance(i)), 0x7e967699u);
    EXPECT_EQ(reticle.lockMarkerCount(), 0u);
    EXPECT_EQ(reticle.caratCount(), 0u);

    reticle.setShellGroup(-1);
    EXPECT_EQ(reticle.shellGroup(), 0);
    reticle.setShellGroup(2);
    EXPECT_EQ(reticle.shellGroup(), 2);
    reticle.setShellGroup(5);
    EXPECT_EQ(reticle.shellGroup(), 3);

    for (int i = 0; i < Reticle::kCaratCount; ++i)
        reticle.setCaratDistance(i, 10.0f);
    EXPECT_EQ(reticle.findFarthestCarat(), 0) << "the first of equal ones";
    reticle.setCaratDistance(4, 30.0f);
    reticle.setCaratDistance(7, 30.0f);
    EXPECT_EQ(reticle.findFarthestCarat(), 4);
    reticle.setCaratDistance(9, 31.0f);
    EXPECT_EQ(reticle.findFarthestCarat(), 9);
    for (int i = 0; i < Reticle::kCaratCount; ++i)
        reticle.setCaratDistance(i, -5.0f);
    EXPECT_EQ(reticle.findFarthestCarat(), 0) << "nothing above -1";

    // No nodes loaded (no resource cache): nothing placed, but a carat's
    // distance is recorded.
    Transform rotation;
    rotation.setIdentityEuler();
    EXPECT_FALSE(reticle.placeMarker(3, Vec3{}, rotation, 42.0f));
    EXPECT_EQ(reticle.caratDistance(3), 42.0f);
    EXPECT_FALSE(reticle.placeMarker(3, Vec3{}, rotation, -1.0f));
    EXPECT_EQ(reticle.caratDistance(3), 42.0f) << "a lock marker records no distance";
}

// MA 0x00198bf0 GetShellTextureName, MA 0x00198e20 GetCoreTextureName: one
// local player (or none) uses the full-size textures.
TEST(G14Reticle, TextureNames) {
    EXPECT_EQ(Reticle::shellTextureName(-1), "");
    EXPECT_EQ(Reticle::shellTextureName(10), "");
    EXPECT_EQ(Reticle::shellTextureName(0), "\\Sprites\\Targeting\\reticle shell\\shell_autocannon.tif");
    EXPECT_EQ(Reticle::shellTextureName(6), "\\Sprites\\Targeting\\reticle shell\\shell_ppc.tif");
    EXPECT_EQ(Reticle::shellTextureName(9), "\\Sprites\\Targeting\\reticle shell\\shell_lava.tif");
    EXPECT_EQ(Reticle::coreTextureName(2), "\\Sprites\\Targeting\\reticle core\\core_friendly.tif");
    EXPECT_EQ(Reticle::coreTextureName(7), "\\Sprites\\Targeting\\reticle core\\core_null.tif");
}

// MA 0x00198700 Reticle::DrawHealthBar: the gate 0x0038966e is closed in
// retail (answers true without drawing).
TEST(G14Reticle, HealthBarGate) {
    Reticle reticle;
    EXPECT_FALSE(Reticle::healthBarsEnabled());
    EXPECT_TRUE(reticle.drawHealthBar(Vec2{320.0f, 240.0f}, 0.5f));
}

// --- MAPlayerHUD -----------------------------------------------------------------------------------

// MA 0x00185190 MAPlayerHUD::MAPlayerHUD, MA 0x00199380
// PlayerTargeting::PlayerTargeting.
TEST(G14PlayerHUD, Constructor) {
    MAPlayerHUD hud;
    EXPECT_FALSE(hud.fireEnabled());
    EXPECT_FALSE(hud.targetingDisabled());
    EXPECT_FALSE(hud.isStickyLock());
    EXPECT_EQ(hud.activeBarrels(), 1);
    EXPECT_EQ(hud.maxAimPitch(), 30.0f);
    EXPECT_EQ(hud.minAimPitch(), -25.0f);
    EXPECT_EQ(hud.range(), 100.0f);
    EXPECT_EQ(hud.engageArc(), 4.0f);
    EXPECT_EQ(hud.cylinderRadius(), 12.0f);
    EXPECT_EQ(hud.timeToLock(), 0.0f);
    EXPECT_EQ(hud.loseLockRate(), 1.0f);
    EXPECT_EQ(hud.reticleScreen(), (Vec2{320.0f, 240.0f}));
    EXPECT_EQ(hud.aimPoint(), (Vec3{1.0f, 0.0f, 0.0f}));
    EXPECT_EQ(hud.inputScale(), 1.0);
    EXPECT_FALSE(hud.byteF1());
    EXPECT_EQ(hud.aimPitchOffset(), 0.0f);
    EXPECT_EQ(hud.unknown154(), 0.0f);
    EXPECT_EQ(hud.unknown158(), 64.0f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(hud.reticleScreenY()), 0x3eb33333u);
    EXPECT_EQ(hud.targetFinder(), nullptr);
    ASSERT_NE(hud.targetList(), nullptr) << "unit G43's TargetList (+0x3c)";
    EXPECT_FALSE(hud.targetList()->hasTargets());
}

// The slots that set and get fields (MA 0x00185140, 0x001852a0-0x00185340,
// 0x00199530, 0x0005bf00, 0x0001f680).
TEST(G14PlayerHUD, Slots) {
    MAPlayerHUD hud;
    PlayerTargeting& aim = hud;
    aim.setTargetingParams(450.0f, 2.86f, 11.0f, true, 0.5f, 2.0f);
    EXPECT_EQ(hud.range(), 450.0f);
    EXPECT_EQ(hud.engageArc(), 2.86f);
    EXPECT_EQ(hud.cylinderRadius(), 11.0f);
    EXPECT_TRUE(hud.seekerGroup());
    EXPECT_EQ(hud.timeToLock(), 0.5f);
    EXPECT_EQ(hud.loseLockRate(), 2.0f);
    aim.beginStickyLock();
    EXPECT_TRUE(aim.isStickyLock());
    aim.endStickyLock();
    EXPECT_FALSE(aim.isStickyLock());
    aim.setFireEnabled(true);
    EXPECT_TRUE(aim.fireEnabled());
    aim.setTargetingDisabled(true);
    EXPECT_TRUE(aim.targetingDisabled());
    aim.adjustAimPitchLimits(5.0f, -5.0f);
    EXPECT_EQ(hud.maxAimPitch(), 35.0f);
    EXPECT_EQ(hud.minAimPitch(), -30.0f);
    aim.setMinAimPitch(-10.0f);
    aim.setMaxAimPitch(10.0f);
    EXPECT_EQ(hud.minAimPitch(), -10.0f);
    EXPECT_EQ(hud.maxAimPitch(), 10.0f);
    aim.setReticleScreenY(0.5f);
    EXPECT_EQ(hud.reticleScreenY(), 0.5f);
    aim.setReticleGroup(5);
    EXPECT_EQ(hud.reticle().shellGroup(), 3);
    EXPECT_FALSE(aim.flag6Or(false));
    EXPECT_TRUE(aim.flag6Or(true));
    aim.setFlagD8(true);
    EXPECT_TRUE(hud.flagD8());
    Ray ray;
    EXPECT_TRUE(aim.reticleRay(&ray, false)) << "no targets: the ray as it is";
}

// MA 0x001856c0 MAPlayerHUD::GetCaratBob: from 1, up by 4 a second to 3, then
// down to 1.
TEST(G14PlayerHUD, CaratBob) {
    MAPlayerHUD::resetCaratBobForTests();
    Timer& timer = engine::gameTimer();
    timer.reset(0.0);
    // A frame step of 0.1 s through the fixed-step path.
    timer.step(0.1, 0.0);
    ASSERT_DOUBLE_EQ(timer.frameDt(), 0.1);
    std::vector<float> values;
    for (int i = 0; i < 12; ++i)
        values.push_back(static_cast<float>(MAPlayerHUD::caratBob()));
    EXPECT_FLOAT_EQ(values[0], 1.4f);
    EXPECT_FLOAT_EQ(values[3], 2.6f);
    EXPECT_EQ(values[4], 3.0f) << "clamped to 3, falling next";
    EXPECT_FLOAT_EQ(values[5], 2.6f);
    EXPECT_EQ(values[9], 1.0f) << "clamped to 1, rising next";
    EXPECT_FLOAT_EQ(values[10], 1.4f);
    MAPlayerHUD::resetCaratBobForTests();
    timer.reset(0.0);
}

// MA 0x00186bb0 MAPlayerHUD::Update: without a camera node it stops after
// refreshing the camera; MA 0x00186c80 Render draws nothing without one.
TEST(G14PlayerHUD, UpdateWithoutCamera) {
    game::registerAll(engine::registry());
    engine::MoeEntityLibrary library;
    TestMover vehicle(Vec3{}, kOwnNation);
    MAPlayerHUD hud;
    hud.init(&library, nullptr, 0x1234, &vehicle);
    EXPECT_NE(hud.targetFinder(), nullptr);
    EXPECT_NE(hud.reticleCaster(), nullptr);
    EXPECT_EQ(hud.vehicle(), &vehicle);
    EXPECT_EQ(hud.cameraUid(), 0x1234u);
    EXPECT_EQ(hud.cameraEntity(), nullptr);
    hud.update(true);
    EXPECT_TRUE(hud.groupInRange());
    EXPECT_EQ(hud.aimPoint(), (Vec3{1.0f, 0.0f, 0.0f})) << "stopped before the rays";
    EXPECT_FALSE(hud.render());
}

// MA 0x00185880 UpdateMechAimRay, MA 0x00185770 ComputeMechAimRay: the ray
// from the body's position raised by the muzzle height, along the body's
// heading and pitch; the aim point at the range.
TEST(G14PlayerHUD, MechAimRay) {
    TestMover vehicle(Vec3{10.0f, 0.0f, 20.0f}, kOwnNation);
    vehicle.createPhysicsBody();
    engine::MoePhysicsBody* body = vehicle.physicsBody();
    ASSERT_NE(body, nullptr);
    body->state().heading = 90.0f; // +x
    engine::MoeEntityLibrary library;
    MAPlayerHUD hud;
    hud.init(&library, nullptr, 0, &vehicle);
    EXPECT_EQ(hud.range(), 0.0f) << "SelectWeaponGroup without a loadout: range 0";
    hud.setTargetingParams(100.0f, 4.0f, 12.0f, false, 0.0f, 1.0f);
    EXPECT_TRUE(hud.updateMechAimRay());
    const Ray& ray = hud.mechAimRay();
    EXPECT_EQ(ray.origin, (Vec3{10.0f, 0.0f, 20.0f})) << "no muzzle offset without a loadout";
    EXPECT_NEAR(ray.dir.x, 1.0f, 1e-6f);
    EXPECT_NEAR(ray.dir.y, 0.0f, 1e-6f);
    EXPECT_NEAR(ray.dir.z, 0.0f, 1e-6f);
    EXPECT_NEAR(hud.aimPoint().x, 110.0f, 1e-4f);
    EXPECT_NEAR(hud.aimPoint().z, 20.0f, 1e-4f);
}

// MA 0x00185430 BuildEngageCone, MA 0x001854b0 BuildEngageCylinder need the
// camera node (unit G15's MACamera +0x9c, pending): none here, so the
// acquisition never runs; MA 0x00185ef0 UpdateTargetAimPoints with no target
// and no scene aims at the reticle ray's end and records a point target.
TEST(G14PlayerHUD, AimPointWithoutTargets) {
    TestMover vehicle(Vec3{}, kOwnNation);
    engine::MoeEntityLibrary library;
    MAPlayerHUD hud;
    hud.init(&library, nullptr, 0, &vehicle);
    hud.updateTargetAimPoints();
    EXPECT_FALSE(hud.reticleHit());
    EXPECT_EQ(hud.hoverUid(), 0u);
    EXPECT_FALSE(hud.hitFriendly());
    hud.setTargetingDisabled(true);
    hud.updateTargetAimPoints();
    EXPECT_FALSE(hud.hasTargets());
    EXPECT_TRUE(hud.targetsNeedReacquire()) << "no targets: reacquire";
}

// MA 0x00185a50: 1 without a camera.
TEST(G14PlayerHUD, ViewportMetricWithoutCamera) {
    MAPlayerHUD hud;
    EXPECT_EQ(hud.viewportMetric(4.0f), 1);
}

// MAPlayer::CreateHUD (MA 0x000d3580, unit G03) now makes the HUD: for a
// corporal with a loadout only; the player may fire (slot 22).
TEST(G14PlayerHUD, MadeByThePlayer) {
    game::registerAll(engine::registry());
    MAPlayer player;
    TestMover vehicle(Vec3{}, kOwnNation);
    EXPECT_FALSE(player.createHUD(&vehicle)) << "no loadout, no HUD";
    EXPECT_EQ(player.hud(), nullptr);
}
