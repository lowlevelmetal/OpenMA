#include "game/structures/MABuilding.h"

#include "core/Matrix.h"
#include "core/Scalar.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/scene/SceneNode.h"
#include "game/mech/MAMessages.h"
#include "game/mission/ResourceCache.h"
#include "game/player/GameOptions.h"
#include "game/structures/BuildingHoleCutter.h"
#include "game/structures/G20Pending.h"
#include "game/structures/MABuildingDestroyed.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <chrono>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;
namespace cf = corporal_flag;
namespace pending = g20_pending;

namespace {

// The effects (their paths are what the resource cache is keyed by).
constexpr const char* kGlassShatter = "\\SpecialEffects\\BD_GlassShatter\\BD_GlassShatter.cfx";            // 0x302854
constexpr const char* kHoleSmoke = "\\SpecialEffects\\BD_HoleSmoke_MD\\BD_HoleSmoke_MD.cfx";              // 0x302910
constexpr const char* kBuildingFire = "\\SpecialEffects\\BD_BuildingFire_MD\\BD_BuildingFire_MD.cfx";
constexpr const char* kSmokeColumn = "\\SpecialEffects\\BD_SmokeCol_MD\\BD_SmokeCol_MD.cfx";
constexpr const char* kConcreteHit = "\\SpecialEffects\\WeaponHit_Building_LG_All\\WeaponHit_Building_LG_All.cfx";

constexpr std::uint32_t kMaxGlass = 6;    // SpawnGlassShatter: at most 6 per hit (CMP 5 / JA)
constexpr std::uint32_t kMaxFire = 4;     // SpawnFire
constexpr std::uint32_t kMaxConcrete = 6; // SpawnConcreteHit
constexpr std::size_t kMaxHolesBefore = 20; // OnDamage: a 21st hole is the last
constexpr std::size_t kMaxSmokes = 4;       // SpawnHoleSmoke: fewer than 4 (CMP 3 / JA)
constexpr float kNearSmokeSq = 1000.0f;     // 0x2ecebc
constexpr float kNearHoleSq = 25.0f;        // 0x2fd4d8
constexpr float kAiDamageScale = 0.6f;      // 0x302a58
constexpr float kHalfTurnDegrees = 180.0f;  // 0x2fd4dc
constexpr float kDegreesToRadians = 0.017453292f; // 0x2ea128
constexpr std::int32_t kMinFreeMemory = 0x1f4000; // CutHole
// Corporal flag 0x8000000: the sender may cut holes (MAProjectile's
// constructor, MAEffect::SetDirectDamageTimer and MAFlyer::Activate set it).
constexpr std::uint32_t kCutsHoles = 0x8000000;
// Corporal flag 0x100000 on the collapse: its modifiers wait (ShouldRun).
constexpr std::uint32_t kCollapseFrozen = 0x100000;
// The constructor's flag changes (0x4004 cleared, TransparentBlockingCamera set).
constexpr std::uint32_t kClearedFlags = 0x4004;
// 0x00388bec: a byte only MABuilding::Activate reads (nothing writes it): with
// it the LIGHTS node's "win" children would start hidden.
constexpr bool kHideWindowLights = false;

// GetTickCount (MA 0x00016876, KeTickCount): milliseconds. OpenMA: the
// steady clock's.
std::uint32_t tickCount() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// Vec3::RotateY (MA 0x00037d00, a core-owned helper not in core yet): about
// Y by `angle` radians (Math::SinCos), the input read before the output is
// written.
Vec3 rotateY(const Vec3& v, float angle) {
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c);
    const float x = v.x;
    const float y = v.y;
    const float z = v.z;
    Vec3 out;
    out.x = static_cast<float>(static_cast<X87>(c) * x + static_cast<X87>(s) * z);
    out.y = y;
    out.z = static_cast<float>(static_cast<X87>(c) * z - static_cast<X87>(s) * x);
    return out;
}

// The render state words 0 and 1 (+0xb0, +0xb4) with bits 0x20 and 0x200: a
// model with holes draws with them (OnDamage, OnDestroyed).
void markCut(SceneNode& model) {
    engine::MaterialRenderState state = model.renderState(); // MA 0x0004c290
    state.mask |= engine::MaterialRenderState::kTwoSidedSet; // 0x20
    state.bits |= engine::MaterialRenderState::kTwoSided;    // 0x200
    model.setRenderState(state); // slot 15
}

double gameTime() {
    return engine::gameTimer().gameTime(); // 0x364610
}

} // namespace

// MA 0x00117e80 MABuilding::MABuilding; MA 0x0018e260 (the window block)
MABuilding::MABuilding() {
    m_shadowCasterType = 1; // +0x74
    m_corporalFlags = (m_corporalFlags & ~kClearedFlags) | cf::TransparentBlockingCamera;
    MoeEntity::setCollidable(true); // MA 0x0006d820
    if (m_node != nullptr)
        m_node->setCollidable(true, 1);
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00118350 MABuilding::Create
std::unique_ptr<MoeEntity> MABuilding::create() {
    return std::make_unique<MABuilding>();
}

// MA 0x00118400 (scalar deleting), MA 0x00117fe0 MABuilding::~MABuilding, MA
// 0x0018e2c0 (the window block's destructor); the observer's thunk MA
// 0x00117fd0.
MABuilding::~MABuilding() = default;

// MA 0x001171d0
const char* MABuilding::typeName() const {
    return "Building";
}

// MA 0x00117820 MABuilding::Update
void MABuilding::update(std::uint32_t /*dtMs*/) {
    updateRespondState(); // MA 0x000e6220
    if (!engine::MoeEntityLibrary::editorMode() && !m_soundEvent.empty() &&
        (m_corporalFlags & cf::AmbientPlayed) == 0) {
        playAmbientEvent(); // MA 0x000e83c0
        m_corporalFlags |= cf::AmbientPlayed;
    }
    if (m_collapsePending && m_destroyed != nullptr) {
        SceneNode* model = m_destroyed->sceneNode(); // +0xa8
        if (m_collapseHoleIndex < m_holes.size()) {
            // One recorded hole a frame is cut into the collapse model.
            const std::uint32_t index = m_collapseHoleIndex++;
            cutHole(model, m_holes[index]);
        } else {
            setPendingDelete(true); // MA 0x0006d6a0
            if (model != nullptr)
                model->setVisible(true, 1); // MA 0x0004c180
            m_destroyed->setCorporalFlags(m_destroyed->corporalFlags() & ~kCollapseFrozen);
            if (MABuildingDestroyed* destroyed = asBuildingDestroyed(m_destroyed))
                destroyed->setImpactDir(m_holeNormal); // MA 0x00126f50
            m_destroyed->update(0);                    // slot 7
        }
    }
    if (m_hitPoints == m_maxHitPoints)
        return;
    if (m_flickerCount != 0) {
        GameRandom& rng = GameRandom::get(); // MA 0x000c74a0
        if (tickCount() > m_flickerTime) {
            // The original reads the LIGHTS node's flags unchecked (a building
            // only flickers when it has one).
            const bool shown = m_lights != nullptr && (m_lights->flags() & 1) != 0;
            const std::int32_t wait = rng.randRange(30, 100);
            m_flickerTime = static_cast<std::uint32_t>(wait) + tickCount();
            if (!shown) {
                if (m_lights != nullptr)
                    m_lights->setVisible(true, 1);
            } else {
                m_lights->setVisible(false, 1);
                --m_flickerCount;
            }
        }
    }
    // Finished smokes are destroyed and dropped.
    for (std::size_t i = 0; i < m_holeSmokes.size();) {
        SceneNode* smoke = m_holeSmokes[i];
        if (engine::mgfx::SceneNode::from(smoke)->isFinished()) { // MA 0x0020e510
            smoke->destroyTree();                                  // slot 4
            m_holeSmokes.erase(m_holeSmokes.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
}

// MA 0x00118070 MABuilding::Activate
bool MABuilding::activate() {
    if (!MACorporal::activate()) // MA 0x000eeb20
        return false;
    SceneNode* model = m_node;
    if (model != nullptr) {
        m_interior = model->find("INTERIOR", engine::FindMode::Exact, 1); // slot 21
        if (m_interior != nullptr)
            m_interior->setVisible(false, 1);
        m_windows = model->find("WINDOWS", engine::FindMode::Exact, 1);
        if (m_windows != nullptr) {
            // The windows' node types tell the cutter how to cut them.
            std::vector<SceneNode*> found;
            m_windows->findAll("_in", found, 1, engine::FindMode::Substring); // slot 23
            for (SceneNode* window : found)
                window->setUserData154(reinterpret_cast<void*>(std::uintptr_t{0x65})); // MA 0x0004c170
            found.clear();
            m_windows->findAll("_out", found, 1, engine::FindMode::Substring);
            for (SceneNode* window : found)
                window->setUserData154(reinterpret_cast<void*>(std::uintptr_t{0x66}));
        }
        m_exterior = model->find("EXTERIOR", engine::FindMode::Exact, 1);
        m_lights = model->find("LIGHTS", engine::FindMode::Exact, 1);
        if (m_lights != nullptr && kHideWindowLights) {
            std::vector<SceneNode*> found;
            m_lights->findAll("win", found, 1, engine::FindMode::Substring);
            for (SceneNode* light : found)
                light->setVisible(false, 1);
        }
    }
    MoeEntity* environment = pending::MAEnvironment_get(); // MA 0x000d4ee0
    if (environment != nullptr && m_lights != nullptr)
        m_lights->setVisible(pending::MAEnvironment_buildingLights(*environment), 1); // +0x208
    return true;
}

// MA 0x00117a60 MABuilding::OnRemove
void MABuilding::onRemove() {
    MACorporal::onRemove(); // MA 0x000e5990
    m_interior = nullptr;
    m_windows = nullptr;
    m_exterior = nullptr;
    m_lights = nullptr;
    m_holeSmokes.clear();
}

// MA 0x001174f0 MABuilding::Preload
bool MABuilding::preActivate() {
    bool ok = true;
    World& world = World::get();
    if (m_destroyedBuilding != 0) {
        MoeEntity* destroyed = world.spawnTemplate(m_library, m_destroyedBuilding, true, true, false);
        if (destroyed == nullptr) {
            ok = false;
        } else {
            ok = m_library->preActivateTree(*destroyed); // MA 0x0006be30
            m_library->destroyEntityTree(*destroyed);    // MA 0x0006c840
        }
    }
    // The World's renderer (+0x28, MA 0x000c6eb0) is read and dropped here.
    ResourceCache* cache = world.resourceCache();
    for (const char* effect : {kGlassShatter, kHoleSmoke, kBuildingFire, kSmokeColumn, kConcreteHit}) {
        if (cache == nullptr || !cache->preloadEffect(effect)) // MA 0x000fcc10
            ok = false;
    }
    const bool corporal = MACorporal::preActivate(); // MA 0x000e9c20
    return corporal && ok;
}

// MA 0x001171e0 MABuilding::CopyFrom
void MABuilding::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MABuilding"))) {
        const auto& other = static_cast<const MABuilding&>(src);
        m_destroyedBuilding = other.m_destroyedBuilding;
        m_damageThreshold = other.m_damageThreshold; // +0xdc MinDamThres
    }
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x00117050 MABuilding::GetClassInfo
const moe::ClassInfo* MABuilding::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MABuilding");
    return info;
}

// MA 0x00118b20 MABuilding::OnMessage
void MABuilding::handleMessage(engine::MoeMsg& msg) {
    if (msg.type() == MADamageMsg::kType) {
        MoeEntity* sender = msg.sender() != nullptr ? static_cast<MoeEntity*>(msg.sender()) : nullptr;
        if (sender != nullptr && sender->isExactly(classId("MAProjectile")) && // 0x388db8
            !pending::MAProjectile_playerFired(*sender)) {                    // +0x254
            const X87 scaled =
                static_cast<X87>(pending::MAProjectile_damage(*sender)) * static_cast<X87>(kAiDamageScale);
            pending::MAProjectile_setDamage(*sender, ftolU32(scaled)); // +0x218
        }
    }
    MACorporal::handleMessage(msg); // MA 0x000e8c40
    if (msg.type() == MADamageMsg::kType)
        onDamage(msg);
    else if (msg.type() == MADestroyedMsg::kType)
        onDestroyed();
}

// MA 0x00118590 MABuilding::SaveProperties
bool MABuilding::saveProperties(moe::PropertyBag& bag) {
    bag.set("DestroyedBuilding", Variant::makeUInt32(m_destroyedBuilding));
    bag.set("MinDamThres", Variant::makeUInt32(m_damageThreshold));
    return MACorporal::saveProperties(bag); // MA 0x000eb690
}

// MA 0x00118bc0 MABuilding::LoadProperties
bool MABuilding::loadProperties(const moe::PropertyBag& bag) {
    m_destroyedBuilding = bag.get("DestroyedBuilding", Variant::makeUInt32(m_destroyedBuilding)).asUInt32();
    m_damageThreshold = bag.get("MinDamThres", Variant::makeUInt32(m_damageThreshold)).asUInt32();
    return MACorporal::loadProperties(bag); // MA 0x000ecee0
}

// MA 0x00118710 MABuilding::OnDamage. The sender's forward (its body's,
// MoePhysicsBody::GetForward) aims the hole's smoke; a projectile gives its
// BuildingHoleRadius and damage, anything else (a 'Mech walking into the
// building, MAMech::BodyCheckBuilding) the impact's +0x04 and +0x08 words,
// the damage taken at once (destroying the building posts the destroyed
// message; a network client stops there).
void MABuilding::onDamage(const engine::MoeMsg& msg) {
    const MADamageMsg* damage = MADamageMsg::from(msg);
    MoeEntity* sender = msg.sender() != nullptr ? static_cast<MoeEntity*>(msg.sender()) : nullptr;
    if (damage == nullptr || m_collapsePending)
        return;
    if (m_holes.size() > kMaxHolesBefore)
        return;
    const MACorporal* senderCorporal = asCorporal(sender);
    // OpenMA: the original reads the sender's flags and body unchecked.
    if (senderCorporal == nullptr || (senderCorporal->corporalFlags() & kCutsHoles) == 0 || damage->splash)
        return;
    Vec3 forward;
    if (const engine::MoePhysicsBody* body = senderCorporal->physicsBody())
        body->getForward(forward); // MA 0x002191e0
    float radius = 0.0f;
    std::uint32_t amount = 0;
    if (sender->isExactly(classId("MAProjectile"))) {
        radius = pending::MAProjectile_buildingHoleRadius(*sender); // +0x204
        amount = pending::MAProjectile_damage(*sender);             // +0x218
    } else {
        radius = damage->impact.invInertia.x;                                  // msg +0x1c
        amount = ftolU32(static_cast<X87>(damage->impact.invInertia.y));     // msg +0x20
        if (takeDamage(static_cast<std::int32_t>(amount), nullptr)) {          // slot 23
            MADestroyedMsg destroyed(this, this);                              // MA 0x00186ed0
            destroyed.impact = damage->impact;
            destroyed.post(); // MA 0x00186fc0
            World& world = World::get();
            if (GameOptions::get().isMultiplayer()) { // +0x84
                if (!world.netIsHost())               // MA 0x000c7260
                    return;
                world.netSendDestroyed(this, 1, 1, 0, -1, -1); // MA 0x000c7330
            }
        }
    }
    if (amount <= m_damageThreshold || damage->impact.contact == nullptr) // +0xdc, msg +0x60
        return;
    BuildingHole hole;
    hole.radius = radius;
    hole.position = damage->impact.leverArm; // msg +0x38: the hit point
    hole.time = static_cast<float>(gameTime());
    SceneNode* model = m_node;
    if (isNearLastHole(hole))
        return;
    m_fireCount = 0;
    m_glassCount = 0;
    m_concreteCount = 0;
    if (!cutHole(model, hole)) {
        spawnHoleSmoke(hole.position, model, forward);
        if (model != nullptr) {
            const Mat44 inverse = model->inverseWorldMatrix(); // the world (+0x110) inverted
            const Vec3 local = inverse.transformPoint(hole.position); // MA 0x001f65f0
            spawnFire(local, model);
        }
        return;
    }
    if (model != nullptr)
        markCut(*model);
    m_holes.push_back(hole); // MA 0x001182d0
    // (The sender's body is asked for once more and the answer dropped.)
    m_holeNormal = forward;
    const engine::MoePhysicsBody* body = physicsBody();
    const float heading = body != nullptr ? body->state().heading : 0.0f; // +0x74
    const float angle = static_cast<float>((static_cast<X87>(heading) + kHalfTurnDegrees) * kDegreesToRadians);
    m_holeNormal = rotateY(m_holeNormal, angle); // MA 0x00037d00
    (void)m_holeNormal.normalize();               // MA 0x00037c50
    // A transform is then made from the normal and (0, 1, 0) (MA 0x001f56a0,
    // 0x001f55a0) and dropped.
    spawnHoleSmoke(hole.position, model, forward);
    if (m_interior != nullptr && (m_interior->flags() & 1) == 0)
        pending::MABuilding_showInterior(*this, true); // MA 0x000e22c0
    if (m_lights != nullptr && (m_lights->flags() & 1) != 0)
        m_flickerCount = GameRandom::get().randRange(2, 3);
}

// MA 0x00117680 MABuilding::OnDestroyed
void MABuilding::onDestroyed() {
    if (m_hasRoads) // +0x16c
        updatePathBlockers(); // MA 0x000e85c0
    if (m_destroyedBuilding == 0)
        return;
    MoeEntity* spawned = World::get().spawnTemplate(m_library, m_destroyedBuilding, true, false, false);
    m_destroyed = asCorporal(spawned);
    if (m_destroyed == nullptr) // OpenMA: a template that is no corporal is treated as none
        return;
    if (MABuildingDestroyed* destroyed = asBuildingDestroyed(m_destroyed))
        destroyed->setSourceMaxHitPoints(m_maxHitPoints); // +0x190
    m_destroyed->setCorporalFlags(m_destroyed->corporalFlags() | kCollapseFrozen);
    engine::traversePreOrder(*m_destroyed, &engine::MoeEntityLibrary::activateEntityCB);
    std::uint32_t flags = m_destroyed->corporalFlags();
    flags ^= ((static_cast<std::uint32_t>(m_forceLandHeight) << 10) ^ flags) & cf::ForceLandHeight;
    m_destroyed->setCorporalFlags(flags);
    if (engine::MoePhysicsBody* body = m_destroyed->physicsBody())
        body->setTerrainFollow(m_forceLandHeight); // MA 0x00216ff0
    if ((m_corporalFlags & cf::StaticModel) != 0) {
        Vec3 position = this->position(); // MA 0x000e7700
        position.y = m_initialHeight;     // +0x170
        m_destroyed->setPosition(position); // MA 0x000e76b0
    }
    m_destroyed->setLastAttacker(m_lastAttacker); // +0x110
    copyTransformTo(*m_destroyed);
    SceneNode* model = m_destroyed->sceneNode();
    if (model != nullptr) {
        model->updateTransforms(true); // slot 29
        model->setVisible(false, 1);   // MA 0x0004c180
    }
    m_destroyed->setCorporalFlags(m_destroyed->corporalFlags() & ~cf::StaticModel);
    m_collapsePending = true;
    if (model != nullptr)
        markCut(*model);
}

// MA 0x00117380 MABuilding::CutHole
bool MABuilding::cutHole(SceneNode* model, const BuildingHole& hole) {
    if (static_cast<std::int32_t>(engine::mem::availablePhysicalMemory()) < kMinFreeMemory) // 0x33d8b4
        return true;
    if (model == nullptr) // OpenMA: the original reads the model's owner unchecked
        return false;
    World& world = World::get();
    const auto* owner = static_cast<const MoeEntity*>(model->owner()); // +0x150
    const bool building = owner == nullptr || !owner->isExactly(classId("MABuildingDestroyed")); // 0x388da0
    if (!building_cutter::begin(world.sceneMgr(), hole.position, model, world.shardMesh(), m_library, building)) {
        building_cutter::end();
        return false;
    }
    const bool cut = building_cutter::cut(model, hole.radius, hole.position);
    building_cutter::end();
    return cut;
}

// MA 0x00117440 MABuilding::CopyTransformTo
void MABuilding::copyTransformTo(MACorporal& destroyed) {
    if (engine::MoePhysicsBody* body = destroyed.physicsBody()) {
        engine::MoeMotionState& state = body->state(); // +0x48
        state.position = position();                    // MA 0x000e7700
        state.heading = static_cast<float>(heading());  // MA 0x000e7760
        if (m_body != nullptr) {
            state.pitch = m_body->state().pitch; // +0x78
            state.roll = m_body->state().roll;   // +0x7c
        } else {
            state.pitch = 0.0f;
            state.roll = 0.0f;
        }
    }
    SceneNode* model = destroyed.sceneNode();
    if (model != nullptr && m_node != nullptr) {
        model->setPosition(m_node->position()); // slot 12, MA 0x0004c200
        model->setRotation(m_node->rotation()); // slot 13, MA 0x0004c210
    }
    destroyed.attachTo(m_parent, true); // MA 0x00070bc0
}

// MA 0x001175d0 MABuilding::IsNearLastHole
bool MABuilding::isNearLastHole(const BuildingHole& hole) const {
    if (m_holes.empty())
        return false;
    const BuildingHole& last = m_holes.back();
    const X87 dx = static_cast<X87>(hole.position.x) - last.position.x;
    const X87 dy = static_cast<X87>(hole.position.y) - last.position.y;
    const X87 dz = static_cast<X87>(hole.position.z) - last.position.z;
    const float distanceSq = static_cast<float>((dz * dz + dy * dy) + dx * dx);
    return distanceSq < kNearHoleSq;
}

// MA 0x00117300 MABuilding::IsNearHoleSmoke
bool MABuilding::isNearHoleSmoke(const Vec3& position) const {
    for (const SceneNode* smoke : m_holeSmokes) {
        const Vec3& p = smoke->position(); // MA 0x0004c200
        const X87 dx = static_cast<X87>(position.x) - p.x;
        const X87 dy = static_cast<X87>(position.y) - p.y;
        const X87 dz = static_cast<X87>(position.z) - p.z;
        if ((dz * dz + dx * dx) + dy * dy < kNearSmokeSq)
            return true;
    }
    return false;
}

// MA 0x00118420 MABuilding::SpawnHoleSmoke. The smoke goes 2 * forward from
// the hit point (the forward as given: the original normalizes a copy and
// does not use it).
void MABuilding::spawnHoleSmoke(const Vec3& hitPoint, SceneNode* model, const Vec3& forward) {
    ResourceCache* cache = World::get().resourceCache(); // +0x58
    SceneNode* smoke = cache != nullptr ? cache->instantiateEffect(kHoleSmoke) : nullptr; // MA 0x000fc680
    if (smoke == nullptr)
        return;
    if (m_holeSmokes.size() >= kMaxSmokes || model == nullptr) {
        // The original leaves the new effect behind here, attached to nothing.
        // OpenMA: deleted (OpenMA owns what it makes).
        smoke->destroyTree();
        return;
    }
    model->addChild(smoke); // slot 1
    const Mat44 inverse = model->inverseWorldMatrix();
    Vec3 position;
    position.x = static_cast<float>(static_cast<X87>(hitPoint.x) + static_cast<X87>(forward.x) * 2.0);
    position.y = static_cast<float>(static_cast<X87>(hitPoint.y) + static_cast<X87>(forward.y) * 2.0);
    position.z = static_cast<float>(static_cast<X87>(hitPoint.z) + static_cast<float>(forward.z * 2.0f));
    inverse.transformPointInPlace(position); // MA 0x001f6670
    if (isNearHoleSmoke(position))
        return; // it stays under the model, never started nor tracked
    smoke->setPosition(position); // slot 12
    engine::mgfx::SceneNode* fx = engine::mgfx::SceneNode::from(smoke);
    Vec3 velocity;
    fx->getEmitterVelocity(&velocity, 0); // MA 0x0020e3a0
    velocity.x = static_cast<float>(static_cast<X87>(velocity.x) * m_holeNormal.x);
    velocity.z = static_cast<float>(static_cast<X87>(velocity.z) * m_holeNormal.z);
    fx->setEmitterVelocity(velocity, 0); // MA 0x0020e350
    fx->start();                         // MA 0x0020e340
    m_holeSmokes.push_back(smoke);       // MA 0x00118310
}

// MA 0x00117110 MABuilding::SpawnGlassShatter
void MABuilding::spawnGlassShatter(const Vec3& local, SceneNode* node) {
    if (m_glassCount >= kMaxGlass)
        return;
    if (MoeEntity* environment = pending::MAEnvironment_get()) {
        pending::MAEnvironment_spawnBuildingFire(*environment, kGlassShatter, local, node); // MA 0x000d6ac0
        ++m_glassCount;
    }
}

// MA 0x00117150 MABuilding::SpawnFire
void MABuilding::spawnFire(const Vec3& local, SceneNode* node) {
    if (m_fireCount >= kMaxFire)
        return;
    if (MoeEntity* environment = pending::MAEnvironment_get()) {
        pending::MAEnvironment_spawnBuildingFire(*environment, kBuildingFire, local, node);
        ++m_fireCount;
    }
}

// MA 0x00117190 MABuilding::SpawnConcreteHit
void MABuilding::spawnConcreteHit(const Vec3& local, SceneNode* node) {
    if (m_concreteCount >= kMaxConcrete)
        return;
    if (MoeEntity* environment = pending::MAEnvironment_get()) {
        pending::MAEnvironment_spawnBuildingFire(*environment, kConcreteHit, local, node);
        ++m_concreteCount;
    }
}

MABuilding* asBuilding(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MABuilding")) ? static_cast<MABuilding*>(entity) : nullptr;
}

} // namespace ma::game
