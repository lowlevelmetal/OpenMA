#include "game/camera/MACameraThird.h"

#include "core/Geometry.h"
#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundMgr.h"
#include "game/camera/MACameraNode.h"
#include "game/entity/MACorporal.h"
#include "game/frontend/MenuInput.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMessages.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/structures/MABuilding.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

double frameDt() {
    return engine::gameTimer().frameDt(); // 0x00364600
}

// The scene query of UpdateView's rays: a ray query (InitRayFiltered) of
// type 3 (Object3D tests its meshes' triangles).
engine::SceneQuery rayQuery(const Ray& ray, float length, CameraRayFilter* filter) {
    engine::SceneQuery query;
    query.initRayFiltered(ray, length, filter); // MA 0x00051fb0
    query.type = 3;
    return query;
}

// The debug inputs' channels on device 4, in field order (+0x184..+0x1a0).
constexpr int kDebugChannels[8] = {0x10, 0x11, 0x0f, 0x0e, 0x13, 0x12, 9, 7};
constexpr int kDebugDevice = 4;

} // namespace

// --- CameraRayFilter ----------------------------------------------------------------------------

// MA 0x000e2f20 CameraRayFilter::Accept
bool CameraRayFilter::accept(engine::SceneNode* node) {
    auto* owner = static_cast<MoeEntity*>(node->owner()); // +0x150
    if (owner == nullptr)
        return false;
    if (!m_terrainOnly && owner->isKindOf(classId("MACorporal")) &&
        (static_cast<const MACorporal*>(owner)->corporalFlags() & corporal_flag::ForcesCameraUp) != 0)
        return true;
    return owner->isKindOf(classId("MATerrain"));
}

// --- MACameraThird ------------------------------------------------------------------------------

// MA 0x000e3f00 MACameraThird::MACameraThird
MACameraThird::MACameraThird() {
    for (const input::ChannelState*& input : m_debugInputs)
        input = menu_input::bind(0, 0); // MA 0x0001c460
    m_flags |= engine::moe_flag::Group;
    m_fadeIn = 0.25f;
}

// MA 0x000e4110 MACameraThird::Create
std::unique_ptr<MoeEntity> MACameraThird::create() {
    return std::make_unique<MACameraThird>();
}

// MA 0x000e40a0 MACameraThird::~MACameraThird, MA 0x000e41c0 (scalar
// deleting), MA 0x000e3e00 MACameraThird::DestroyBlockerList and its copy MA
// 0x000e3ee0 (the list freed without restoring)
MACameraThird::~MACameraThird() = default;

// MA 0x000e22e0 MACameraThird::GetClassInfo
const moe::ClassInfo* MACameraThird::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MACameraThird");
    return info;
}

// MA 0x000e2300 MACameraThird::Validate
bool MACameraThird::validate(void* context, std::string& error) {
    return MACamera::validate(context, error); // MA 0x001416f0
}

// MA 0x000e24d0
const char* MACameraThird::typeName() const {
    return "Camera - Third Person";
}

// MA 0x000e2690 MACameraThird::Activate
bool MACameraThird::activate() {
    m_currentAngle = m_cameraAngle;
    X87 t = math::tan(static_cast<float>(static_cast<X87>(m_cameraAngle) * kDegToRad));
    if (t == 0.0)
        t = 1.0;
    const X87 run = m_height / t;
    m_distance = static_cast<float>(
        math::sqrtClamped(static_cast<float>(run * run + static_cast<X87>(m_height) * m_height)));
    if (!MACamera::activate()) // MA 0x00140120
        return false;
    const int fieldOrder[8] = {0, 1, 4, 5,
                               2, 3, 6, 7}; // the binding order: +0x184, +0x188, +0x194, +0x198, ...
    for (int i : fieldOrder)
        m_debugInputs[static_cast<std::size_t>(i)] = menu_input::bind(kDebugChannels[i], kDebugDevice);
    return true;
}

// MA 0x000e25b0 MACameraThird::CopyFrom. The original asks
// IsKindOf(MACameraThird) of the source and ignores the answer. OpenMA: the
// fields are copied only from an MACameraThird.
void MACameraThird::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MACameraThird"))) {
        const auto& s = static_cast<const MACameraThird&>(src);
        m_height = s.m_height;
        m_defaultHeading = s.m_defaultHeading;
        m_cameraAngle = s.m_cameraAngle;
        m_focus = s.m_focus;
        m_pitchRate = s.m_pitchRate;
        m_maxPitch = s.m_maxPitch;
        m_minPitch = s.m_minPitch;
        m_lookAt = s.m_lookAt;
        m_terrainPushSpeed = s.m_terrainPushSpeed;
        m_userPitch = s.m_userPitch;
        m_pullIn = s.m_pullIn;
        m_pullInTarget = s.m_pullInTarget;
    }
    MACamera::copyFrom(src, keepIdentity); // MA 0x0013f3e0
}

// MA 0x000e2ee0 MACameraThird::HandleMessage
void MACameraThird::handleMessage(engine::MoeMsg& msg) {
    MoeEntity::handleMessage(msg); // MA 0x00120500
    if (msg.type() == MADestroyedMsg::kType)
        onSubjectDestroyed();
    else if (msg.type() == 0x67) // MAInputMsg
        debugCameraInput();
}

// MA 0x000e24e0 MACameraThird::SetFollowTorso
bool MACameraThird::setFollowTorso(bool on) {
    if (m_followTorso == on)
        return true;
    if (!on) {
        m_followTorso = false;
        return true;
    }
    MoeEntity* target = followTarget(); // slot 25
    if (target != nullptr && target->isKindOf(classId("MAMech")) &&
        (asMech(target) != nullptr ? asMech(target)->torsoNode() : nullptr) != nullptr) {
        m_followTorso = on;
        return true;
    }
    return false;
}

// MA 0x000e2570 MACameraThird::UndoHeadingOffset
void MACameraThird::undoHeadingOffset() {
    m_defaultHeading = static_cast<float>(static_cast<X87>(m_defaultHeading) - m_headingOffset);
    m_defaultHeading = static_cast<float>(math::fmod(m_defaultHeading, 360.0f));
    m_headingOffset = 0.0f;
}

// MA 0x000e2ae0 MACameraThird::DebugCameraInput. The inputs, in field order:
// LX, LY, RT, LT, RY, RX, B, the right stick's click.
void MACameraThird::debugCameraInput() {
    const auto pressed = [](const input::ChannelState* s) { return menu_input::pressed(s); };
    const X87 dt = frameDt();
    if (pressed(m_debugInputs[7]))
        m_followHeading = !m_followHeading;
    // LX: the heading, 60 degrees a second.
    if (const float v = m_debugInputs[0]->value; v != 0.0f) {
        X87 heading = 0.0;
        bool turned = true;
        if (v > 0.05f)
            heading = dt * 60.0f + m_defaultHeading;
        else if (v < -0.05f)
            heading = m_defaultHeading - dt * 60.0f;
        else
            turned = false;
        if (turned) {
            m_defaultHeading = static_cast<float>(heading);
            m_defaultHeading = static_cast<float>(math::fmod(static_cast<float>(heading), 360.0f));
        }
    }
    // LY: the camera angle, 60 degrees a second; the current angle follows.
    if (const float v = m_debugInputs[1]->value; v != 0.0f) {
        if (v > 0.1f)
            m_cameraAngle = static_cast<float>(dt * 60.0f + m_cameraAngle);
        else if (v < -0.1f)
            m_cameraAngle = static_cast<float>(m_cameraAngle - dt * 60.0f);
        m_currentAngle = m_cameraAngle;
    }
    // RY, RX: the focus's height and depth, 5 units a second.
    if (const float v = m_debugInputs[4]->value; v != 0.0f) {
        if (v > 0.5f)
            m_focus.y = static_cast<float>(dt * 5.0f + m_focus.y);
        else if (v < -0.5f)
            m_focus.y = static_cast<float>(m_focus.y - dt * 5.0f);
    }
    if (const float v = m_debugInputs[5]->value; v != 0.0f) {
        if (v > 0.5f)
            m_focus.z = static_cast<float>(dt * 5.0f + m_focus.z);
        else if (v < -0.5f)
            m_focus.z = static_cast<float>(m_focus.z - dt * 5.0f);
    }
    // RT, LT: the distance out and in, 20, 60 or 120 units a second by the
    // trigger's travel; never below 1.
    const auto speed = [](float v) { return v < 0.3f ? 20.0f : (v < 0.9f ? 60.0f : 120.0f); };
    if (const float v = m_debugInputs[2]->value; v != 0.0f) {
        if (v > 0.05f)
            m_distance = static_cast<float>(dt * speed(v) + m_distance);
        if (m_distance < 1.0f)
            m_distance = 1.0f;
    }
    if (const float v = m_debugInputs[3]->value; v != 0.0f) {
        if (v > 0.05f)
            m_distance = static_cast<float>(m_distance - dt * speed(v));
        if (m_distance < 1.0f)
            m_distance = 1.0f;
    }
    // B: the values ConfigureForMech saved.
    if (pressed(m_debugInputs[6])) {
        m_currentAngle = m_resetAngle;
        m_distance = m_resetDistance;
        m_cameraAngle = m_resetAngle;
        m_currentHeading = m_resetHeading;
        m_focus = m_resetFocus;
        m_defaultHeading = m_resetHeading;
        m_followHeading = true;
    }
}

// MA 0x000e2e40 MACameraThird::OnSubjectDestroyed
void MACameraThird::onSubjectDestroyed() {
    MoeEntity* target = followTarget(); // slot 25
    if (target == nullptr || (target->flags() & engine::moe_flag::PendingDelete) == 0)
        return;
    for (MoeEntity* c = m_child; c != nullptr; c = c->sibling()) {
        if (!c->isKindOf(classId("MAInput")))
            continue;
        MADestroyedMsg msg(c, this); // MA 0x00186ed0
        msg.post();                  // MA 0x00186fc0
    }
}

// MA 0x000e2f80 MACameraThird::AddUserPitch
void MACameraThird::addUserPitch(float value) {
    const X87 pitch = static_cast<X87>(value) * m_pitchRate * frameDt() + m_userPitch;
    m_userPitch = static_cast<float>(pitch);
    const X87 atLeastMin = pitch > m_minPitch ? pitch : static_cast<X87>(m_minPitch);
    if (!(atLeastMin < m_maxPitch)) {
        m_userPitch = m_maxPitch;
        return;
    }
    if (!(pitch > m_minPitch)) {
        m_userPitch = m_minPitch;
        return;
    }
    m_userPitch = static_cast<float>(pitch);
}

// MA 0x000e3000 MACameraThird::AddHeadingOffset: the frame's milliseconds
// (an unsigned value) as the x87 loads them.
void MACameraThird::addHeadingOffset(float direction) {
    const X87 offset = static_cast<X87>(engine::gameTimer().frameDtMs()) * kHeadingOffsetScale * direction;
    m_headingOffset = static_cast<float>(offset + m_headingOffset);
    const float heading = static_cast<float>(offset + m_defaultHeading);
    m_defaultHeading = heading;
    m_defaultHeading = static_cast<float>(math::fmod(heading, 360.0f));
}

// MA 0x000e3060 MACameraThird::GetPlayerMechType
std::int32_t MACameraThird::playerMechType() const {
    const MAPlayer* player = asMAPlayer(m_parent);
    if (player == nullptr || !player->isExecuteEnabled() || player->index() == -1)
        return 0;
    std::uint32_t mechUid = 0;
    if (!GameOptions::get().isMultiplayer()) {
        mechUid = GameOptions::get().playerMechUid(player->index()); // MA 0x000e57e0
    } else if (const MAPlayer* listed = asMAPlayer(PlayerList::getPlayer(player->index(), nullptr))) {
        mechUid = listed->loadoutTemplate(); // +0x194
    }
    MoeEntity* mech = m_library != nullptr ? m_library->findTemplate(mechUid) : nullptr; // MA 0x0006c280
    if (mech == nullptr || !mech->isKindOf(classId("MAMech")))
        return 0;
    return asMech(mech)->mechType();
}

// MA 0x000e3110 MACameraThird::UpdateView (camera.md 4.3). The float
// stores of the original are the casts; everything else stays at the x87's
// precision.
void MACameraThird::updateView(std::uint32_t /*dtMs*/) {
    if (m_node == nullptr)
        return;
    Transform listenerOrientation;
    listenerOrientation.setIdentityEuler(); // MA 0x001f56a0
    MoeEntity* target = followTarget();     // slot 25
    Vec3 lookAt = m_focus;                  // L: the focus, then the look-at point
    Vec3 eye = m_position;                  // P: the camera's position
    Vec3 listenerVelocity;                  // OpenMA: 0 when the target has no body (left undefined)
    Vec3 listenerPosition;
    MACorporal* corporal = target != nullptr && target->isKindOf(classId("MACorporal"))
                               ? static_cast<MACorporal*>(target)
                               : nullptr;
    engine::SceneMgr* scene = nullptr;
    if (corporal != nullptr) {
        // 1. The heading to chase.
        if (m_followHeading)
            m_targetHeading = static_cast<float>(corporal->heading() + m_defaultHeading); // MA 0x000e7760
        else
            m_targetHeading = m_defaultHeading;
        if (m_followTorso && m_followHeading)
            m_targetHeading = static_cast<float>(
                (asMech(corporal) != nullptr ? asMech(corporal)->torsoTwist() : X87{0}) + m_targetHeading);
        // 2. The difference, not wrapped to +-180.
        const float from = static_cast<float>(math::wrapDegrees360(m_currentHeading));
        const float diff = static_cast<float>(math::wrapDegrees360(m_targetHeading) - from);
        // 3-4. The deadband's hysteresis, then the chase.
        if (math::abs(diff) > m_outerDeadband)
            m_chasing = true;
        if (m_chasing && m_currentHeading != m_targetHeading && !m_holdHeading) {
            if (math::abs(diff) > m_innerDeadband)
                m_currentHeading = static_cast<float>(rotateToward(m_currentHeading, m_targetHeading));
            else
                m_chasing = false;
        }
        // 5. The camera angle.
        if (m_currentAngle != m_cameraAngle)
            m_currentAngle = static_cast<float>(rotateToward(m_currentAngle, m_cameraAngle));
        // 6. The height and run of the arm.
        m_height = static_cast<float>(
            math::sin(static_cast<float>(static_cast<X87>(m_currentAngle) * kDegToRad)) * m_distance);
        const X87 run =
            math::cos(static_cast<float>(static_cast<X87>(m_currentAngle) * kDegToRad)) * m_distance;
        // 7. The ideal position: (0, h, -run) + F, turned by the heading, at
        // the target.
        m_position.x = 0.0f;
        m_position.y = m_height;
        m_position.z = static_cast<float>(-run);
        m_position.x = static_cast<float>(static_cast<X87>(lookAt.x) + m_position.x);
        m_position.y = static_cast<float>(static_cast<X87>(lookAt.y) + m_position.y);
        m_position.z = static_cast<float>(static_cast<X87>(lookAt.z) + m_position.z);
        m_position = rotateY(m_position, static_cast<float>(static_cast<X87>(m_currentHeading) * kDegToRad));
        const Vec3 at = corporal->position(); // MA 0x000e7700
        m_position.x = static_cast<float>(static_cast<X87>(at.x) + m_position.x);
        m_position.y = static_cast<float>(static_cast<X87>(at.y) + m_position.y);
        m_position.z = static_cast<float>(static_cast<X87>(at.z) + m_position.z);
        // 8. The look-at point: F turned by the target's own heading (and the
        // torso's twist), at the target.
        const X87 heading = corporal->heading();
        X87 lookHeading = heading;
        if (m_followTorso)
            lookHeading = (asMech(corporal) != nullptr ? asMech(corporal)->torsoTwist() : X87{0}) +
                          static_cast<float>(heading);
        lookAt = rotateY(lookAt, static_cast<float>(lookHeading * kDegToRad));
        const Vec3 at2 = corporal->position();
        lookAt.x = static_cast<float>(static_cast<X87>(lookAt.x) + at2.x);
        lookAt.y = static_cast<float>(static_cast<X87>(lookAt.y) + at2.y);
        lookAt.z = static_cast<float>(static_cast<X87>(lookAt.z) + at2.z);
        // 9. The user's pitch raises the camera.
        const X87 raise =
            math::tan(static_cast<float>(static_cast<X87>(m_userPitch) * kDegToRad)) * m_distance;
        m_lookAt = lookAt;
        m_position.y = static_cast<float>(raise + m_position.y);
        Ray arm;
        arm.origin = lookAt;
        // 10. Lowered, the arm shortens linearly to 12 at the minimum pitch.
        if (raise < 0.0) {
            const X87 d = m_distance;
            const float reach =
                static_cast<float>(d - (d - kMinPullDistance) * (static_cast<X87>(m_userPitch) / m_minPitch));
            arm.dir = m_position - lookAt;
            arm.dir.normalize();             // MA 0x00037c50
            m_position = arm.pointAt(reach); // MA 0x001f7d50
        }
        // 11-12. Ray 1 from the look-at point to the camera: terrain and
        // corporals that force the camera up.
        CameraRayFilter filter(false);
        arm.dir = m_position - lookAt;
        const float armLength = static_cast<float>(arm.dir.normalize());
        const float fullLength = armLength;
        engine::SceneQuery query = rayQuery(arm, armLength, &filter);
        query.collidablesOnly = false;
        scene = World::get().sceneMgr(); // MA 0x0002fba0
        engine::SceneQueryResult hit;
        bool blocked = scene != nullptr && scene->rayQuery(query, hit); // MA 0x0004b7c0
        eye = m_position;
        if (blocked && hit.distance < armLength) {
            lookAt = arm.pointAt(static_cast<float>(static_cast<X87>(kStepBack) - armLength));
            eye = arm.pointAt(static_cast<float>(static_cast<X87>(hit.distance) - kStepBack));
        }
        // 13. Ray 2 from the target (its torso node) to the camera: terrain
        // only; the camera slides along the arm to the closest point.
        Vec3 origin = corporal->position();
        if (m_followTorso) {
            if (engine::SceneNode* torso =
                    (asMech(corporal) != nullptr ? asMech(corporal)->torsoNode() : nullptr))
                origin = torso->worldPosition(); // MA 0x0004c900
        }
        filter = CameraRayFilter(true);
        Ray sight;
        sight.origin = origin;
        sight.dir = eye - origin;
        const float sightLength = static_cast<float>(sight.dir.normalize());
        engine::SceneQuery query2 = rayQuery(sight, sightLength, &filter);
        if (scene != nullptr && scene->rayQuery(query2, hit) && hit.distance < sightLength) {
            const Vec3 stop = sight.pointAt(static_cast<float>(static_cast<X87>(hit.distance) - kStepBack));
            float along = 0.0f;
            (void)pointSegmentDist(stop, lookAt, eye, &along); // MA 0x001f9cc0
            Ray slide;
            slide.origin = lookAt;
            slide.dir = eye - lookAt;
            const float slideLength = static_cast<float>(slide.dir.normalize());
            if (slideLength > 0.0f && along > 0.0f)
                eye = slide.pointAt(static_cast<float>(static_cast<X87>(slideLength) * along));
        }
        // 14. The pull-in moves to its target at Terrain Push Speed.
        const X87 dx = static_cast<X87>(eye.x) - m_position.x;
        const X87 dy = static_cast<X87>(eye.y) - m_position.y;
        const X87 dz = static_cast<X87>(eye.z) - m_position.z;
        const X87 pullTarget = math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx));
        m_pullInTarget = static_cast<float>(pullTarget);
        if (pullTarget != m_pullIn) {
            const X87 sign = m_pullIn > pullTarget ? -1.0 : 1.0; // 1 when not greater (NaN too)
            const X87 pull = frameDt() * m_terrainPushSpeed * sign + m_pullIn;
            m_pullIn = static_cast<float>(pull);
            if ((pull - pullTarget) * sign >= 0.0)
                m_pullIn = static_cast<float>(pullTarget);
        }
        // 15. The camera on ray 1 (from the original look-at point).
        eye = arm.pointAt(static_cast<float>(static_cast<X87>(fullLength) - m_pullIn));
        // 16. The listener: the target's position and its body's velocity.
        if (engine::MoePhysicsBody* body = corporal->physicsBody()) // MA 0x000e5e30
            listenerVelocity = body->state().velocity;              // body +0x54
        listenerPosition = corporal->position();
    } else {
        // B. No corporal to follow: a fixed look-at point.
        listenerVelocity = Vec3{};
        lookAt.x = static_cast<float>(static_cast<X87>(m_position.x) + kStaticLookOffset);
        lookAt.y = static_cast<float>(-static_cast<X87>(m_height) + m_position.y);
        lookAt.z = static_cast<float>(static_cast<X87>(m_position.z) + kStaticLookOffset);
        m_lookAt = lookAt;
        listenerPosition = m_position;
    }
    // 17-19. The ground under the camera (the terrain's height, or a hit of a
    // ray down from 17 above it when higher) and 2 units of clearance.
    float ground = static_cast<float>(MATerrain::getHeightXZ(eye.x, eye.z)); // MA 0x000de970
    Ray probe;
    probe.origin = Vec3{eye.x, static_cast<float>(static_cast<X87>(eye.y) + kGroundProbeRise), eye.z};
    probe.dir = Vec3{0.0f, -0.999999f, 0.001f};
    probe.dir.normalize();
    CameraRayFilter probeFilter(false);
    engine::SceneQuery query3 = rayQuery(probe, kGroundProbeLength, &probeFilter);
    query3.collidablesOnly = false;
    scene = World::get().sceneMgr();
    engine::SceneQueryResult hit3;
    if (scene != nullptr && scene->rayQuery(query3, hit3) && hit3.distance < kGroundProbeLength) {
        const Vec3 below = probe.pointAt(hit3.distance);
        if (below.y > ground)
            ground = below.y;
    }
    const X87 floor = static_cast<X87>(ground) + kGroundClearance;
    if (floor > eye.y) {
        const X87 rise = floor - eye.y;
        eye.y = static_cast<float>(static_cast<X87>(eye.y) + rise);
        lookAt.y = static_cast<float>(static_cast<X87>(lookAt.y) + rise);
    }
    // 20. The render camera.
    m_node->setPosition(eye); // slot 12 (+0x30)
    m_node->lookAt(lookAt);   // MA 0x00056850
    // 21. The listener.
    if (engine::SoundMgr* sound = World::get().soundMgr()) { // the folded "+0x10" getter MA 0x00071680
        sound->setListenerPosition(&listenerPosition);       // MA 0x0002de90
        sound->setListenerVelocity(&listenerVelocity);       // MA 0x0002df10
        listenerOrientation.setEuler(static_cast<float>(static_cast<X87>(m_targetHeading) * kDegToRad), 0.0f,
                                     0.0f);                 // MA 0x001f56c0
        sound->setListenerOrientation(listenerOrientation); // MA 0x0002df90
    }
}

// MA 0x000e3bb0 MACameraThird::ConfigureForMech
void MACameraThird::configureForSlot() {
    m_minPitch = -35.0f;
    m_distance = 40.0f;
    m_focus = Vec3{0.0f, 10.0f, -2.5f};
    switch (playerMechType()) {
    case 7:  // Mad Dog
    case 9:  // Vulture
    case 10: // Catapult
    case 11: // Bowman
        m_focus.y = 10.875f;
        break;
    case 12: // Madcat
    case 17: // Timber Wolf
        m_focus.y = 12.0f;
        break;
    case 13: // Thor
    case 15: // Summoner
        m_focus.y = 13.0f;
        break;
    case 14: // Atlas
    case 18: // Prometheus
        m_focus.y = 15.0f;
        break;
    case 19: // Ragnarok
    case 20: // Ymir
        m_focus.y = 16.2f;
        m_distance = 45.0f;
        break;
    case 21: // Elemental
    case 22: // Person
        m_focus.y = 5.5f;
        m_distance = 18.0f;
        break;
    default:
        break;
    }
    if (m_node != nullptr && m_node->camera() != nullptr) { // OpenMA: no renderer camera (tests)
        engine::ViewportRect viewport;
        m_node->camera()->viewport(&viewport); // slot 10 (+0x28)
        if (viewport.width == 320)
            m_distance = m_distance * 0.5f;
    }
    m_resetFocus = m_focus;
    m_resetHeading = m_defaultHeading;
    m_resetDistance = m_distance;
    m_resetAngle = m_cameraAngle;
}

// MA 0x000e3d10 MACameraThird::RestoreBlockers
void MACameraThird::restoreBlockers() {
    for (const Blocker& b : m_blockers) {
        auto* owner = static_cast<MoeEntity*>(b.node->owner()); // +0x150
        if (owner != nullptr && owner->isKindOf(classId("MABuilding"))) {
            if (engine::SceneNode* node = static_cast<MABuilding*>(owner)->interiorNode())
                node->setVisible(b.node244Visible, 1); // MA 0x0004c180
            if (engine::SceneNode* node = static_cast<MABuilding*>(owner)->lightsNode())
                node->setVisible(b.node250Visible, 1);
        }
        b.node->setRenderState(b.state); // slot 15 (+0x3c)
        b.node->updateTransforms(false); // slot 29 (+0x74)
    }
    m_blockers.clear();
}

// MA 0x000e41e0 MACameraThird::MakeBlockersTransparent
void MACameraThird::makeBlockersTransparent() {
    std::list<std::pair<engine::SceneNode*, float>> collected;
    engine::SceneMgr* scene = World::get().sceneMgr(); // MA 0x0002fba0
    const Vec3 from = m_node->position();              // MA 0x0004c200
    const Vec3 toLook{static_cast<float>(static_cast<X87>(m_lookAt.x) - from.x),
                      static_cast<float>(static_cast<X87>(m_lookAt.y) - from.y),
                      static_cast<float>(static_cast<X87>(m_lookAt.z) - from.z)};
    Ray ray;
    ray.set(from, toLook); // MA 0x001f7d20
    // The old list is let go without restoring (RestoreBlockers ran at the
    // view's end).
    m_blockers.clear();
    const X87 lengthSq = (static_cast<X87>(toLook.z) * toLook.z + static_cast<X87>(toLook.y) * toLook.y) +
                         static_cast<X87>(toLook.x) * toLook.x;
    const float length = static_cast<float>(math::sqrtClamped(static_cast<float>(lengthSq)));
    const X87 focusSq = static_cast<X87>(m_focus.x) * m_focus.x + static_cast<X87>(m_focus.z) * m_focus.z;
    const float focusRun = static_cast<float>(math::sqrtClamped(static_cast<float>(focusSq)));
    const X87 reach = math::cos(static_cast<float>(static_cast<X87>(m_cameraAngle) * kDegToRad)) * length;
    const float segment = static_cast<float>((1.0 - focusRun / reach) * length);
    if (scene == nullptr) // OpenMA: no scene manager (tests)
        return;
    const Vec3 rayPair[2] = {ray.origin, ray.dir};
    scene->collectSegmentNodes(rayPair, segment, collected); // MA 0x0004bbd0
    for (const auto& entry : collected) {
        engine::SceneNode* node = entry.first;
        auto* owner = static_cast<MoeEntity*>(node->owner()); // +0x150
        if (owner == nullptr || !owner->isKindOf(classId("MACorporal")))
            continue;
        if ((static_cast<const MACorporal*>(owner)->corporalFlags() &
             corporal_flag::TransparentBlockingCamera) == 0)
            continue;
        const engine::MaterialRenderState original = node->renderState(); // MA 0x0004c290
        const std::uint32_t blend = (original.bits >> 2) & 7u;
        if (blend != 0 && blend != 1)
            continue;
        engine::MaterialRenderState state = original;
        // Alpha blending without z writes, two-sided.
        state.bits = (state.bits & ~0x14u) | 0x8u;
        state.mask |= engine::MaterialRenderState::kBlendSet;
        state.bits &= ~engine::MaterialRenderState::kZWrite;
        state.mask |= engine::MaterialRenderState::kZWriteSet;
        const X87 alpha = blockerAlpha(); // MA 0x0013f4f0
        if (!(alpha < 0.0) && !(alpha > 1.0)) {
            state.alpha = static_cast<float>(alpha);
            state.mask |= engine::MaterialRenderState::kAlphaSet;
        }
        state.mask |= engine::MaterialRenderState::kTwoSidedSet;
        state.bits |= engine::MaterialRenderState::kTwoSided;
        Blocker record;
        if (owner->isKindOf(classId("MABuilding"))) {
            engine::SceneNode* node250 = static_cast<MABuilding*>(owner)->lightsNode();
            engine::SceneNode* node244 = static_cast<MABuilding*>(owner)->interiorNode();
            record.node250Visible = node250 != nullptr && (node250->flags() & 1u) != 0;
            record.node244Visible = node244 != nullptr && (node244->flags() & 1u) != 0;
            if (node250 != nullptr)
                node250->setVisible(false, 1); // MA 0x0004c180
            if (node244 != nullptr)
                node244->setVisible(false, 1);
        }
        record.state.construct(); // MA 0x0003d530
        record.node = node;
        record.state = original;
        m_blockers.push_back(record);  // MA 0x000e3ea0 MACameraThird::NewBlockerRecord
        node->setRenderState(state);   // slot 15 (+0x3c)
        node->updateTransforms(false); // slot 29 (+0x74)
    }
    // The collected list freed (MA 0x000e3e50, 0x000e3ef0 List16::Destroy).
}

// MA 0x000e4b30 MACameraThird::OnViewBegin
void MACameraThird::onViewBegin() {
    MACamera::onViewBegin(); // MA 0x00140530
    makeBlockersTransparent();
}

// MA 0x000e3ed0 MACameraThird::OnViewEnd
void MACameraThird::onViewEnd() {
    MACamera::onViewEnd(); // MA 0x001405b0
    restoreBlockers();
}

// MA 0x000e4610 (named MACameraThird::SaveAttributes)
bool MACameraThird::saveProperties(moe::PropertyBag& bag) {
    bag.set("CameraHeight", Variant::makeFloat(m_height));
    bag.set("CameraHeading", Variant::makeFloat(m_defaultHeading));
    bag.set("CameraAngle", Variant::makeFloat(m_cameraAngle));
    bag.set("CameraFocus", Variant::makeVec3(m_focus));
    bag.set("CameraNewMaxPitchRate", Variant::makeFloat(m_pitchRate));
    bag.set("CameraMaxPitch", Variant::makeFloat(m_maxPitch));
    bag.set("CameraMinPitch", Variant::makeFloat(m_minPitch));
    bag.set("TerrainPushSpeed", Variant::makeFloat(m_terrainPushSpeed));
    return MACamera::saveProperties(bag); // MA 0x00140cb0
}

// MA 0x000e4b40 MACameraThird::LoadProperties
bool MACameraThird::loadProperties(const moe::PropertyBag& bag) {
    m_height = bag.get("CameraHeight", Variant::makeFloat(m_height)).asFloat();
    m_defaultHeading = bag.get("CameraHeading", Variant::makeFloat(m_defaultHeading)).asFloat();
    m_cameraAngle = bag.get("CameraAngle", Variant::makeFloat(m_cameraAngle)).asFloat();
    m_focus = bag.get("CameraFocus", Variant::makeVec3(m_focus)).asVec3();
    m_pitchRate = bag.get("CameraNewMaxPitchRate", Variant::makeFloat(m_pitchRate)).asFloat();
    m_maxPitch = bag.get("CameraMaxPitch", Variant::makeFloat(m_maxPitch)).asFloat();
    m_minPitch = bag.get("CameraMinPitch", Variant::makeFloat(m_minPitch)).asFloat();
    m_terrainPushSpeed = bag.get("TerrainPushSpeed", Variant::makeFloat(m_terrainPushSpeed)).asFloat();
    return MACamera::loadProperties(bag); // MA 0x00141780
}

} // namespace ma::game
