#include "game/hud/PlayerTargeting.h"

#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/CameraNode.h"
#include "engine/terrain/TerrainSceneNode.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraNode.h"
#include "game/entity/MACorporal.h"
#include "game/hud/G14Pending.h"
#include "game/mech/MAMech.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/world/GameClassIds.h"
#include "game/world/terrain/MATerrain.h"

namespace ma::game {

namespace pending = g14_pending;
using engine::MoeEntity;

namespace {

// SelectWeaponGroup's defaults without a loadout (MA 0x001995f0).
constexpr float kDefaultArc = 4.0f;
constexpr float kDefaultCylinderRadius = 12.0f;
constexpr float kDefaultLoseLockRate = 1.0f;
// ComputeMuzzleOffset's floor for the height (MA 0x00199560).
constexpr float kMinMuzzleHeight = 2.0f;
// GetGroupMuzzleCentroid's "every group" index and the groups it takes.
constexpr std::int32_t kAllGroups = 6;

} // namespace

// MA 0x00199380 PlayerTargeting::PlayerTargeting
PlayerTargeting::PlayerTargeting() : m_targets(std::make_unique<TargetList>()) {} // MA 0x00116640 on +0x3c

// MA 0x001993f0, MA 0x00199300 PlayerTargeting::~PlayerTargeting
PlayerTargeting::~PlayerTargeting() = default; // the target list's MA 0x001166d0

// MA 0x00199770 PlayerTargeting::Init. The weapon group is selected before
// the camera, the terrain and the torso are known.
void PlayerTargeting::init(engine::MoeEntityLibrary* library, engine::SceneMgr* scene,
                           std::uint32_t cameraUid, MoeEntity* vehicle) {
    m_library = library;
    m_scene = scene;
    m_vehicle = asCorporal(vehicle);
    // OpenMA: the original reads the vehicle's +0x104 unchecked (the HUD is
    // made for a corporal with a loadout).
    selectWeaponGroup(m_vehicle != nullptr ? m_vehicle->selectedWeaponGroup() : 0); // slot 4
    setCamera(cameraUid);                                                           // slot 3
    findTerrain();
    if (vehicle != nullptr && vehicle->isKindOf(class_ids::MAMech())) {
        m_torsoNode = asMech(vehicle)->torsoNode(); // +0x4b0
        if (m_torsoNode != nullptr)
            m_torsoBody = &asMech(vehicle)->torsoBody(); // +0x23c
    }
}

// MA 0x00199330 PlayerTargeting::SetCamera. OpenMA: no library, no camera.
void PlayerTargeting::setCamera(std::uint32_t cameraUid) {
    m_cameraUid = cameraUid;
    m_cameraEntity = m_library != nullptr ? m_library->findInUidMap(cameraUid) : nullptr; // MA 0x0006bf10
    if (m_cameraEntity != nullptr && m_cameraEntity->isKindOf(class_ids::MACamera()))
        m_cameraNode = static_cast<MACamera*>(m_cameraEntity)->renderNode(); // +0x9c
    else
        m_cameraNode = nullptr;
}

// MA 0x001995f0 PlayerTargeting::SelectWeaponGroup. The overheated flag is
// asked once and given to the barrel count and the three ranges; the x87
// returns are stored as floats.
void PlayerTargeting::selectWeaponGroup(std::int32_t group) {
    MoeEntity* loadout = m_vehicle != nullptr ? m_vehicle->weaponLoadout() : nullptr; // +0xbc
    float range = 0.0f;
    float arc = kDefaultArc;
    float cylinderRadius = kDefaultCylinderRadius;
    bool seeker = false;
    float timeToLock = 0.0f;
    float loseLockRate = kDefaultLoseLockRate;
    if (loadout != nullptr) {
        const bool overheated = asWeaponLoadout(loadout)->isOwnerOverheated();
        m_activeBarrels = asWeaponLoadout(loadout)->countActiveBarrels(group, overheated, false);
        computeMuzzleOffset(m_muzzleOffset, loadout, group);
        range = static_cast<float>(asWeaponLoadout(loadout)->groupMaxRange(group, overheated, true));
        arc = static_cast<float>(asWeaponLoadout(loadout)->groupEngageArc(group, overheated, true));
        cylinderRadius =
            static_cast<float>(asWeaponLoadout(loadout)->groupEngageCylinder(group, overheated, true));
        seeker = asWeaponLoadout(loadout)->isGroupSeeker(group);
        timeToLock = static_cast<float>(asWeaponLoadout(loadout)->groupTimeToLock(group));
        loseLockRate = static_cast<float>(asWeaponLoadout(loadout)->groupLoseLockRate(group));
    }
    setTargetingParams(range, arc, cylinderRadius, seeker, timeToLock, loseLockRate); // slot 5
    setReticleGroup(group);                                                           // slot 26
}

// MA 0x00199530 PlayerTargeting::AdjustAimPitchLimits
void PlayerTargeting::adjustAimPitchLimits(float maxDelta, float minDelta) {
    m_maxAimPitch = static_cast<float>(static_cast<X87>(maxDelta) + m_maxAimPitch);
    m_minAimPitch = static_cast<float>(static_cast<X87>(minDelta) + m_minAimPitch);
}

// MA 0x00199410 PlayerTargeting::GetGroupMuzzleCentroid. Each sum is rounded
// to float; the reciprocal of the count is not.
bool PlayerTargeting::groupMuzzleCentroid(Vec3& out, MoeEntity* loadout, std::int32_t group) const {
    out = Vec3{0.0f, 0.0f, 0.0f};
    if (loadout == nullptr)
        return false;
    std::int32_t count = 0;
    for (MoeEntity* weaponGroup = asWeaponLoadout(loadout)->firstGroup(); weaponGroup != nullptr;
         weaponGroup = MAWeaponLoadout::nextGroup(weaponGroup)) {
        if (asWpnGrp(weaponGroup)->updateBayNode() == nullptr)
            continue;
        const std::int32_t index = asWpnGrp(weaponGroup)->fireClass(); // +0xa8
        const bool selected =
            index == group && asWpnGrp(weaponGroup)->upgradeLevel() == asWeaponLoadout(loadout)->level(group);
        if (!selected && !(group == kAllGroups && (index < 3 || index == 5)))
            continue;
        const Vec3 p = asWpnGrp(weaponGroup)->updateBayNode()->worldPosition(); // MA 0x0004c900
        out.x = static_cast<float>(static_cast<X87>(out.x) + p.x);
        out.y = static_cast<float>(static_cast<X87>(p.y) + out.y);
        out.z = static_cast<float>(static_cast<X87>(p.z) + out.z);
        ++count;
    }
    if (count <= 0)
        return false;
    const X87 inverse = 1.0 / static_cast<X87>(count);
    out.x = static_cast<float>(inverse * out.x);
    out.y = static_cast<float>(inverse * out.y);
    out.z = static_cast<float>(inverse * out.z);
    return true;
}

// MA 0x00199560 PlayerTargeting::ComputeMuzzleOffset
void PlayerTargeting::computeMuzzleOffset(Vec3& out, MoeEntity* loadout, std::int32_t group) const {
    Vec3 centroid;
    if (!groupMuzzleCentroid(centroid, loadout, group))
        return;
    const Vec3 position = m_vehicle->position(); // MA 0x000e7700
    out.x = static_cast<float>(static_cast<X87>(centroid.x) - position.x);
    out.y = static_cast<float>(static_cast<X87>(centroid.y) - position.y);
    out.z = static_cast<float>(static_cast<X87>(centroid.z) - position.z);
    if (out.y < 0.0f || out.y == 0.0f)
        out.y = kMinMuzzleHeight;
}

// MA 0x001996f0 PlayerTargeting::FindTerrain: the library's root (the folded
// "+8" getter MA 0x00071640), its first child of class name "MATerrain"
// (MA 0x0006bdf0). OpenMA: the original reads the child's +0x98 unchecked;
// without one the terrain is null.
void PlayerTargeting::findTerrain() {
    MoeEntity* root = m_library != nullptr ? m_library->root() : nullptr;
    MoeEntity* terrain = root != nullptr ? root->findChildByClassName("MATerrain") : nullptr;
    m_terrain = terrain != nullptr ? static_cast<MATerrain*>(terrain)->sceneNode() : nullptr;
}

} // namespace ma::game
