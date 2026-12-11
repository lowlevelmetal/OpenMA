#pragma once

// PlayerTargeting (unit G14, local/re/maps/camera.md 10; vtable 0x003126f8,
// 27 slots, 0xe8 bytes), the base of the player's HUD (MAPlayerHUD): what the
// player's weapons aim with. It keeps the library, the scene, the camera
// (entity, UID and node), the vehicle and its torso, the selected weapon
// group's muzzle offset and active barrel count, the target list the weapons
// fire at (+0x3c, unit G43's TargetList) and the aim pitch limits.
//
// Slots 6-8, 14-18 and 26 are _purecall here (MAPlayerHUD gives them).
// Slot 23 (MA 0x0005bf00) and slot 25 (MA 0x0001f680) are /OPT:ICF byte
// getters (of +4 and +5) shared with unrelated classes.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class CameraNode;
class MoeEntity;
class MoeEntityLibrary;
class MoePhysicsBody;
class SceneMgr;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MACorporal;
class TargetList;
struct TargetRecord;

class PlayerTargeting {
public:
    // MA 0x00199380 PlayerTargeting::PlayerTargeting: every field 0 but one
    // active barrel, the target list constructed, the pitch limits 30 and
    // -25.
    PlayerTargeting();
    // slot 0 MA 0x001993f0 PlayerTargeting::`scalar deleting dtor', MA
    // 0x00199300 PlayerTargeting::~PlayerTargeting (the target list destroyed).
    virtual ~PlayerTargeting();
    PlayerTargeting(const PlayerTargeting&) = delete;
    PlayerTargeting& operator=(const PlayerTargeting&) = delete;

    // slot 1 (+0x04) MA 0x00199770 PlayerTargeting::Init(library, scene,
    // cameraUid, vehicle): the pointers, the vehicle's selected weapon group
    // (slot 4), the camera (slot 3), the terrain, and for a mech its torso
    // node and torso body.
    virtual void init(engine::MoeEntityLibrary* library, engine::SceneMgr* scene, std::uint32_t cameraUid,
                      engine::MoeEntity* vehicle);
    // slot 2 (+0x08) MA 0x00185320 (unnamed): byte +6 (0; no writer found) or
    // `value`.
    virtual bool flag6Or(bool value) const { return m_flag6 || value; }
    // slot 3 (+0x0c) MA 0x00199330 PlayerTargeting::SetCamera(uid): the UID,
    // the camera entity (library lookup) and, for an MACamera, its node.
    virtual void setCamera(std::uint32_t cameraUid);
    // slot 4 (+0x10) MA 0x001995f0 PlayerTargeting::SelectWeaponGroup(group):
    // with a loadout, the group's active barrels, its muzzle offset and its
    // targeting parameters (range, engage arc, cylinder radius, seeker, time
    // to lock, lose-lock rate; without one 0, 4, 12, no, 0 and 1) given to
    // slot 5, then the reticle's group (slot 26).
    virtual void selectWeaponGroup(std::int32_t group);
    // slot 5 (+0x14) MA 0x00199310 PlayerTargeting::SetTargetingParams: nothing.
    virtual void setTargetingParams(float /*range*/, float /*arc*/, float /*cylinderRadius*/, bool /*seeker*/,
                                    float /*timeToLock*/, float /*loseLockRate*/) {}
    // slots 6-8 (_purecall): the HUD's Update, Render and DrawMarkers.
    virtual void update(bool groupInRange) = 0;
    virtual bool render() = 0;
    virtual void drawMarkers(bool skip) = 0;
    // slot 9 (+0x24) MA 0x001852a0 (named maybe_MAPlayerHUD::SetFlagD8):
    // byte +0xd8 (no reader found).
    virtual void setFlagD8(bool value) { m_flagD8 = value; }
    // slots 10-12 (+0x28, +0x2c, +0x30) MA 0x001852b0, 0x001852c0,
    // 0x001852d0: the sticky lock (+7) the weapon trigger holds
    // (MACorporal::SetWeaponTrigger, camera.md 10.4).
    virtual void beginStickyLock() { m_stickyLock = true; }
    virtual void endStickyLock() { m_stickyLock = false; }
    virtual bool isStickyLock() const { return m_stickyLock; }
    // slot 13 (+0x34) MA 0x00199320 PlayerTargeting::GetTargetList: +0x3c
    // (null while unit G43's TargetList is pending).
    virtual TargetList* targetList() const { return m_targets; }
    // slots 14-18 (_purecall): the HUD's GetLockedEntity, GetReticleRay,
    // GetPrimaryTarget, GetInputScale and SetReticleScreenY.
    virtual engine::MoeEntity* lockedEntity() const = 0;
    virtual bool reticleRay(Ray* out, bool refresh) = 0;
    virtual bool primaryTarget(TargetRecord* out) const = 0;
    virtual X87 inputScale() const = 0;
    virtual void setReticleScreenY(float fraction) = 0;
    // slot 19 (+0x4c) MA 0x00199530 PlayerTargeting::AdjustAimPitchLimits:
    // each limit plus its delta.
    virtual void adjustAimPitchLimits(float maxDelta, float minDelta);
    // slots 20, 21 (+0x50, +0x54) MA 0x001852e0, 0x001852f0: +0xe0, +0xdc.
    virtual void setMinAimPitch(float degrees) { m_minAimPitch = degrees; }
    virtual void setMaxAimPitch(float degrees) { m_maxAimPitch = degrees; }
    // slot 22 (+0x58) MA 0x00185300 (named MAPlayerHUD::SetFireEnabled) and
    // slot 23 (+0x5c) MA 0x0005bf00 (an /OPT:ICF getter): +4, whether the
    // player may fire (MAPlayer::CreateHUD sets it).
    virtual void setFireEnabled(bool on) { m_fireEnabled = on; }
    virtual bool fireEnabled() const { return m_fireEnabled; }
    // slot 24 (+0x60) MA 0x00185310 and slot 25 (+0x64) MA 0x0001f680 (an
    // /OPT:ICF getter): +5, targeting disabled (no writer found in retail).
    virtual void setTargetingDisabled(bool on) { m_targetingDisabled = on; }
    virtual bool targetingDisabled() const { return m_targetingDisabled; }
    // slot 26 (_purecall): the HUD's SetReticleGroup.
    virtual void setReticleGroup(std::int32_t group) = 0;

    // MA 0x00199410 PlayerTargeting::GetGroupMuzzleCentroid(out, loadout,
    // group): the average world position of the current barrel nodes of the
    // weapon groups of `group` in its selected slot (for group 6: of the
    // groups 0-2 and 5). False (and zero) when there is none.
    bool groupMuzzleCentroid(Vec3& out, engine::MoeEntity* loadout, std::int32_t group) const;
    // MA 0x00199560 PlayerTargeting::ComputeMuzzleOffset(out, loadout, group):
    // the centroid less the vehicle's position, its height at least 2 (a
    // height of 0 or less becomes 2); `out` unchanged without a centroid.
    void computeMuzzleOffset(Vec3& out, engine::MoeEntity* loadout, std::int32_t group) const;
    // MA 0x001996f0 PlayerTargeting::FindTerrain: +0x20, the first MATerrain
    // child of the library's root (its +0x98).
    void findTerrain();

    // --- fields ---------------------------------------------------------------------
    engine::MoeEntityLibrary* library() const { return m_library; }
    engine::SceneMgr* scene() const { return m_scene; }
    engine::CameraNode* cameraNode() const { return m_cameraNode; }
    engine::MoeEntity* cameraEntity() const { return m_cameraEntity; }
    std::uint32_t cameraUid() const { return m_cameraUid; }
    MACorporal* vehicle() const { return m_vehicle; }
    void* terrain() const { return m_terrain; }
    engine::MoePhysicsBody* torsoBody() const { return m_torsoBody; }
    engine::SceneNode* torsoNode() const { return m_torsoNode; }
    const Vec3& muzzleOffset() const { return m_muzzleOffset; }
    std::int32_t activeBarrels() const { return m_activeBarrels; }
    float maxAimPitch() const { return m_maxAimPitch; }
    float minAimPitch() const { return m_minAimPitch; }
    std::uint8_t selectedGroup() const { return m_selectedGroup; }
    // +0xe4: written directly by MAPlayer::OnWeaponGroupSelected (MA
    // 0x000d2460) after slot 4.
    void setSelectedGroup(std::uint8_t group) { m_selectedGroup = group; }
    bool flagD8() const { return m_flagD8; }

protected:
    bool m_fireEnabled = false;                    // +0x04
    bool m_targetingDisabled = false;              // +0x05
    bool m_flag6 = false;                          // +0x06 (no writer found)
    bool m_stickyLock = false;                     // +0x07
    engine::MoeEntityLibrary* m_library = nullptr; // +0x08
    engine::SceneMgr* m_scene = nullptr;           // +0x0c
    engine::CameraNode* m_cameraNode = nullptr;    // +0x10 the camera entity's node (MACamera +0x9c)
    engine::MoeEntity* m_cameraEntity = nullptr;   // +0x14
    std::uint32_t m_cameraUid = 0;                 // +0x18
    MACorporal* m_vehicle = nullptr;               // +0x1c
    void* m_terrain = nullptr;                     // +0x20 (MATerrain +0x98; no reader in this unit)
    engine::MoePhysicsBody* m_torsoBody = nullptr; // +0x24 (MAMech +0x23c)
    engine::SceneNode* m_torsoNode = nullptr;      // +0x28 (MAMech +0x4b0)
    Vec3 m_muzzleOffset;                           // +0x2c
    std::int32_t m_activeBarrels = 1;              // +0x38
    TargetList* m_targets = nullptr;               // +0x3c (0x9c bytes, embedded in the original)
    bool m_flagD8 = false;                         // +0xd8
    float m_maxAimPitch = 30.0f;                   // +0xdc
    float m_minAimPitch = -25.0f;                  // +0xe0
    std::uint8_t m_selectedGroup = 0;              // +0xe4
};

} // namespace ma::game
