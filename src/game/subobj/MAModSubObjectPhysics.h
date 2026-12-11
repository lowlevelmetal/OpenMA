#pragma once

// MAModSubObjectPhysics (MoeClassInfo 0x0034d280, 0x3b4 bytes, vtables
// 0x0030bd98 with 30 slots, 0x0030bd90 at +0x20, 0x0030bd88 at +0x24 and the
// node listener 0x0030bd80 at +0xc4; local/re/maps/subobj.md 5.1): the
// collapse pieces of buildings and the debris of wrecks. Once its time window
// opens, the modifier lets its bound node fall: an embedded physics body
// (a plain MoePhysicsBody, whose ground is at 0) starts from the node's
// local position and angles with a free velocity (Velocity, plus a 5.0 kick
// along the impact direction of a destroyed building), turns at the
// commanded rates within the angle limits, and moves the node every game
// frame. What happens when the piece reaches the ground depends on the mode
// Reset chose:
//   0 (the target is an MAEffect or an MAMech, or in the editor): the piece
//     and its sub-object are removed once it is MinimumY below the terrain;
//   1 (a small piece: its bounding sphere's radius under 8): it starts a
//     700 ms timer when it is within 0.1 of max(terrain, 0.1), fading out at
//     0.75 per second, then it is removed;
//   2 (any other piece): it starts a 1000 ms timer once it is at or below the
//     terrain, fading out at 2.0 per second, then it is removed.
//
// The editor slots 16-18 (MA 0x0015f790 DeclareAttributes, 0x0015fc70
// SetAttribute, 0x0015fe90 GetAttribute) are not ported.

#include "core/Vector.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeMsg;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MAModSubObjectPhysics : public MAModSubObject {
public:
    // The behaviours Reset chooses (+0x360).
    enum Mode : std::int32_t {
        kModeKillHeight = 0,  // removed below the terrain + MinimumY
        kModeSmallDebris = 1, // settles, fades at 0.75/s for 700 ms
        kModeLargeDebris = 2, // fades at 2.0/s for 1000 ms once on the ground
    };

    // MA 0x0015fa90 MAModSubObjectPhysics::MAModSubObjectPhysics:
    // MAModSubObject's, the body's (MA 0x00217d90); the turn percentages,
    // angle limits, angular speed and acceleration and Delay 0, not started,
    // gravity flag set, MinimumY -10, collision coefficient 0, no timer, fade
    // rates 0.75 and 2.0. (The saved position, the mode and Velocity are left
    // as they are: 0 here.)
    MAModSubObjectPhysics();
    // MA 0x001603e0 MAModSubObjectPhysics::Create (0x3b4 bytes from the
    // "Moe\MoeEntity" heap in the original)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0015fb70 MAModSubObjectPhysics::`scalar deleting dtor', MA
    // 0x0015f720 (the destructor: the body's MA 0x00216e70, then
    // MAModSubObject's); the listener's slot 0 MA 0x0015fa80.
    ~MAModSubObjectPhysics() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the parent's
    // answer; inherited). slot 3: MA 0x00120790 (true). slot 4: MA 0x00122450
    // ("MAModSubObject", inherited: the class does not name itself).
    // slot 9 (+0x24) MA 0x0015fb90 MAModSubObjectPhysics::Reset: the parent's
    // (false stops); with a bound node: not started, and the mode chosen
    // (above; mode 1 also sets the collision coefficient 1 - radius * 0.125).
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x0015f9a0 MAModSubObjectPhysics::CopyFrom: unless
    // keepIdentity, Velocity, the angle limits, turn percentages, angular
    // speed and acceleration, UseGravity, the started flag and MinimumY
    // (not Delay); then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0015f710 MAModSubObjectPhysics::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0015f990 (unnamed): "Physics - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 ("No description is available", inherited).
    // slot 23 (+0x5c) MA 0x001606d0 MAModSubObjectPhysics::Update: with a
    // bound node, when the time window is open (MA 0x00122590): the first
    // call starts (Start); later ones step the body by the frame's whole
    // milliseconds (gravity disabled when UseGravity is set), turn the node
    // (StepRotation), move it to the body's position and, outside the
    // editor, run the mode's check. True.
    bool isActiveNow() override;
    // slots 24-29: MAModSubObject's (inherited).

    // +0x20 slot 0: MA 0x00160790 MAModSubObjectPhysics::SaveProperties
    // (Velocity vec3; MaxHeading, MaxPitch, MaxRoll float; HeadingPercent,
    // PitchPercent, RollPercent int32; AngularSpeed, AngularAccel float;
    // Delay uint32 = StartTime; UseGravity, IsRunning int32; MinimumY
    // float), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00160fa0 MAModSubObjectPhysics::LoadProperties: the
    // same keys (UseGravity and IsRunning default to 0, the others to the
    // fields), the parent's, then a non-zero Delay becomes the StartTime
    // with timing flag 0x1; the parent's answer.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x0015f970 (unnamed; the message receiver of 14
    // sub-object modifier classes: Physics, Shield, UVAnimate, MoveFX,
    // CamShake, LensFilter, Show, AlphaFalloff, TreeRustle, TerrainHit,
    // Position, KillEntity, Blend, Scale): the parent's (MA 0x00131b00, the
    // message's type read), then the message's type read again. Nothing
    // else.
    void handleMessage(engine::MoeMsg& msg) override;

    // MA 0x00160040 MAModSubObjectPhysics::Start(node): the node's local
    // position saved and given to the body; terrain follow in mode 1 only;
    // no steering, no drive; the collision coefficient; mass 1; the angular
    // speed and acceleration as the rotation limits; the turn percentages
    // (heading, pitch, roll; clamped). A target that is exactly an
    // MABuildingDestroyed adds 5.0 times its impact direction to Velocity
    // (after asking for the game RNG, whose answer is dropped). The free
    // velocity becomes Velocity, the body's angles the node's rotation as
    // Euler angles.
    void start(engine::SceneNode& node);
    // MA 0x001601e0 MAModSubObjectPhysics::StepRotation(node): each of the
    // body's angles is held at its limit when the limit is not 0: at +max
    // (heading >= MaxHeading, ...) while AngularAccel >= 0 (or NaN), at -max
    // otherwise; the angles are stored back and the node gets them as a
    // rotation (degrees times 0.017453292, each rounded to float).
    void stepRotation(engine::SceneNode& node);
    // MA 0x00160390 MAModSubObjectPhysics::CheckKillHeight(node): Kill when
    // the node's world y <= terrain height + MinimumY.
    void checkKillHeight(engine::SceneNode& node);
    // MA 0x00160490 MAModSubObjectPhysics::UpdateSmallDebris(node)
    void updateSmallDebris(engine::SceneNode& node);
    // MA 0x001605d0 MAModSubObjectPhysics::UpdateLargeDebris(node)
    void updateLargeDebris(engine::SceneNode& node);

    const engine::MoePhysicsBody& body() const { return m_body; }
    engine::MoePhysicsBody& body() { return m_body; }
    const Vec3& savedPosition() const { return m_savedPosition; }
    std::int32_t mode() const { return m_mode; }
    const Vec3& velocity() const { return m_velocity; }
    std::int32_t pitchPercent() const { return m_pitchPercent; }
    std::int32_t headingPercent() const { return m_headingPercent; }
    std::int32_t rollPercent() const { return m_rollPercent; }
    float maxPitch() const { return m_maxPitch; }
    float maxHeading() const { return m_maxHeading; }
    float maxRoll() const { return m_maxRoll; }
    float angularSpeed() const { return m_angularSpeed; }
    float angularAccel() const { return m_angularAccel; }
    std::uint32_t delay() const { return m_delay; }
    bool started() const { return m_started; }
    bool useGravity() const { return m_useGravity; }
    float minimumY() const { return m_minimumY; }
    float collisionCoeff() const { return m_collisionCoeff; }
    std::uint32_t removeTime() const { return m_removeTime; }
    float smallFadeRate() const { return m_smallFadeRate; }
    float largeFadeRate() const { return m_largeFadeRate; }

    // The constants of Reset and the updates (MA 0x0030c064, 0x0030c060,
    // 0x0034d2a8, 0x002e8678; 700 and 1000 ms are immediates).
    static constexpr float kSmallRadius = 8.0f;
    static constexpr float kRadiusScale = 0.125f;
    static constexpr float kKick = 5.0f;
    static constexpr float kGroundSlack = 0.1f;
    static constexpr std::uint32_t kSmallFadeMs = 700;
    static constexpr std::uint32_t kLargeFadeMs = 1000;

protected:
    // The end of a piece (CheckKillHeight, UpdateSmallDebris and
    // UpdateLargeDebris share it): the parent (the MoeSubObject with its
    // modifiers) is marked for deletion, the World's scene manager read (and
    // dropped) and the node destroyed with its children (slot 4).
    void kill(engine::SceneNode& node);
    // The fade both debris modes share: the node's render state with alpha
    // blending (blend 2, mask 0x2), no z writes (mask 0x100), and the alpha
    // lowered by the frame time times `rate` (RenderState::SetAlpha, MA
    // 0x0003c330), set back on the node (slot 15).
    void fade(engine::SceneNode& node, float rate);

    engine::MoePhysicsBody m_body;         // +0xe0 (state +0x128, angles +0x154, free velocity +0x28c)
    Vec3 m_savedPosition;                  // +0x354 (the node's local position at Start)
    std::int32_t m_mode = kModeKillHeight; // +0x360 (set by Reset; the constructor leaves it)
    Vec3 m_velocity;                       // +0x364 (key Velocity; the constructor leaves it)
    std::int32_t m_pitchPercent = 0;       // +0x370
    std::int32_t m_headingPercent = 0;     // +0x374
    std::int32_t m_rollPercent = 0;        // +0x378
    float m_maxPitch = 0.0f;               // +0x37c (degrees; 0: no limit)
    float m_maxHeading = 0.0f;             // +0x380
    float m_maxRoll = 0.0f;                // +0x384
    float m_angularSpeed = 0.0f;           // +0x388
    float m_angularAccel = 0.0f;           // +0x38c (its sign picks the side of the limits)
    std::uint32_t m_delay = 0;             // +0x390 (key Delay; becomes the StartTime when loaded)
    bool m_started = false;                // +0x398 (key IsRunning)
    bool m_useGravity = true;              // +0x399 (key UseGravity: SetGravityDisabled's argument)
    float m_minimumY = -10.0f;             // +0x39c
    bool m_unknown3a1 = false;             // +0x3a1 (0; no reader found)
    float m_collisionCoeff = 0.0f;         // +0x3a4
    std::uint32_t m_removeTime = 0;        // +0x3a8 (game ms; 0: no timer yet)
    float m_smallFadeRate = 0.75f;         // +0x3ac (alpha per second)
    float m_largeFadeRate = 2.0f;          // +0x3b0
};

} // namespace ma::game
