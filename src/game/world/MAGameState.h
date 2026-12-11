#pragma once

// MAGameState (MA vtable 0x00311058, 1 slot, 0xa08 bytes; the singleton
// 0x387c2c; local/re/maps/gameobj.md 6.3): the per-frame work budget that
// staggers and throttles the corporals' collision checks and the AI brains'
// updates. It has its own MT19937, seeded 4357 when it is constructed, which
// happens on first use after each level unload, so the schedule is the same
// every time a level starts. Parity-critical: it decides which entities get
// collision and AI in a frame.
//
// It also owns the difficulty table 0x389328 (7 rows of 4 difficulties),
// which its constructor fills (MADifficulty::GetScale reads it), and the
// AI-enabled flags 0x389398/0x389399.

#include "core/Random.h"
#include "core/Vector.h"
#include "core/X87.h"

#include <array>
#include <cstdint>
#include <vector>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

// The brain fields the AI throttle reads (MAAIBrain, unit G11): +0x20 its
// unit, +0x178 the update interval (seconds), +0x17c the next update time,
// +0x180 the mode (0: every frame and no stagger; 1: whenever near a camera).
struct AIScheduleView {
    engine::MoeEntity* unit = nullptr; // +0x20
    float* interval = nullptr;         // +0x178
    float* nextUpdate = nullptr;       // +0x17c
    std::int32_t mode = 0;             // +0x180
};

class MAGameState {
public:
    // MA 0x000cbff0 MAGameState::Get: the singleton, constructed on first use.
    static MAGameState& get();
    // The singleton when it exists (0x387c2c).
    static MAGameState* instance();
    // MA 0x00181b40 MAGameState::ClearInstance
    static void clearInstance();

    // MA 0x00182030 MAGameState::MAGameState: the singleton pointer, a camera
    // radius of 500, the MTRandom (seed 4357), the counters 0, 10000 at
    // +0x9f0, the AI stopwatch reset, the AI flags set and the difficulty
    // table filled.
    MAGameState();
    // slot 0 MA 0x00182240 (scalar deleting), MA 0x001821b0
    // MAGameState::~MAGameState: the tracked-entity vector emptied, the
    // singleton cleared.
    virtual ~MAGameState();
    MAGameState(const MAGameState&) = delete;
    MAGameState& operator=(const MAGameState&) = delete;

    // MA 0x00181ac0 MAGameState::BeginFrame: the AI stopwatch reset, the AI
    // and visual counters and the AI slot 0, the Execute stopwatch reset,
    // the collision counter and slot 0.
    void beginFrame();

    // MA 0x00181bf0 MAGameState::IsNearActiveCamera(entity, radius): a mover
    // widens the radius to its slot-42 object's +0x188 when larger; then any
    // active camera (+0xba) of the CameraManager's list whose position
    // (+0xa0) is closer to the entity's body than max(camera range (+0xb0),
    // radius). The distance is squared in x87 precision: (dz*dz + dy*dy) +
    // dx*dx < max*max.
    static bool isNearActiveCamera(engine::MoeEntity* entity, float radius);

    // MA 0x00181ba0 MAGameState::RescheduleCollision(corporal): +0x118 =
    // RandMod(5) * interval * 0.1f + (float)(gameTime + interval).
    void rescheduleCollision(engine::MoeEntity* corporal);
    // MA 0x00181e70 MAGameState::IsCollisionDue(corporal)
    bool isCollisionDue(engine::MoeEntity* corporal);
    // MA 0x00181ef0 MAGameState::ShouldProcessCollision(corporal): the first
    // check staggered by the frame's slot (+0xa00), then IsCollisionDue; a
    // due check is counted and rescheduled.
    bool shouldProcessCollision(engine::MoeEntity* corporal);

    // MA 0x00181b50 MAGameState::RescheduleAI(brain): the same rule on the
    // brain's +0x178/+0x17c.
    void rescheduleAI(const AIScheduleView& brain);
    // MA 0x00181d30 MAGameState::ShouldUpdateAI(brain). A unit that is not
    // updated is made kinematic (its body's +0x261/+0x262).
    bool shouldUpdateAI(const AIScheduleView& brain);

    // MA 0x00181f80 (named maybe_MAGameState::ShouldSyncVisual(corporal)): a
    // corporal with a scene node is synced always in the editor's mode,
    // else unless bit 12 of its flags is set, when bit 17 or 8 is set or it
    // is near a camera (counted).
    bool shouldSyncVisual(engine::MoeEntity* corporal);
    // MA 0x00181fe0 (named maybe_MAGameState::ForgetEntity): the first entry
    // of the tracked-entity vector (+0x9e4) naming the entity's UID is
    // cleared. (The vector holds UIDs: MA 0x00107430, which MAMover::Activate
    // calls, appends a mover's +0x28, and MA 0x001682d0 forgets one by it.)
    void forgetEntity(std::uint32_t uid);

    // --- fields ---------------------------------------------------------------------
    float cameraRadius() const { return m_cameraRadius; }              // +0x04
    MTRandom& random() { return m_random; }                            // +0x08
    std::int32_t aiUpdates() const { return m_aiUpdates; }             // +0x9dc
    std::int32_t aiSlot() const { return m_aiSlot; }                   // +0x9e0
    std::vector<std::uint32_t>& tracked() { return m_tracked; }        // +0x9e4
    std::int32_t collisionChecks() const { return m_collisionChecks; } // +0x9fc
    std::int32_t collisionSlot() const { return m_collisionSlot; }     // +0xa00
    std::int32_t visualSyncs() const { return m_visualSyncs; }         // +0xa04
    float unknown9f0() const { return m_unknown9f0; }                  // +0x9f0
    // +0x9f0..+0x9f8: where the last projectile a player fired hit (written
    // by unit G09's MAProjectile::OnImpact, MA 0x0012ab70; read by unit
    // G11's MAAIBrain::IsAwake, MA 0x0018ae20).
    Vec3 lastPlayerImpact() const { return {m_unknown9f0, m_unknown9f4, m_unknown9f8}; }
    void setLastPlayerImpact(const Vec3& p) {
        m_unknown9f0 = p.x;
        m_unknown9f4 = p.y;
        m_unknown9f8 = p.z;
    }
    // MA 0x000d5e70 MAEnvironment::Activate stores the level's AIRange in +0x04.
    void setCameraRadius(float radius) { m_cameraRadius = radius; }

    // 0x389399: AI on (cleared, every unit is kinematic and no brain runs).
    static bool aiEnabled();
    static void setAiEnabled(bool on);
    // 0x389398: set with it by the constructor (its only writer); read by
    // MAAIBrain::ChooseTarget (MA 0x0018c1b0, unit G11).
    static bool flag389398();

private:
    float m_cameraRadius = 500.0f;        // +0x04 (0x43fa0000)
    MTRandom m_random;                    // +0x08
    std::int32_t m_aiUpdates = 0;         // +0x9dc
    std::int32_t m_aiSlot = 0;            // +0x9e0
    std::vector<std::uint32_t> m_tracked; // +0x9e4 (UIDs)
    float m_unknown9f0 = 10000.0f;        // +0x9f0 (0x461c4000)
    float m_unknown9f4 = 0.0f;            // +0x9f4
    float m_unknown9f8 = 0.0f;            // +0x9f8
    std::int32_t m_collisionChecks = 0;   // +0x9fc
    std::int32_t m_collisionSlot = 0;     // +0xa00
    std::int32_t m_visualSyncs = 0;       // +0xa04
};

// The difficulty table (0x389328, 7 rows by 4 difficulties).
namespace MADifficulty {
// MA 0x00181b00 MADifficulty::GetScale(row, difficulty): difficulty 4 means
// the profile's current one (0x386394); outside rows 0-6 or difficulties 0-3
// the scale is 1.
X87 getScale(int row, int difficulty);
const std::array<float, 28>& table();
} // namespace MADifficulty

} // namespace ma::game
