#include "game/subobj/MAModSubObjectPhysics.h"

#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "game/subobj/G26Pending.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG26;
using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

namespace {

// Degrees to radians (MA 0x002ea128).
constexpr float kDegToRad = 0.017453292f;

} // namespace

// MA 0x0015fa90 MAModSubObjectPhysics::MAModSubObjectPhysics. OpenMA: the
// saved position, the mode and Velocity, which the original leaves as the
// heap gave them, start at 0.
MAModSubObjectPhysics::MAModSubObjectPhysics() = default;

// MA 0x001603e0 MAModSubObjectPhysics::Create
std::unique_ptr<MoeEntity> MAModSubObjectPhysics::create() {
    return std::make_unique<MAModSubObjectPhysics>();
}

// MA 0x0015fb70 MAModSubObjectPhysics::`scalar deleting dtor', MA 0x0015f720
// (the destructor), the listener's MA 0x0015fa80
MAModSubObjectPhysics::~MAModSubObjectPhysics() = default;

// MA 0x0015fb90 MAModSubObjectPhysics::Reset
bool MAModSubObjectPhysics::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    m_started = false;
    if (MoeEntityLibrary::editorMode()) { // 0x368630
        m_mode = kModeKillHeight;
        return true;
    }
    // OpenMA: a bound node implies a target in the original, which asks the
    // target without checking it; a target gone since is no MAEffect or MAMech
    // here.
    MoeEntity* t = target();
    if (t && (t->isExactly(classId("MAEffect")) || t->isExactly(classId("MAMech")))) { // 0x388de8, 0x387e8c
        m_mode = kModeKillHeight;
        return true;
    }
    // MA 0x0004c0d0: the node has a bounding volume of its own; its world
    // sphere's radius (volume +0x10) decides. OpenMA: a missing volume counts
    // as a large piece.
    if (!bound->lacksOwnBounds() && bound->volume() != nullptr) {
        const float radius = bound->volume()->bounds().radius;
        if (radius < kSmallRadius) {
            m_mode = kModeSmallDebris;
            m_collisionCoeff = static_cast<float>(1.0 - X87(radius) * X87(kRadiusScale));
            return true;
        }
    }
    m_mode = kModeLargeDebris;
    return true;
}

// MA 0x0015f9a0 MAModSubObjectPhysics::CopyFrom. OpenMA: the fields are taken
// from a MAModSubObjectPhysics only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjectPhysics::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectPhysics"))) {
        const auto& m = static_cast<const MAModSubObjectPhysics&>(src);
        m_velocity = m.m_velocity;
        m_maxHeading = m.m_maxHeading;
        m_maxPitch = m.m_maxPitch;
        m_maxRoll = m.m_maxRoll;
        m_headingPercent = m.m_headingPercent;
        m_pitchPercent = m.m_pitchPercent;
        m_rollPercent = m.m_rollPercent;
        m_angularSpeed = m.m_angularSpeed;
        m_angularAccel = m.m_angularAccel;
        m_useGravity = m.m_useGravity;
        m_started = m.m_started;
        m_minimumY = m.m_minimumY;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x0015f710 MAModSubObjectPhysics::GetClassInfo
const moe::ClassInfo* MAModSubObjectPhysics::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectPhysics");
    return info;
}

// MA 0x0015f990 (unnamed)
const char* MAModSubObjectPhysics::targetLabel() const {
    return "Physics - Node";
}

// MA 0x001606d0 MAModSubObjectPhysics::Update
bool MAModSubObjectPhysics::isActiveNow() {
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    if (!m_started) {
        m_started = true;
        start(*bound);
        return true;
    }
    m_body.setGravityDisabled(m_useGravity);      // MA 0x00216fe0
    m_body.step(engine::gameTimer().frameDtMs()); // MA 0x00219d60, 0x3645f8
    stepRotation(*bound);
    bound->setPosition(m_body.state().position); // slot 12 (+0x30)
    if (MoeEntityLibrary::editorMode())
        return true;
    switch (m_mode) {
    case kModeSmallDebris:
        updateSmallDebris(*bound);
        break;
    case kModeLargeDebris:
        updateLargeDebris(*bound);
        break;
    default:
        checkKillHeight(*bound);
        break;
    }
    return true;
}

// MA 0x00160790 MAModSubObjectPhysics::SaveProperties
bool MAModSubObjectPhysics::saveProperties(moe::PropertyBag& bag) {
    bag.set("Velocity", Variant::makeVec3(m_velocity));
    bag.set("MaxHeading", Variant::makeFloat(m_maxHeading));
    bag.set("MaxPitch", Variant::makeFloat(m_maxPitch));
    bag.set("MaxRoll", Variant::makeFloat(m_maxRoll));
    bag.set("HeadingPercent", Variant::makeInt32(m_headingPercent));
    bag.set("PitchPercent", Variant::makeInt32(m_pitchPercent));
    bag.set("RollPercent", Variant::makeInt32(m_rollPercent));
    bag.set("AngularSpeed", Variant::makeFloat(m_angularSpeed));
    bag.set("AngularAccel", Variant::makeFloat(m_angularAccel));
    bag.set("Delay", Variant::makeUInt32(m_startTime)); // the StartTime (+0x74), not +0x390
    bag.set("UseGravity", Variant::makeInt32(m_useGravity ? 1 : 0));
    bag.set("IsRunning", Variant::makeInt32(m_started ? 1 : 0));
    bag.set("MinimumY", Variant::makeFloat(m_minimumY));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00160fa0 MAModSubObjectPhysics::LoadProperties
bool MAModSubObjectPhysics::loadProperties(const moe::PropertyBag& bag) {
    m_velocity = bag.get("Velocity", Variant::makeVec3(m_velocity)).asVec3();
    m_maxHeading = bag.get("MaxHeading", Variant::makeFloat(m_maxHeading)).asFloat();
    m_maxPitch = bag.get("MaxPitch", Variant::makeFloat(m_maxPitch)).asFloat();
    m_maxRoll = bag.get("MaxRoll", Variant::makeFloat(m_maxRoll)).asFloat();
    m_headingPercent = bag.get("HeadingPercent", Variant::makeInt32(m_headingPercent)).asInt32();
    m_pitchPercent = bag.get("PitchPercent", Variant::makeInt32(m_pitchPercent)).asInt32();
    m_rollPercent = bag.get("RollPercent", Variant::makeInt32(m_rollPercent)).asInt32();
    m_angularSpeed = bag.get("AngularSpeed", Variant::makeFloat(m_angularSpeed)).asFloat();
    m_angularAccel = bag.get("AngularAccel", Variant::makeFloat(m_angularAccel)).asFloat();
    m_delay = bag.get("Delay", Variant::makeUInt32(m_delay)).asUInt32();
    // These two default to 0, not to the fields.
    m_useGravity = bag.get("UseGravity", Variant::makeInt32(0)).asInt32() != 0;
    m_started = bag.get("IsRunning", Variant::makeInt32(0)).asInt32() != 0;
    m_minimumY = bag.get("MinimumY", Variant::makeFloat(m_minimumY)).asFloat();
    const bool parent = MAModSubObject::loadProperties(bag); // MA 0x00122fe0
    if (m_delay != 0) {
        m_startTime = m_delay;
        m_timingFlags |= kUseStartTime;
    }
    return parent;
}

// MA 0x0015f970 (unnamed)
void MAModSubObjectPhysics::handleMessage(engine::MoeMsg& msg) {
    MAModSubObject::handleMessage(msg); // MA 0x00131b00
    (void)msg.type();                   // MA 0x00071640
}

// MA 0x00160040 MAModSubObjectPhysics::Start
void MAModSubObjectPhysics::start(SceneNode& node) {
    m_savedPosition = node.position();                                            // MA 0x0004c200
    m_body.setTerrainFollow(m_mode == kModeSmallDebris);                          // MA 0x00216ff0
    m_body.state().position = m_savedPosition;                                    // body +0x48
    m_body.setSteerToAngle(false);                                                // MA 0x00216fd0
    m_body.setDriveEnabled(false);                                                // MA 0x00217000
    m_body.setCollisionCoeff(m_collisionCoeff);                                   // MA 0x00216fc0
    m_body.setMass(1.0f);                                                         // MA 0x002191c0
    m_body.setMaxRotationSpeed(m_angularSpeed);                                   // MA 0x00216f90
    m_body.setMaxRotationAccel(m_angularAccel);                                   // MA 0x00216fb0
    m_body.setTurnPercent(m_headingPercent, m_pitchPercent, m_rollPercent, true); // MA 0x00217710
    MoeEntity* t = target();
    if (t && t->isExactly(classId("MABuildingDestroyed"))) { // 0x388da0
        (void)GameRandom::get();                             // MA 0x000c74a0, the answer dropped
        const Vec3 dir = pending::MABuildingDestroyed_getImpactDir(*t);
        // The z product is rounded to float before its sum; x and y are not.
        const X87 kx = X87(kKick) * X87(dir.x);
        const X87 ky = X87(kKick) * X87(dir.y);
        const float kz = static_cast<float>(X87(kKick) * X87(dir.z));
        m_velocity.x = static_cast<float>(kx + X87(m_velocity.x));
        m_velocity.y = static_cast<float>(ky + X87(m_velocity.y));
        m_velocity.z = static_cast<float>(X87(kz) + X87(m_velocity.z));
    }
    m_body.freeState().velocity = m_velocity; // body +0x1ac
    // The node's own rotation (MA 0x0004c210) answers (MA 0x001f5750), not a
    // copy: a matrix-form rotation normalizes its forward row in place.
    float heading = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    node.rotation().getEuler(&heading, &pitch, &roll);
    m_body.state().heading = heading; // body +0x74
    m_body.state().pitch = pitch;
    m_body.state().roll = roll;
}

// MA 0x001601e0 MAModSubObjectPhysics::StepRotation
void MAModSubObjectPhysics::stepRotation(SceneNode& node) {
    float heading = m_body.state().heading;
    float pitch = m_body.state().pitch;
    float roll = m_body.state().roll;
    if (!(m_angularAccel < 0.0f)) {
        if (m_maxHeading != 0.0f && heading >= m_maxHeading)
            heading = m_maxHeading;
        if (m_maxPitch != 0.0f && pitch >= m_maxPitch)
            pitch = m_maxPitch;
        if (m_maxRoll != 0.0f && roll >= m_maxRoll)
            roll = m_maxRoll;
    } else {
        if (m_maxHeading != 0.0f && heading <= -m_maxHeading)
            heading = -m_maxHeading;
        if (m_maxPitch != 0.0f && pitch <= -m_maxPitch)
            pitch = -m_maxPitch;
        if (m_maxRoll != 0.0f && roll <= -m_maxRoll)
            roll = -m_maxRoll;
    }
    m_body.state().roll = roll;
    m_body.state().heading = heading;
    m_body.state().pitch = pitch;
    Transform rotation;
    rotation.setEuler(static_cast<float>(X87(heading) * X87(kDegToRad)),
                      static_cast<float>(X87(pitch) * X87(kDegToRad)),
                      static_cast<float>(X87(roll) * X87(kDegToRad))); // MA 0x001f56c0 Transform::SetEuler2
    node.setRotation(rotation);                                        // slot 13 (+0x34)
}

// MA 0x00160390 MAModSubObjectPhysics::CheckKillHeight
void MAModSubObjectPhysics::checkKillHeight(SceneNode& node) {
    const Vec3 world = node.worldPosition(); // MA 0x0004c900
    const X87 ground = pending::MATerrain_getHeight(world);
    if (ground + X87(m_minimumY) >= X87(world.y))
        kill(node);
}

// MA 0x00160490 MAModSubObjectPhysics::UpdateSmallDebris
void MAModSubObjectPhysics::updateSmallDebris(SceneNode& node) {
    const Vec3 local = node.position();      // MA 0x0004c200
    const Vec3 world = node.worldPosition(); // MA 0x0004c900
    if (m_removeTime == 0) {
        m_body.setLandImpactPending(true); // body +0x265
        // max(terrain, 0.1), the terrain asked a second time when it is the
        // larger.
        X87 ground = kGroundSlack;
        if (pending::MATerrain_getHeight(world) > X87(kGroundSlack))
            ground = pending::MATerrain_getHeight(world);
        const X87 limit = ground + X87(kGroundSlack);
        if (limit >= X87(local.y) || limit >= X87(world.y))
            m_removeTime = engine::gameTimer().gameTimeMs() + kSmallFadeMs;
        return;
    }
    if (m_removeTime < engine::gameTimer().gameTimeMs()) {
        kill(node);
        return;
    }
    fade(node, m_smallFadeRate);
}

// MA 0x001605d0 MAModSubObjectPhysics::UpdateLargeDebris
void MAModSubObjectPhysics::updateLargeDebris(SceneNode& node) {
    const Vec3 world = node.worldPosition(); // MA 0x0004c900
    if (m_removeTime == 0) {
        if (pending::MATerrain_getHeight(world) >= X87(world.y))
            m_removeTime = engine::gameTimer().gameTimeMs() + kLargeFadeMs;
        return;
    }
    if (m_removeTime < engine::gameTimer().gameTimeMs()) {
        kill(node);
        return;
    }
    fade(node, m_largeFadeRate);
}

// The removal in MA 0x00160390, 0x00160490 and 0x001605d0. OpenMA: a modifier
// without a parent marks nothing (the original dereferences it).
void MAModSubObjectPhysics::kill(SceneNode& node) {
    if (MoeEntity* sub = parent())
        sub->setPendingDelete(true); // MA 0x0006d6a0
    (void)World::get().sceneMgr();   // MA 0x000cb000, 0x0002fba0 (dropped)
    node.destroyTree();              // slot 4 (+0x10)
}

// The fade in MA 0x00160490 and 0x001605d0
void MAModSubObjectPhysics::fade(SceneNode& node, float rate) {
    engine::MaterialRenderState state = node.renderState(); // MA 0x0004c290, copied
    const float alpha = static_cast<float>(X87(state.alpha) - engine::gameTimer().frameDt() * X87(rate));
    state.bits = ((state.bits & ~0x14u) | 0x8u) & ~engine::MaterialRenderState::kZWrite;
    state.mask |= engine::MaterialRenderState::kBlendSet | engine::MaterialRenderState::kZWriteSet;
    state.setAlpha(alpha);      // MA 0x0003c330
    node.setRenderState(state); // slot 15 (+0x3c)
}

} // namespace ma::game
