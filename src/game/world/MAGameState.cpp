#include "game/world/MAGameState.h"

#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/ai/MAAIBrain.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/frontend/PlayerProfile.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/world/EntityAccess.h"
#include "game/world/G02Pending.h"
#include "game/world/GameClassIds.h"

#include <bit>

namespace ma::game {

namespace pending = g02_pending;
using engine::MoeEntity;

namespace {

MAGameState* g_instance = nullptr;    // 0x387c2c
bool g_aiEnabled = true;              // 0x389399
bool g_flag389398 = true;             // 0x389398 (read by MAAIBrain::ChooseTarget)
std::array<float, 28> g_difficulty{}; // 0x389328

// The constants of the schedule.
constexpr float kSlotSpacing = 0.0333f; // 0x311054 (0x3d086595)
// 0x311050: 30.030029296875 (0x41f03d80), not the float nearest 30.03
// (0x41f03d71): the slot count ftol(interval * this) differs for intervals
// such as 0.0999f (3 slots, not 2).
constexpr float kFramesPerSecond = std::bit_cast<float>(0x41f03d80u);
constexpr float kRandomFraction = 0.1f;          // 0x2e8678
constexpr float kTwoTo32 = 4294967296.0f;        // 0x2e98bc
constexpr float kCollisionCameraRadius = 500.0f; // 0x43fa0000 (pushed)

// MTRandom::RandMod's answer converted as the original does: FILD of the
// dword, plus 2^32 when it reads negative (an unsigned conversion).
X87 unsignedToX87(std::uint32_t value) {
    X87 v = static_cast<X87>(static_cast<std::int32_t>(value));
    if (static_cast<std::int32_t>(value) < 0)
        v += static_cast<X87>(kTwoTo32);
    return v;
}

} // namespace

// MA 0x000cbff0 MAGameState::Get
MAGameState& MAGameState::get() {
    if (g_instance == nullptr)
        new MAGameState(); // the constructor publishes itself
    return *g_instance;
}

MAGameState* MAGameState::instance() {
    return g_instance;
}

// MA 0x00181b40 MAGameState::ClearInstance
void MAGameState::clearInstance() {
    g_instance = nullptr;
}

bool MAGameState::aiEnabled() {
    return g_aiEnabled;
}

void MAGameState::setAiEnabled(bool on) {
    g_aiEnabled = on;
}

bool MAGameState::flag389398() {
    return g_flag389398;
}

// MA 0x00182030 MAGameState::MAGameState. The difficulty table is filled
// with 1.0 and then given its other values: row 0 {0.75, 1, 1.25, 1.5},
// row 1 {1.5, 1, 0.75, 0.5}, row 2 {1, 1, 1.25, 1.5}, row 4 {2, 1, 0.75, 0.5},
// the rest 1.
MAGameState::MAGameState() {
    g_instance = this;
    engine::statics::aiUpdateStopwatch().reset();
    g_aiEnabled = true;
    g_flag389398 = true;
    g_difficulty.fill(1.0f);
    g_difficulty[0] = 0.75f;  // 0x389328 (0x3f400000)
    g_difficulty[2] = 1.25f;  // 0x389330 (0x3fa00000)
    g_difficulty[3] = 1.5f;   // 0x389334 (0x3fc00000)
    g_difficulty[4] = 1.5f;   // 0x389338
    g_difficulty[6] = 0.75f;  // 0x389340
    g_difficulty[7] = 0.5f;   // 0x389344 (0x3f000000)
    g_difficulty[10] = 1.25f; // 0x389350
    g_difficulty[11] = 1.5f;  // 0x389354
    g_difficulty[16] = 2.0f;  // 0x389368 (0x40000000)
    g_difficulty[18] = 0.75f; // 0x389370
    g_difficulty[19] = 0.5f;  // 0x389374
}

// MA 0x001821b0 MAGameState::~MAGameState
MAGameState::~MAGameState() {
    m_tracked.clear();
    g_instance = nullptr;
}

namespace {
// The body's two kinematic bytes (+0x261 position, +0x262 angles) set: the
// unit is not stepped by its AI this frame. OpenMA: a unit without a body
// (not activated yet) has none to set.
void setKinematic(engine::MoePhysicsBody* body) {
    if (body == nullptr)
        return;
    body->setKinematic(true);
    body->setKinematicRotation(true);
}
} // namespace

// MA 0x00181ac0 MAGameState::BeginFrame
void MAGameState::beginFrame() {
    engine::statics::aiUpdateStopwatch().reset();
    m_aiUpdates = 0;
    m_aiSlot = 0;
    m_visualSyncs = 0;
    engine::statics::corporalExecuteStopwatch().reset();
    m_collisionChecks = 0;
    m_collisionSlot = 0;
}

// MA 0x00181bf0 MAGameState::IsNearActiveCamera (cdecl)
bool MAGameState::isNearActiveCamera(MoeEntity* entity, float radius) {
    if (entity->isKindOf(class_ids::MAMover())) {
        auto* mover = static_cast<MAMover*>(entity);
        if (MAAIBrain* brain = mover->brain()) { // slot 42 (+0xa8)
            // Widened only when the brain's radius is greater (ordered); the
            // slot is asked again for the value.
            if (brain->m_radius > radius) // MAAIBrain +0x188
                radius = mover->brain()->m_radius;
        }
    }
    // MA 0x00011820 CameraManager::Get (made on first use; the original's
    // test of its answer never fails).
    for (const MACamera* camera : CameraManager::get().cameras()) {
        if (camera == nullptr || !camera->viewEnabled()) // +0xba
            continue;
        // The body's position (+0x48). OpenMA: without a body (not
        // activated yet) the corporal's own position.
        const engine::MoePhysicsBody* physics = entity_access::body(entity);
        const Vec3 body = physics != nullptr ? physics->state().position : entity_access::position(entity);
        const Vec3 cam = camera->position(); // +0xa0
        const X87 dx = static_cast<X87>(cam.x) - body.x;
        const X87 dy = static_cast<X87>(cam.y) - body.y;
        const X87 dz = static_cast<X87>(cam.z) - body.z;
        const X87 d2 = (dz * dz + dy * dy) + dx * dx;
        const float range = camera->farPlane(); // +0xb0
        // max(range, radius): the radius only when strictly greater.
        const X87 m = radius > range ? static_cast<X87>(radius) : static_cast<X87>(range);
        if (d2 < m * m)
            return true;
    }
    return false;
}

// MA 0x00181ba0 MAGameState::RescheduleCollision: the base is rounded to
// float (spilled) before the random part is added.
void MAGameState::rescheduleCollision(MoeEntity* corporal) {
    const float interval = entity_access::collisionInterval(corporal);
    const float base = static_cast<float>(engine::gameTimer().gameTime() + interval);
    const X87 u = unsignedToX87(m_random.randMod(5));
    const X87 next = u * interval * kRandomFraction + base;
    entity_access::setCollisionTime(corporal, static_cast<float>(next));
}

// MA 0x00181e70 MAGameState::IsCollisionDue
bool MAGameState::isCollisionDue(MoeEntity* corporal) {
    if (entity_access::collisionThrottled(corporal) == 0)
        return true;
    const std::uint32_t flags = entity_access::flags(corporal);
    if (((flags >> 13) & 1u) == 0)
        return false;
    if (((flags >> 8) & 1u) == 0 && !isNearActiveCamera(corporal, kCollisionCameraRadius))
        return false;
    if (corporal->isExactly(class_ids::MAMech()) && static_cast<MAMech*>(corporal)->isJumping()) // slot 58
        return true;
    // Due when the scheduled time is not later than the game time (ordered).
    return static_cast<X87>(entity_access::collisionTime(corporal)) <= engine::gameTimer().gameTime();
}

// MA 0x00181ef0 MAGameState::ShouldProcessCollision
bool MAGameState::shouldProcessCollision(MoeEntity* corporal) {
    if (entity_access::collisionTime(corporal) == 0.0f) {
        const float interval = entity_access::collisionInterval(corporal);
        const X87 first = static_cast<X87>(m_collisionSlot) * kSlotSpacing + engine::gameTimer().gameTime();
        entity_access::setCollisionTime(corporal, static_cast<float>(first));
        ++m_collisionSlot;
        if (m_collisionSlot >= ftol32(static_cast<X87>(interval) * kFramesPerSecond))
            m_collisionSlot = 0;
    }
    if (!isCollisionDue(corporal))
        return false;
    ++m_collisionChecks;
    rescheduleCollision(corporal);
    return true;
}

// MA 0x00181b50 MAGameState::RescheduleAI (the same shape as
// RescheduleCollision, on the brain's fields).
void MAGameState::rescheduleAI(const AIScheduleView& brain) {
    const float interval = *brain.interval;
    const float base = static_cast<float>(engine::gameTimer().gameTime() + interval);
    const X87 u = unsignedToX87(m_random.randMod(5));
    *brain.nextUpdate = static_cast<float>(u * *brain.interval * kRandomFraction + base);
}

// MA 0x00181d30 MAGameState::ShouldUpdateAI
bool MAGameState::shouldUpdateAI(const AIScheduleView& brain) {
    if (!g_aiEnabled) {
        setKinematic(entity_access::body(brain.unit)); // +0x261, +0x262
        return false;
    }
    if (brain.mode == 0) {
        rescheduleAI(brain);
        ++m_aiUpdates;
        return true;
    }
    const float now = static_cast<float>(engine::gameTimer().gameTime());
    if (*brain.nextUpdate == 0.0f) {
        const float interval = *brain.interval;
        *brain.nextUpdate = static_cast<float>(static_cast<X87>(m_aiSlot) * kSlotSpacing + now);
        ++m_aiSlot;
        if (m_aiSlot >= ftol32(static_cast<X87>(interval) * kFramesPerSecond))
            m_aiSlot = 0;
    }
    if (!isNearActiveCamera(brain.unit, m_cameraRadius) &&
        ((entity_access::flags(brain.unit) >> 8) & 1u) == 0) {
        setKinematic(entity_access::body(brain.unit)); // +0x261, +0x262
        return false;
    }
    // Mode 1 updates whenever it is near; otherwise when the time has come
    // (not earlier, ordered: a NaN time never updates).
    if (brain.mode != 1 && !(now >= *brain.nextUpdate))
        return false;
    rescheduleAI(brain);
    ++m_aiUpdates;
    return true;
}

// MA 0x00181f80 (named maybe_MAGameState::ShouldSyncVisual)
bool MAGameState::shouldSyncVisual(MoeEntity* corporal) {
    if (entity_access::sceneNode(corporal) == nullptr)
        return false;
    if (!engine::MoeEntityLibrary::editorMode()) {
        const std::uint32_t flags = entity_access::flags(corporal);
        if (((flags >> 12) & 1u) != 0)
            return false;
        if (((flags >> 17) & 1u) == 0 && ((flags >> 8) & 1u) == 0 &&
            !isNearActiveCamera(corporal, kCollisionCameraRadius))
            return false;
        ++m_visualSyncs;
    }
    return true;
}

// MA 0x00181fe0 (named maybe_MAGameState::ForgetEntity)
void MAGameState::forgetEntity(std::uint32_t uid) {
    for (std::uint32_t& slot : m_tracked) {
        if (slot == uid) {
            slot = 0;
            return;
        }
    }
}

// MA 0x00181b00 MADifficulty::GetScale
X87 MADifficulty::getScale(int row, int difficulty) {
    if (difficulty == 4)
        difficulty = static_cast<std::int32_t>(profiles::slot(0).difficulty());
    if (difficulty < 0 || difficulty > 3 || row < 0 || row > 6)
        return 1.0;
    return g_difficulty[static_cast<std::size_t>(difficulty + row * 4)];
}

const std::array<float, 28>& MADifficulty::table() {
    return g_difficulty;
}

} // namespace ma::game
