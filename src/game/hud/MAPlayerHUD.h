#pragma once

// MAPlayerHUD, the player's targeting HUD (unit G14, local/re/maps/camera.md
// 10-13; vtable 0x00311590, 27 slots, 0x268 bytes, base PlayerTargeting):
// MAPlayer +0xf4 and the player controllers' aim object. Each game frame
// (MAPlayer::UpdateHUD) it aims the mech's ray and the reticle's ray, acquires
// targets (engage cone and cylinder, the reticle hit, line of fire), keeps
// their lock timers and aim points, and places the lock markers and the
// objective carats; it gives the controllers the stick slow-down (0.3 while
// targets are assigned) and the weapons their target list. It draws the
// reticle and the targets' names (Game::RenderPlayerHUDs) and the markers
// (per view).
//
// Frame rate (PLAN 4.11): update (slot 6) runs in game frames; render (slot
// 7) and drawMarkers (slot 8) in drawn frames. The original's Render first
// refreshes the camera (slot 3) as Update does; the drawn frame does not
// write it (see render()).

#include "core/Math.h"
#include "game/hud/PlayerTargeting.h"
#include "game/hud/Reticle.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class CameraNode;
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class MACorporal;
class ReticleCaster;
class TargetFinder;
struct EngageCone;
struct EngageCylinder;

class MAPlayerHUD final : public PlayerTargeting {
public:
    // The defaults (MA 0x00185190).
    static constexpr float kDefaultRange = 100.0f;
    static constexpr float kDefaultEngageArc = 4.0f;
    static constexpr float kDefaultCylinderRadius = 12.0f;
    static constexpr float kReticleScreenY = 0.35f; // 0x3eb33333

    // MA 0x00185190 MAPlayerHUD::MAPlayerHUD: PlayerTargeting's, range 100,
    // engage arc 4, cylinder radius 12, lose-lock rate 1, the reticle at
    // (320, 240), the aim point (1, 0, 0), +0x158 = 64, input scale 1, the
    // reticle, its screen height 0.35.
    MAPlayerHUD();
    // slot 0 MA 0x00186eb0 MAPlayerHUD::`scalar deleting dtor', MA 0x00186e20
    // MAPlayerHUD::~MAPlayerHUD: the finder and the caster freed, the
    // reticle released, then PlayerTargeting's.
    ~MAPlayerHUD() override;

    // --- vtable 0x00311590 -------------------------------------------------------
    // slot 1 (+0x04) MA 0x00185360 MAPlayerHUD::Init: PlayerTargeting's, a
    // target finder and a reticle caster for the vehicle, and with a vehicle
    // the reticle's resources.
    void init(engine::MoeEntityLibrary* library, engine::SceneMgr* scene, std::uint32_t cameraUid,
              engine::MoeEntity* vehicle) override;
    // slot 3 (+0x0c) MA 0x001850d0 MAPlayerHUD::SetCamera: the third-person
    // camera that followed the torso stops (unless it is still the camera),
    // PlayerTargeting's, then a third-person camera follows the torso.
    void setCamera(std::uint32_t cameraUid) override;
    // slot 5 (+0x14) MA 0x00185140 MAPlayerHUD::SetTargetingParams
    void setTargetingParams(float range, float arc, float cylinderRadius, bool seeker, float timeToLock,
                            float loseLockRate) override;
    // slot 6 (+0x18) MA 0x00186bb0 MAPlayerHUD::Update(groupInRange)
    // (camera.md 10.1).
    void update(bool groupInRange) override;
    // slot 7 (+0x1c) MA 0x00186c80 MAPlayerHUD::Render: the reticle in its
    // mode (2 with targets assigned, else 1 or 3 for a damageable enemy or
    // friend under it, else 0) at its screen point, faded by the selected
    // group's charge after the trigger is held 500 ms, then the targets'
    // information. Drawn frames only; see the class comment.
    bool render() override;
    // slot 8 (+0x20) MA 0x001850c0 MAPlayerHUD::DrawMarkers: the reticle's.
    void drawMarkers(bool skip) override;
    // slot 14 (+0x38) MA 0x00185cc0 MAPlayerHUD::GetLockedEntity: with
    // targets, the first one's corporal (null without one).
    engine::MoeEntity* lockedEntity() const override;
    // slot 15 (+0x3c) MA 0x00185840 MAPlayerHUD::GetReticleRay(out, refresh):
    // the reticle ray; with targets only when asked to refresh it (and there
    // is a camera node), which recomputes it.
    bool reticleRay(Ray* out, bool refresh) override;
    // slot 16 (+0x40) MA 0x001850a0 MAPlayerHUD::GetPrimaryTarget: the first
    // current target record.
    bool primaryTarget(TargetRecord* out) const override;
    // slot 17 (+0x44) MA 0x00185350 MAPlayerHUD::GetInputScale (+0x164).
    X87 inputScale() const override { return m_inputScale; }
    // slot 18 (+0x48) MA 0x00185340 MAPlayerHUD::SetReticleScreenY (+0x260).
    void setReticleScreenY(float fraction) override { m_reticleScreenY = fraction; }
    // slot 26 (+0x68) MA 0x00185180 MAPlayerHUD::SetReticleGroup: the
    // reticle's shell group.
    void setReticleGroup(std::int32_t group) override { m_reticle.setShellGroup(group); }

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00185430 MAPlayerHUD::BuildEngageCone(out, scale): apex the camera
    // node's position, axis and length towards the aim point, half angle
    // scale * engage arc.
    EngageCone& buildEngageCone(EngageCone& out, float scale) const;
    // MA 0x001854b0 MAPlayerHUD::BuildEngageCylinder(out, scale)
    EngageCylinder& buildEngageCylinder(EngageCylinder& out, float scale) const;
    // MA 0x00185520 MAPlayerHUD::ComputeReticleRay: the camera ray through the
    // viewport point (half the width, 0.35 of the height), its origin moved
    // along it by the distance from the camera to the mech's aim origin.
    bool computeReticleRay();
    // MA 0x001855f0 MAPlayerHUD::ClampNearTargets(minDistance, ray): computes
    // a pulled-out point for each target nearer than `minDistance` and stores
    // it nowhere (the shipped code has no effect).
    void clampNearTargets(float minDistance, const Ray& ray);
    // MA 0x001856c0 MAPlayerHUD::GetCaratBob: one value for every HUD, from 1
    // to 3 and back at 4 per second of the frame step.
    static X87 caratBob();
    static void resetCaratBobForTests();
    // MA 0x00185770 MAPlayerHUD::ComputeMechAimRay(range, origin, outPoint,
    // outRay): the ray from `origin` along the forward of the vehicle body's
    // angles (plus the torso's heading and roll, and the aim pitch offset).
    bool computeMechAimRay(float range, const Vec3& origin, Vec3& outPoint, Ray& outRay) const;
    // MA 0x00185880 MAPlayerHUD::UpdateMechAimRay: from the body position
    // raised by the muzzle offset's height.
    bool updateMechAimRay();
    // MA 0x001858f0 MAPlayerHUD::InitNewTargetOffsets
    void initNewTargetOffsets();
    // MA 0x00185a50 (named maybe_MAPlayerHUD::GetViewportMetric): the viewport
    // width times `degrees` over the camera's field of view (1 without a
    // camera).
    std::int32_t viewportMetric(float degrees) const;
    // MA 0x00185aa0 MAPlayerHUD::IsHoverTargetValid
    bool isHoverTargetValid() const;
    // MA 0x00185b30 MAPlayerHUD::DrawTargetHealth(entity)
    bool drawTargetHealth(MACorporal& entity);
    // MA 0x00185c20 MAPlayerHUD::DrawTargetName(player, entity)
    bool drawTargetName(engine::MoeEntity* player, MACorporal& entity);
    // MA 0x00185d20 MAPlayerHUD::TargetsNeedReacquire (camera.md 10.3)
    bool targetsNeedReacquire();
    // MA 0x00185ef0 MAPlayerHUD::UpdateTargetAimPoints (camera.md 10.6)
    void updateTargetAimPoints();
    // MA 0x00186040 MAPlayerHUD::UpdateLockTimers (camera.md 10.5)
    void updateLockTimers();
    // MA 0x001861e0 MAPlayerHUD::AcquireTargets (camera.md 10.3)
    void acquireTargets();
    // MA 0x001862c0 MAPlayerHUD::ClampTargetPitch: no effect (as above).
    void clampTargetPitch();
    // MA 0x00186470 MAPlayerHUD::PlaceObjectiveCarats(rotation): the carats
    // over the current objective's corporals in view; answers how many.
    std::uint32_t placeObjectiveCarats(const Transform& rotation);
    // MA 0x001866f0 MAPlayerHUD::UpdateLockMarkers (camera.md 10.7)
    void updateLockMarkers();
    // MA 0x001869c0 MAPlayerHUD::DrawTargetInfo(uid)
    bool drawTargetInfo(std::uint32_t uid);
    // MA 0x00186a70 MAPlayerHUD::UpdateObjectiveCarats
    void updateObjectiveCarats();
    // MA 0x00186b10 MAPlayerHUD::DrawAllTargetInfo
    bool drawAllTargetInfo();

    // --- fields --------------------------------------------------------------------
    TargetFinder* targetFinder() const { return m_finder.get(); }
    ReticleCaster* reticleCaster() const { return m_caster.get(); }
    bool hasTargets() const { return m_hasTargets; }
    bool byteF1() const { return m_byteF1; }
    float range() const { return m_range; }
    float engageArc() const { return m_engageArc; }
    float cylinderRadius() const { return m_cylinderRadius; }
    bool seekerGroup() const { return m_seekerGroup; }
    float timeToLock() const { return m_timeToLock; }
    float loseLockRate() const { return m_loseLockRate; }
    const Ray& mechAimRay() const { return m_mechAimRay; }
    const Ray& reticleRayValue() const { return m_reticleRay; }
    const Vec2& reticleScreen() const { return m_reticleScreen; }
    const Vec3& aimPoint() const { return m_aimPoint; }
    float aimPitchOffset() const { return m_aimPitchOffset; }
    float unknown154() const { return m_unknown154; }
    float unknown158() const { return m_unknown158; }
    float markerSpin() const { return m_markerSpin; }
    bool reticleHit() const { return m_reticleHit; }
    bool hitDamageable() const { return m_hitDamageable; }
    bool hitFriendly() const { return m_hitFriendly; }
    Reticle& reticle() { return m_reticle; }
    const Reticle& reticle() const { return m_reticle; }
    engine::MoeEntity* followCamera() const { return m_followCamera; }
    std::uint32_t hoverUid() const { return m_hoverUid; }
    float reticleScreenY() const { return m_reticleScreenY; }
    bool groupInRange() const { return m_groupInRange; }

private:
    std::unique_ptr<TargetFinder> m_finder;          // +0xe8 (0x28 bytes)
    std::unique_ptr<ReticleCaster> m_caster;         // +0xec (8 bytes)
    bool m_hasTargets = false;                       // +0xf0
    bool m_byteF1 = false;                           // +0xf1 (no reader found)
    float m_range = kDefaultRange;                   // +0xf4
    float m_engageArc = kDefaultEngageArc;           // +0xf8 degrees
    float m_cylinderRadius = kDefaultCylinderRadius; // +0xfc
    bool m_seekerGroup = false;                      // +0x100
    float m_timeToLock = 0.0f;                       // +0x104
    float m_loseLockRate = 1.0f;                     // +0x108
    Ray m_mechAimRay;                                // +0x10c
    Ray m_reticleRay;                                // +0x124
    Vec2 m_reticleScreen{320.0f, 240.0f};            // +0x13c
    Vec3 m_aimPoint{1.0f, 0.0f, 0.0f};               // +0x144
    float m_aimPitchOffset = 0.0f;                   // +0x150 (never written)
    float m_unknown154 = 0.0f;                       // +0x154 (no reader found)
    float m_unknown158 = 64.0f;                      // +0x158 (no reader found)
    float m_markerSpin = 0.0f;                       // +0x15c radians
    bool m_reticleHit = false;                       // +0x160
    bool m_hitDamageable = false;                    // +0x161
    bool m_hitFriendly = false;                      // +0x162
    float m_inputScale = 1.0f;                       // +0x164
    Reticle m_reticle;                               // +0x168 (0xf0 bytes)
    engine::MoeEntity* m_followCamera = nullptr; // +0x258 the third-person camera told to follow the torso
    std::uint32_t m_hoverUid = 0;                // +0x25c the corporal under the reticle
    float m_reticleScreenY = kReticleScreenY;    // +0x260
    bool m_groupInRange = false;                 // +0x264
};

} // namespace ma::game
