// MACorporal: the frame's work (unit G04): update and execute, collisions and
// collision damage, the damage and destroyed messages, effects and the
// replacement by a wreck, terrain alignment, toppling and burning, the
// weapon groups, the respond states.
#include "core/Math.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoeImpactInfo.h"
#include "engine/physics/MoePhysics.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneQuery.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/SDS.h"
#include "engine/terrain/Terrain.h"
#include "game/ai/MAPathDB.h"
#include "game/audio/ChatterBox.h"
#include "game/entity/MACorporal.h"
#include "game/fx/MACorporalDestroyed.h"
#include "game/fx/MAEffect.h"
#include "game/hud/PlayerTargeting.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMessages.h"
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"
#include "game/mission/MAResourceUpdate.h"
#include "game/pickups/MAPowerupDrop.h"
#include "game/player/GameOptions.h"
#include "game/player/InputEvent.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/structures/MABuildingDestroyed.h"
#include "game/subobj/MAModSubObject.h"
#include "game/units/MATank.h"
#include "game/weapons/MAProjectile.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "game/world/environment/MAEnvironment.h"
#include "game/world/terrain/MATerrain.h"

#include <bit>
#include <cstring>
#include <vector>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
namespace cf = corporal_flag;

namespace {

// The body's two kinematic bytes (+0x261 position, +0x262 angles) set: the
// body is not moved by its own step this frame.
void setKinematicFlags(engine::MoePhysicsBody* body) {
    body->setKinematic(true);
    body->setKinematicRotation(true);
}

} // namespace

namespace {

constexpr float kDegToRad = 0.017453292f; // MA 0x002ea128
constexpr float kRadToDeg = 57.295776f;   // MA 0x002f6cc0
constexpr float kQuarterTurn = 90.0f;     // MA 0x002fb20c
// The rates MoePhysics::Approach (MA 0x00218080) brings the tilt back with:
// AlignToTerrain MA 0x0034be60 / 0x0034be64, AlignToNormal MA 0x0034be68 /
// 0x0034be6c.
constexpr float kTerrainTiltSpring = 20.0f;
constexpr float kTerrainTiltDamping = 5.0f;
constexpr float kNormalTiltSpring = 100.0f;
constexpr float kNormalTiltDamping = 2.0f;
constexpr float kToppleEnd = 0.34906587f;      // MA 0x002fca78, 20 degrees
constexpr float kToppleEndInverse = 2.864789f; // MA 0x002fca74
// MA 0x0034be34: the collision query's "every contact" word (the int 1).
constexpr std::int32_t kCollisionAllContacts = 1;
// MA 0x002fca38
constexpr const char* kBuildingFire = "\\SpecialEffects\\BD_BuildingFire_MD\\BD_BuildingFire_MD.cfx";

// MA 0x00387e30, 0x00387e34: when "Bld-Metal Hits" last played for a
// projectile hit and for a ramming mech (game ms).
std::uint32_t s_lastProjectileHitSound = 0;
std::uint32_t s_lastRamSound = 0;
// MA 0x00387e08: the collision highlight, a debug option nothing in retail
// sets.
bool s_showCollisions = false;

// The scratch lists the collision code keeps between calls (MA 0x00387e60
// the neighbours, 0x00387e54 the contacts, 0x00387e48 the accepted contacts,
// 0x00387e38 the separation test's contacts; atexit frees them). The STLport
// helpers that copy, clear and free them (MA 0x000e8630, 0x000e97e0,
// 0x000e98e0, 0x000e9900, 0x000e9e00) are std::vector's.
std::vector<void*> s_neighbours;
std::vector<engine::SceneCollisionHit> s_contacts;
std::vector<engine::SceneCollisionHit> s_accepted;
std::vector<engine::SceneCollisionHit> s_separation;

// A message's sender (or receiver) as an entity: the receiver interface
// sits at +0x24 of an entity.
MoeEntity* entityOf(engine::MoeMsgReceiver* r) {
    return r ? static_cast<MoeEntity*>(r) : nullptr;
}

std::uint32_t gameTimeMs() {
    return engine::gameTimer().gameTimeMs();
}

// The fields of a damage (0x65) or destroyed (0x66) message as MADamageMsg
// and MADestroyedMsg (unit G07) hold them. OpenMA: a message of another type
// reads as a freshly constructed one (the original reads the fields of
// whatever it was given).
const MADamageMsg& damageFields(const engine::MoeMsg& msg) {
    static const MADamageMsg defaults(static_cast<engine::MoeMsgReceiver*>(nullptr), nullptr);
    const MADamageMsg* damage = MADamageMsg::from(msg);
    return damage != nullptr ? *damage : defaults;
}

const MADestroyedMsg& destroyedFields(const engine::MoeMsg& msg) {
    static const MADestroyedMsg defaults(static_cast<engine::MoeMsgReceiver*>(nullptr), nullptr);
    const MADestroyedMsg* destroyed = MADestroyedMsg::from(msg);
    return destroyed != nullptr ? *destroyed : defaults;
}

// MA 0x00188670 MADamageMsg::MADamageMsg(receiver, sender) with the impact
// copied in, MA 0x00188760 MADamageMsg::Send, MA 0x001886e0 (the caller's
// copy destroyed).
void sendDamage(MoeEntity* receiver, MoeEntity* sender, const engine::MoeImpactInfo& impact) {
    MADamageMsg msg(receiver, sender);
    msg.impact = impact;
    msg.post();
}

// MA 0x00186ed0 MADestroyedMsg::MADestroyedMsg(receiver, sender), the impact
// copied in when given, MA 0x00186fc0 MADestroyedMsg::Post, MA 0x00186f40.
void postDestroyed(MoeEntity* receiver, MoeEntity* sender, const engine::MoeImpactInfo* impact) {
    MADestroyedMsg msg(receiver, sender);
    if (impact != nullptr)
        msg.impact = *impact;
    msg.post();
}

// MoeTreeNode::AttachTo(terrain entity 0x00387d34, at the end). OpenMA: not
// without a terrain entity (the original has one in every level).
void attachToTerrain(MoeEntity& e) {
    if (MoeEntity* terrain = MATerrain::instance())
        e.attachTo(terrain, true);
}

// The corporal's weapon loadout (+0xbc), an MAWeaponLoadout (MACorporal finds
// it by that class, the Game clones one).
MAWeaponLoadout* loadoutOf(MoeEntity* loadout) {
    return asWeaponLoadout(loadout);
}

} // namespace

// --- update and execute ------------------------------------------------------------------

// MA 0x000e9530 MACorporal::Update
void MACorporal::update(std::uint32_t dtMs) {
    if (m_corporalFlags & cf::Removed)
        return;
    if (m_weaponLoadout && loadoutOf(m_weaponLoadout)->downgradeSpentGroups()) // MA 0x000c6b80
        selectWeaponGroup(m_selectedWeaponGroup);
    if (m_weaponLoadout &&
        loadoutOf(m_weaponLoadout)->isGroupDisabled(m_selectedWeaponGroup)) // MA 0x000c59a0
        cycleWeaponGroup();
    if (m_weaponBits & 4)
        m_weaponBits &= ~6u;
    if (m_corporalFlags & cf::Toppling) {
        updateToppling(dtMs);
        return;
    }
    if (m_corporalFlags & cf::Dying) {
        if (m_body) { // OpenMA: no body before activation
            setKinematicFlags(m_body);
            m_body->freeState().velocity = Vec3{};
        }
        if (static_cast<double>(m_swapTime) < engine::gameTimer().gameTime())
            swapToDestroyed(!isExactly(classId("MAMech")));
    }
    if ((m_corporalFlags & cf::IsCombustible) && (m_corporalFlags & cf::Burning))
        updateBurning();
    if (!engine::MoeEntityLibrary::editorMode() && !m_soundEvent.empty() &&
        !(m_corporalFlags & cf::AmbientPlayed)) {
        playAmbientEvent();
        m_corporalFlags |= cf::AmbientPlayed;
    }
    if (m_body) // OpenMA: no body before activation
        m_body->step(dtMs);
    updateAfterStep(dtMs);
    updateRespondState();
    MAEntity::update(dtMs);
    if (m_weaponBits & 2)
        m_weaponBits |= 4;
}

// MA 0x000ea2c0 MACorporal::Execute: timed by the stopwatch MA 0x003893d0
// (B01's statics; profiling only).
void MACorporal::execute(std::uint32_t /*dtMs*/) {
    if (m_corporalFlags & cf::Removed)
        return;
    Stopwatch& watch = engine::statics::corporalExecuteStopwatch();
    watch.start(false);
    if (m_corporalFlags & cf::IgnoreCollision) {
        // The original returns here with the stopwatch still running.
        updateIgnoredCollision();
        return;
    }
    if (MAGameState::get().shouldProcessCollision(this)) // MA 0x000cbff0, MA 0x00181ef0
        processCollisions();
    watch.stop();
}

// MA 0x000e8ac0 MACorporal::SyncModelToBody: when the game state says so,
// the node takes the body's position, the slope (AlignToTerrain with flag
// 0x800) and the body's angles; otherwise the body is told to skip (+0x261,
// +0x262).
bool MACorporal::syncModelToBody(std::uint32_t /*dtMs*/) {
    if (MAGameState::get().shouldSyncVisual(this)) { // MA 0x000cbff0, MA 0x00181f80
        if (m_body == nullptr)                       // OpenMA: no body before activation
            return true;
        m_node->setPosition(m_body->state().position);
        if (m_corporalFlags & cf::AlignToTerrain)
            alignToTerrain();
        const Vec3 a = m_body->state().angles();
        Transform rotation;
        rotation.setEuler(static_cast<float>(static_cast<X87>(a.x) * kDegToRad),
                          static_cast<float>(static_cast<X87>(a.y) * kDegToRad),
                          static_cast<float>(static_cast<X87>(a.z) * kDegToRad));
        m_node->setRotation(rotation);
        return true;
    }
    if (m_body)
        setKinematicFlags(m_body);
    return false;
}

// --- collisions --------------------------------------------------------------------------

// MA 0x000e7cc0
bool MACorporal::shouldCollideWith(MoeEntity* other) {
    if (other->isExactly(classId("MATerrain")) || !other->hasFlag(engine::moe_flag::ExecuteEnabled))
        return false;
    // The original asks about MAEffectShield twice.
    if (other->isExactly(classId("MAEffectShield")) || other->isExactly(classId("MAEffectShield")))
        return false;
    return !other->isExactly(classId("MAProjectile"));
}

// MA 0x000ea000 MACorporal::ProcessCollisions: the scene nodes near this
// one's (the spatial database's neighbours of its handle); for each whose
// owner is collidable and accepted (slot 33), the scene's collision query
// between the two nodes; each contact whose normal (normalized) is not
// within 0.8 (dot) of one already accepted is accepted and sent as
// collision damage; then both may flash.
void MACorporal::processCollisions() {
    if (!m_node || !hasFlag(engine::moe_flag::ExecuteEnabled) || !isCollidable())
        return;
    engine::SceneMgr* sceneMgr = World::get().sceneMgr();
    engine::SDS* sds = World::get().sds();
    s_neighbours.clear();
    if (m_node->sdsHandle() && sds) // OpenMA: no spatial database while the world is pending
        sds->queryHandle(m_node->sdsHandle(), s_neighbours);
    engine::SceneCollisionRequest query;
    query.type = m_collisionType;
    query.nodeA = m_node;
    query.nodeB = nullptr;
    query.wantContacts = true;
    query.findAll = kCollisionAllContacts;
    for (void* n : s_neighbours) {
        auto* node = static_cast<SceneNode*>(n);
        if (!node)
            continue;
        auto* owner = static_cast<MoeEntity*>(node->owner());
        if (!owner || !owner->isCollidable() || !shouldCollideWith(owner))
            continue;
        query.nodeB = node;
        s_contacts.clear();
        // MA 0x0004b7b0 SceneMgr::CollisionQueryB (the query object's MA
        // 0x00051bb0). OpenMA: a World without a scene finds none.
        if (sceneMgr == nullptr || sceneMgr->collisionPair(query, s_contacts) == 0)
            continue;
        s_accepted.clear();
        for (engine::SceneCollisionHit& c : s_contacts) {
            (void)c.direction.normalize();
            bool repeat = false;
            for (const engine::SceneCollisionHit& a : s_accepted) {
                const X87 d = (static_cast<X87>(a.direction.z) * c.direction.z +
                               static_cast<X87>(a.direction.x) * c.direction.x) +
                              static_cast<X87>(a.direction.y) * c.direction.y;
                if (d > 0.8f) { // MA 0x002fcba8
                    repeat = true;
                    break;
                }
            }
            if (repeat)
                continue;
            s_accepted.push_back(c);
            // The owner is an MACorporal in the original's data (nodes are
            // owned by corporals); OpenMA checks.
            if (MACorporal* other = asCorporal(owner))
                sendCollisionDamage(c, other);
        }
        flashCollision(this);
        flashCollision(owner);
    }
}

// MA 0x000e83e0
bool MACorporal::highestCorner(const engine::BoundingVolume* volume, float& out) {
    if (!volume || volume->kind() != engine::VolumeKind::Obb)
        return false;
    Vec3 corners[8];
    static_cast<const engine::OBBVolume*>(volume)->world().corners(corners); // +0x14's slot 0, MA 0x001f71e0
    // The first corner replaces -100 unless -100 is greater; each next one
    // replaces the best unless the best is greater (NaN replaces).
    X87 best = -100.0f; // MA 0x002fca24
    if (!(best > corners[0].y))
        best = corners[0].y;
    for (int i = 1; i < 8; ++i) {
        if (!(best > corners[i].y))
            best = corners[i].y;
    }
    out = static_cast<float>(best);
    return true;
}

// MA 0x000e6be0 MACorporal::SendCollisionDamage: a damage message to this
// corporal from `other` with other's impact (the contact's normal, zero when
// a static other's (flag 0x1000) highest corner is less than 1 above this
// body); then, unless other is static or the game state says its collision
// is due, one to other from this with this body's impact and the reversed
// normal.
void MACorporal::sendCollisionDamage(const engine::SceneCollisionHit& contact, MACorporal* other) {
    Vec3 normal = contact.direction;
    if (other->m_corporalFlags & cf::StaticModel) {
        float top = 0;
        if (highestCorner(contact.volumeB, top)) {
            const X87 above = static_cast<X87>(top) - bodyPosition().y;
            if (above < 1.0f) // MA 0x002e8dc0
                normal = Vec3{0.0f, 0.0f, 0.0f};
        }
    }
    engine::MoeImpactInfo toThis;
    toThis.initFromBody(other->m_body); // MA 0x0021b030
    toThis.leverArm = Vec3{0.0f, 0.0f, 0.0f};
    toThis.contact = contact.topB;
    toThis.normal = normal;
    toThis.other = other;
    sendDamage(this, other, toThis);
    m_lastCollisionTime = static_cast<float>(engine::gameTimer().gameTime());
    if (!(other->m_corporalFlags & cf::StaticModel) &&
        !MAGameState::get().isCollisionDue(other)) { // MA 0x000cbff0, MA 0x00181e70
        engine::MoeImpactInfo toOther;
        toOther.initFromBody(m_body);
        toOther.leverArm = Vec3{0.0f, 0.0f, 0.0f};
        toOther.normal = -normal;
        toOther.contact = contact.topB;
        toOther.other = other;
        sendDamage(other, this, toOther);
    }
}

// MA 0x000e9e50: with the debug option, the collided corporal's node gets
// the highlight render state (mask 0x100000, bits 0x1800) and goes on the
// highlight list (MA 0x0006c460, a push_back; nothing in this unit reads
// the list).
void MACorporal::flashCollision(MoeEntity* entity) {
    MACorporal* c = asCorporal(entity);
    if (!c || !s_showCollisions || !c->m_node)
        return;
    engine::MaterialRenderState state = c->m_node->renderState();
    state.bits |= 0x1800;
    state.mask |= 0x100000;
    c->m_node->setRenderState(state);
}

// MA 0x000e7c90
void MACorporal::ignoreCollisionsWith(const MoeEntity& other) {
    m_ignoredUid = other.uid();
    m_corporalFlags |= cf::IgnoreCollision;
}

// MA 0x000e9ee0: while flags 0x20000 and 0x40000 name an entity to pass
// through, the two nodes are tested (query type 2); when the entity is gone
// the first flag is cleared, when they no longer touch both are and the
// body's speed cap goes back to 1000.
void MACorporal::updateIgnoredCollision() {
    if (!(m_corporalFlags & cf::IgnoreCollision) || m_ignoredUid == 0 ||
        !(m_corporalFlags & cf::IgnoreUntilApart))
        return;
    MoeEntity* other = m_library->findByUid(m_ignoredUid, true);
    if (!other) {
        m_ignoredUid = 0;
        m_corporalFlags &= ~cf::IgnoreCollision;
        return;
    }
    engine::SceneMgr* sceneMgr = World::get().sceneMgr();
    engine::SceneCollisionRequest query;
    query.type = 2;
    query.nodeA = m_node;
    MACorporal* o = asCorporal(other);
    query.nodeB = o ? o->m_node : nullptr;
    query.wantContacts = false;
    query.findAll = 0;
    s_separation.clear();
    if (sceneMgr != nullptr && sceneMgr->collisionPair(query, s_separation) != 0)
        return;
    m_corporalFlags &= ~(cf::IgnoreCollision | cf::IgnoreUntilApart);
    m_ignoredUid = 0;
    if (m_body) // OpenMA: no body before activation
        m_body->setSpeedCap(1000.0f);
}

// --- messages and damage -----------------------------------------------------------------

// MA 0x000e8c40 MACorporal::OnMessage (and its copy MA 0x00130940)
void MACorporal::handleMessage(engine::MoeMsg& msg) {
    MAEntity::handleMessage(msg);
    if (msg.type() == 0x65)
        onDamageMessage(msg);
    else if (msg.type() == 0x66)
        onDestroyedMessage(msg);
}

// MA 0x000e5e40 MACorporal::OnDamageMessage: PreDamage, ApplyDamage(alive
// before, alive after), PostDamage; a corporal the damage destroyed (not
// already dying) is then sent a destroyed message from the damage's sender
// with its impact. In a network game only the authority does that, and only
// for a mech whose type is not 0x16; any other corporal is credited to the
// network game instead.
void MACorporal::onDamageMessage(const engine::MoeMsg& msg) {
    MoeEntity* sender = entityOf(msg.sender());
    const bool wasAlive = m_hitPoints != 0;
    preDamage(msg);
    const bool isAlive = m_hitPoints != 0;
    applyDamage(msg, wasAlive, isAlive);
    postDamage(msg);
    if (!wasAlive || isAlive || (m_corporalFlags & cf::Dying))
        return;
    if (GameOptions::get().isMultiplayer()) {
        if (!World::get().netIsHost()) // MA 0x000c7260
            return;
        if (!isExactly(classId("MAMech"))) {
            World::get().netSendDestroyed(this, 1, 1, 0, -1, -1); // MA 0x000c7330
            return;
        }
        if (static_cast<MAMech*>(this)->mechType() == mech_type::Special22) // +0x4bc
            return;
    }
    const MADamageMsg& fields = damageFields(msg);
    postDestroyed(this, sender, &fields.impact);
}

// MA 0x000e6ee0 MACorporal::PreDamage: the amount and the attacker's player
// index by the sender's class; anything at or below the damage threshold
// (+0xdc, unsigned) is ignored, except the wrecks' rates which always
// apply; the hit points then go through TakeDamage (not for a mech), and
// the attacker is remembered when they reach 0.
void MACorporal::preDamage(const engine::MoeMsg& msg) {
    MoeEntity* sender = entityOf(msg.sender());
    std::uint32_t amount = 0;
    std::int32_t attacker = -1;
    bool skipThreshold = false;
    const MADamageMsg& fields = damageFields(msg);
    if (!sender) {
        // OpenMA: the original asks a null sender for its class (a crash);
        // nothing is applied.
    } else if (sender->isExactly(classId("MAProjectile"))) {
        const auto* projectile = static_cast<const MAProjectile*>(sender);
        amount = fields.splash ? projectile->splashDamage() : projectile->damage(); // +0x1f0, +0x218
        attacker = projectile->playerIndex();                                       // +0x258
    } else if (sender->isExactly(classId("MABuildingDestroyed"))) {
        if (m_hitPoints != 0) {
            const X87 rate =
                static_cast<X87>(static_cast<MABuildingDestroyed*>(sender)->damageRate()) * // +0x194
                engine::gameTimer().frameDt();
            amount = ftolU32(rate);
            attacker = static_cast<MACorporal*>(sender)->m_lastAttacker;
            skipThreshold = true;
        }
    } else if (sender->isExactly(classId("MACorporalDestroyed"))) {
        if (m_hitPoints != 0) {
            const X87 rate = static_cast<X87>(static_cast<MACorporalDestroyed*>(sender)->damageAmount()) *
                             engine::gameTimer().frameDt();
            amount = ftolU32(rate);
            attacker = static_cast<MACorporal*>(sender)->m_lastAttacker;
            skipThreshold = true;
        }
    } else if (const MAEffect* effect = asEffect(sender)) {
        amount = fields.splash ? effect->blastDamage() : effect->directDamage(); // +0x190, +0x220
        attacker = effect->playerIndex();                                        // +0x22c
    } else if (sender->isExactly(classId("MAMech"))) {
        amount = ftolU32(fields.impact.amount);
        MoeEntity* owner = sender->parent();
        if (owner && owner->isExactly(classId("MAPlayer")))
            attacker = player_access::index(owner);
    }
    if (!skipThreshold && amount <= m_damageThreshold)
        return;
    if (m_hitPoints == 0 || isExactly(classId("MAMech")))
        return;
    takeDamage(static_cast<std::int32_t>(amount), sender);
    if (m_hitPoints == 0)
        m_lastAttacker = attacker;
}

// OpenMA (see the header).
void MACorporal::forgetHitSoundTimes() {
    s_lastProjectileHitSound = 0;
    s_lastRamSound = 0;
}

// MA 0x000e7080 MACorporal::ApplyDamage: a direct hit by a moving player's
// vehicle (tank, vehicle, flyer or mech) on anything but a soldier plays
// "Bld-Metal Hits" at most every 500 ms; a projectile hit while alive (or
// just killed) spawns the hit effect (slot 31) over the threshold, plays the
// same sound for a player's shot (500 ms apart) and, unless splash or a
// mover, gives slot 40 the impact.
void MACorporal::applyDamage(const engine::MoeMsg& msg, bool wasAlive, bool isAlive) {
    MoeEntity* sender = entityOf(msg.sender());
    const MADamageMsg& fields = damageFields(msg);
    // The receiver is this corporal (the message's +0x10).
    MoeEntity* receiver = entityOf(msg.receiver());
    if (fields.direct && sender && sender->isExactly(classId("MAMech")) &&
        static_cast<MAMech*>(sender)->movingTime() > 1.0f &&
        static_cast<MAMech*>(sender)->playerIndex() >= 0 && receiver &&
        ((receiver->isKindOf(classId("MATank")) && !asTank(receiver)->isBoat()) || // MATank +0x8a5 (unit G10)
         receiver->isKindOf(classId("MAVehicle")) || receiver->isKindOf(classId("MAFlyer")) ||
         receiver->isKindOf(classId("MAMech"))) &&
        !isExactly(classId("MAPerson")) && gameTimeMs() - s_lastRamSound > 500u) {
        ChatterBox::get()->playEvent("Bld-Metal Hits", sender, false); // MA 0x000d2220, 0x000d2060
        s_lastRamSound = gameTimeMs();
    }
    if ((!wasAlive || isAlive) && sender && sender->isExactly(classId("MAProjectile"))) {
        if (m_damageThreshold < static_cast<const MAProjectile*>(sender)->damage()) // +0x218
            spawnHitEffect(sender, msg);
        if (gameTimeMs() - s_lastProjectileHitSound > 500u &&
            static_cast<const MAProjectile*>(sender)->playerIndex() >= 0) { // +0x258
            ChatterBox::get()->playEvent("Bld-Metal Hits", this, false);
            s_lastProjectileHitSound = gameTimeMs();
        }
        if (!fields.splash && !isKindOf(classId("MAMover")))
            slot40(sender, fields.impact.contact, fields.impact.leverArm, fields.impact.normal);
    }
}

// MA 0x000e7310 MACorporal::OnDestroyedMessage
void MACorporal::onDestroyedMessage(const engine::MoeMsg& msg) {
    // A player behind the sender counts the destruction of each objective.
    for (MoeEntity* p = entityOf(msg.sender()); p; p = p->parent()) {
        if (!p->isExactly(classId("MAPlayer")))
            continue;
        for (MoeEntity* c = child(); c; c = c->sibling()) {
            if (c->isExactly(classId("MAObjectiveType")))
                player_access::addStat(p, 0x17, 1); // MA 0x000e5850 MAPlayer::AddStat, inlined
        }
        break;
    }
    // The power-ups the drops below hold, at the body; the body stops.
    Vec3 at{0.0f, 0.0f, 0.0f};
    std::int32_t powerups = 0;
    if (m_body) {
        at = m_body->state().position;
        for (MoeEntity* c = child(); c; c = c->sibling()) {
            if (const MAPowerupDrop* drop = asPowerupDrop(c))
                powerups += static_cast<std::int32_t>(drop->numPowerups()); // +0x9c
        }
        setKinematicFlags(m_body);
        m_body->freeState().velocity = Vec3{};
    }
    std::int32_t spawned = 0;
    for (MoeEntity* c = child(); c; c = c->sibling()) {
        if (c->isKindOf(classId("MACamera")))
            postDestroyed(c, this, nullptr);
        if (MAPowerupDrop* drop = asPowerupDrop(c))
            drop->spawnPowerups(powerups, &spawned, at, false, 0, false); // MA 0x00188ae0
    }
    const MADestroyedMsg& fields = destroyedFields(msg);
    if ((m_corporalFlags & cf::Flag4) && fields.flag18) {
        spawnDestructionEffect();
        MoeEntity* sender = entityOf(msg.sender());
        if (sender && sender->isExactly(classId("MAMech")) && (m_corporalFlags & cf::MechTopples)) {
            // Toward the mech that destroyed it.
            const Vec3 mech = static_cast<MACorporal*>(sender)->bodyPosition();
            const Vec3 self = bodyPosition();
            m_toppleDirection = Vec3{static_cast<float>(static_cast<X87>(mech.x) - self.x),
                                     static_cast<float>(static_cast<X87>(mech.y) - self.y),
                                     static_cast<float>(static_cast<X87>(mech.z) - self.z)};
            (void)m_toppleDirection.normalize();
        }
        if (!(m_modelSwapDelay > 0.0f)) {
            swapToDestroyed(!isExactly(classId("MAMech")));
        } else if (!(m_corporalFlags & cf::Dying)) {
            m_corporalFlags |= cf::Dying;
            m_swapTime =
                static_cast<float>(engine::gameTimer().gameTime() + static_cast<X87>(m_modelSwapDelay));
        }
    }
    if (m_spawnerUid != 0) {
        MoeEntity* spawner = m_library->findByUid(m_spawnerUid, true);
        if (spawner && spawner->isExactly(classId("MASpawner")))
            postDestroyed(spawner, this, nullptr);
    }
}

// --- effects and replacement --------------------------------------------------------------

// MA 0x000e77f0 MACorporal::SpawnEffect: the template instantiated (and
// activated) through the world, attached to the terrain entity, placed and
// turned, flag 0x1000 cleared; optionally attached to this corporal
// (MAEffect::AttachTo); the spawned entity's +0x22c takes this corporal's
// player index: an effect's own (+0x22c), a mech's last attacker (+0x110).
void MACorporal::spawnEffect(std::uint32_t templateUid, const Vec3& at, float heading, float pitch,
                             float roll, bool attach, std::uint32_t attachArg) {
    if (templateUid == 0)
        return;
    MACorporal* fx = asCorporal(World::get().spawnTemplate(m_library, templateUid, true, true, true));
    if (!fx)
        return; // (OpenMA: also a stand-in for a class not ported yet)
    attachToTerrain(*fx);
    if (fx->m_body) { // OpenMA: no body before activation
        fx->m_body->state().position = at;
        fx->m_body->state().setAngles(Vec3{heading, pitch, roll});
    }
    fx->m_corporalFlags &= ~cf::StaticModel;
    // The original attaches and writes +0x22c whatever the spawned class is.
    // OpenMA: only an MAEffect is attached and takes the index (every effect
    // template the data names is one; unit G21's retail test).
    MAEffect* effect = asEffect(fx);
    if (attach && effect)
        effect->attachTo(this, (attachArg & 0xffu) != 0); // MA 0x00130d30 (the low byte)
    if (const MAEffect* self = asEffect(this)) {
        if (effect)
            effect->setPlayerIndex(self->playerIndex());
        return;
    }
    if (isKindOf(classId("MAMech")) && effect)
        effect->setPlayerIndex(m_lastAttacker);
}

// MA 0x000e7290
void MACorporal::spawnDestructionEffect() {
    if (m_destroyedEffect == 0)
        return;
    const Vec3 at = bodyPosition();
    const Vec3 a = bodyAngles();
    spawnEffect(m_destroyedEffect, at, a.x, a.y, a.z, isExactly(classId("MAMover")), 0);
}

// MA 0x000e8c80 MACorporal::SpawnHitEffect: the hit effect at the impact
// (at this corporal for splash) with the sender's angles; a flammable one
// starts a building fire at the hit (in its node's space) and a combustible
// one starts burning (an MANoIteration parent hands it to the terrain).
void MACorporal::spawnHitEffect(MoeEntity* sender, const engine::MoeMsg& msg) {
    const MADamageMsg& fields = damageFields(msg);
    const Vec3 at = fields.splash ? position() : fields.impact.leverArm;
    MACorporal* s = asCorporal(sender);
    const Vec3 a = s ? s->bodyAngles() : Vec3{};
    spawnEffect(m_hitEffect, at, a.x, a.y, a.z, false, 0);
    if (!(m_corporalFlags & cf::IsFlammable))
        return;
    MAEnvironment* environment = MAEnvironment::get(); // MA 0x000d4ee0
    if (!environment)
        return;
    Mat44 inverse = m_node->world();
    (void)inverse.invert();
    const Vec3 local = inverse.transformPoint(at);
    environment->spawnBuildingFire(kBuildingFire, local, m_node); // MA 0x000d6ac0
    if (m_corporalFlags & cf::IsCombustible) {
        m_corporalFlags |= cf::Burning;
        m_burnStartHitPoints = static_cast<float>(m_hitPoints);
        if (m_parent && m_parent->isExactly(classId("MANoIteration")))
            attachToTerrain(*this);
    }
}

// MA 0x000e6060
void MACorporal::copyNodePoses(SceneNode* source, SceneNode* dest) {
    if (!source || !dest)
        return;
    if (SceneNode* match = dest->find(source->name(), engine::FindMode::Exact, 1)) {
        match->setPosition(source->position());
        match->setRotation(source->rotation());
    }
    engine::ChildIterator it = 0;
    source->childBegin(it, 1);
    for (SceneNode* c = source->childNext(it, 1); c; c = source->childNext(it, 1))
        copyNodePoses(c, dest);
}

// MA 0x000e5fc0
bool MACorporal::copyModifierPoseCB(MoeEntity& modifier, MACorporal& corporal) {
    SceneNode* model = corporal.m_node;
    if (!modifier.isExactly(classId("MAModSubObjectRotate")) &&
        !modifier.isExactly(classId("MAModSubObjectOrient")) &&
        !modifier.isExactly(classId("MASubObjRespondRotate")) &&
        !modifier.isExactly(classId("MASubObjRespondTranslate")))
        return true;
    // Slot 29 (MA 0x00122b30 MAModSubObject::GetNode). OpenMA: a stand-in of
    // a modifier class not ported yet has no node.
    SceneNode* node = modifier.isKindOf(classId("MAModSubObject"))
                          ? static_cast<MAModSubObject&>(modifier).node()
                          : nullptr;
    if (!node || !model)
        return true; // OpenMA: the original assumes both
    if (SceneNode* match = model->find(node->name(), engine::FindMode::Exact, 1)) {
        match->setPosition(node->position());
        match->setRotation(node->rotation());
    }
    return true;
}

// MA 0x000e8fb0
void MACorporal::handOverTo(MACorporal* replacement, bool copyPoses) {
    if (replacement->m_body) { // OpenMA: no body before activation
        replacement->m_body->state().position = bodyPosition();
        replacement->m_body->state().setAngles(bodyAngles());
    }
    if (copyPoses) {
        SceneNode* model = replacement->m_node;
        engine::traversePostOrder(*this, [&](MoeEntity& e) { return copyModifierPoseCB(e, *replacement); });
        if (model && m_node) {
            model->setPosition(m_node->position());
            model->setRotation(m_node->rotation());
        }
    }
    remove(); // inline in the original: MA 0x000e78e0's body
    replacement->attachTo(m_parent, true);
    replacement->m_lastAttacker = m_lastAttacker;
}

// MA 0x000e8de0 (and its tail MA 0x000e8f10)
bool MACorporal::swapToDestroyed(bool copyPoses) {
    if ((isExactly(classId("MAFlyer")) || isExactly(classId("MAVehicle"))) && m_body) { // OpenMA: a body
        Vec3 a = m_body->state().angles();
        a.y = 0.0f;
        a.z = 0.0f;
        m_body->state().setAngles(a);
    }
    if (m_parent && m_parent->isExactly(classId("MANoIteration"))) {
        attachToTerrain(*this);
        m_corporalFlags &= ~cf::StaticModel;
    }
    if (m_corporalFlags & cf::MechTopples) {
        if (!(m_corporalFlags & cf::Toppling)) {
            m_corporalFlags |= cf::Toppling;
            if (m_body) { // OpenMA: no body before activation
                m_body->setMaxRotationSpeed(100.0f);
                m_body->setMaxRotationAccel(500.0f);
                m_body->setSteerToAngle(false);
                m_body->setDriveEnabled(false);
            }
            m_corporalFlags &= ~cf::StaticModel;
        }
        return false;
    }
    remove();
    if (!m_node)
        return false;
    MoeEntity* spawned = World::get().spawnTemplate(m_library, m_destroyedTemplate, true, true, true);
    if (!spawned)
        return false;
    MACorporal* wreck = asCorporal(spawned);
    if (!wreck)
        return false; // OpenMA: a stand-in for a class not ported yet
    handOverTo(wreck, copyPoses);
    // OpenMA: only an MACorporalDestroyed is registered (the original writes
    // its fields whatever the template's class; MACorporal::Preload reports a
    // destroyed template of another class).
    if (isOwned() && wreck->isKindOf(classId("MACorporalDestroyed")))
        static_cast<MACorporalDestroyed*>(wreck)->registerWreck(); // MA 0x0017b300
    wreck->m_corporalFlags =
        (wreck->m_corporalFlags & ~cf::ForceLandHeight) | (m_forceLandHeight ? cf::ForceLandHeight : 0u);
    if (wreck->m_body) // OpenMA: no body before activation
        wreck->m_body->setTerrainFollow(m_forceLandHeight);
    if (m_corporalFlags & cf::StaticModel) {
        Vec3 p = position();
        p.y = m_initialHeight;
        wreck->setPosition(p);
    }
    wreck->m_corporalFlags &= ~cf::StaticModel;
    wreck->update(0);
    return true;
}

// MA 0x000e84c0
void MACorporal::spawnPowerups() {
    std::int32_t powerups = 0;
    for (MoeEntity* c = child(); c; c = c->sibling()) {
        if (const MAPowerupDrop* drop = asPowerupDrop(c))
            powerups += static_cast<std::int32_t>(drop->numPowerups()); // +0x9c
    }
    const Vec3 at = m_body ? m_body->state().position : Vec3{};
    std::int32_t spawned = 0;
    for (MoeEntity* c = child(); c; c = c->sibling()) {
        if (MAPowerupDrop* drop = asPowerupDrop(c))
            drop->spawnPowerups(powerups, &spawned, at, false, 0, false); // MA 0x00188ae0
    }
}

// MA 0x000e8570: the template's power-up drops cloned under this corporal.
void MACorporal::clonePowerupDrops() {
    MoeEntity* tpl = m_library->findTemplate(m_templateId);
    if (!tpl)
        return;
    for (MoeEntity* c = tpl->child(); c; c = c->sibling()) {
        if (c->isExactly(classId("MAPowerupDrop"))) {
            if (MoeEntity* clone = m_library->cloneEntity(*c, nullptr))
                clone->attachTo(this, true);
        }
    }
}

// MA 0x000e85c0 MACorporal::UpdatePathBlockers: a corporal with roads blocks
// (type 0) the path nodes it owns within 100 of its body in both graphs.
void MACorporal::updatePathBlockers() {
    if (!m_hasRoads)
        return;
    MAPathDB* db = MAPathDB::current(); // 0x00387ae8
    if (!db)
        return;
    for (std::int32_t i = 0; i < 2; ++i) {
        if (engine::MoePathGraph* graph = db->graph(i)) // MA 0x00132be0
            graph->setTypeOfOwnedNodes(static_cast<std::int32_t>(m_uid), bodyPosition(), 100.0f, 0);
    }
}

// MA 0x000e7930
std::int32_t MACorporal::updateResourceZone() {
    MAResourceUpdate* zone = nullptr;
    for (MAResourceUpdate* z : MAResourceUpdate::activeList()) {
        const std::int32_t n = z->nation();
        if (n == 0 || n == m_nation) {
            zone = z;
            break;
        }
    }
    if (!zone)
        return 0;
    const Vec3 zp = zone->position(); // MA 0x00178c00
    const Vec3 me = position();
    const Vec3 d{static_cast<float>(static_cast<X87>(zp.x) - me.x),
                 static_cast<float>(static_cast<X87>(zp.y) - me.y),
                 static_cast<float>(static_cast<X87>(zp.z) - me.z)};
    const float radius = zone->radius(); // +0xb0
    if (math::fastLength3(d.x, d.y, d.z) < radius) {
        if (m_resourceZoneUid == 0) {
            m_resourceZoneUid = zone->uid();
            zone->enter(this); // MA 0x001789d0
        }
        if (m_resourceZoneUid == zone->uid())
            zone->inside(this); // MA 0x00178a50
        return 0;
    }
    if (m_resourceZoneUid == zone->uid()) {
        zone->leave(this); // MA 0x001782e0
        m_resourceZoneUid = 0;
    }
    return 0;
}

// MA 0x000e83c0 MACorporal::PlayAmbientEvent
void MACorporal::playAmbientEvent() {
    ChatterBox::get()->playEvent(m_soundEvent, this, false); // MA 0x000d2220, 0x000d2060
}

// --- respond states ------------------------------------------------------------------------

// MA 0x000e6220 MACorporal::UpdateRespondState
void MACorporal::updateRespondState() {
    if (!m_modifierTree)
        return;
    if (m_respondActivating != 0) {
        if (engine::MoeEntitySubModifier::countRespondDone(*m_modifierTree, m_respondActivating) !=
            m_respondCount)
            return;
        m_respondState = m_respondActivating;
        m_respondActivating = 0;
    }
    if (m_respondRequested != 0) {
        m_respondActivating = m_respondRequested;
        m_respondRequested = 0;
        m_respondCount = engine::MoeEntitySubModifier::countRespond(*m_modifierTree, m_respondActivating);
        engine::MoeEntitySubModifier::activateRespondTree(*m_modifierTree, m_respondActivating);
    }
}

// MA 0x000e7d30 MACorporal::RequestRespondState: state 1 only from 2, 2 only
// from 1; a state already being reached (or refused) clears the request.
void MACorporal::requestRespondState(std::int32_t state) {
    if (!m_modifierTree)
        return;
    if (m_respondActivating == state || (state == 1 && m_respondState != 2) ||
        (state == 2 && m_respondState != 1)) {
        m_respondRequested = 0;
        return;
    }
    m_respondRequested = state;
}

// --- terrain -----------------------------------------------------------------------------------

// MA 0x000e7e70 MACorporal::AlignToTerrain: the ground's normal under the
// body (up when it is neither on the ground nor airborne by slot 3), turned
// into the body's heading frame, gives target pitch and roll; the body's
// pitch and roll approach them with the rates at +0x80 and +0x88.
void MACorporal::alignToTerrain() {
    if (m_body == nullptr) // OpenMA: no body before activation
        return;
    const Vec3 pos = m_body->state().position;
    const Vec3 ang = m_body->state().angles();
    float s = 0, c = 0;
    math::sinCos(static_cast<float>(static_cast<X87>(ang.x) * kDegToRad), &s, &c);
    const float r00 = static_cast<float>(static_cast<X87>(c) - static_cast<X87>(s) * 0.0f);
    const float r01 = static_cast<float>(static_cast<X87>(c) * 0.0f + s);
    math::sinCos(static_cast<float>(static_cast<X87>(ang.x) * kDegToRad), &s, &c);
    const float r10 = static_cast<float>(static_cast<X87>(c) * 0.0f - s);
    const float r11 = static_cast<float>(static_cast<X87>(s) * 0.0f + c);
    Vec3 n{};
    // MA 0x00062ad0 Terrain::GetHeightAndNormal on the terrain global, with a
    // copy of the position (it receives the height). OpenMA: without a
    // terrain (MATerrain, unit G17, makes it) the normal stays as it was.
    if (engine::Terrain* terrain = MATerrain::terrain(); terrain != nullptr) {
        Vec3 probe = pos;
        terrain->getHeightAndNormal(probe, n);
    }
    if (!MAPhysicsBody::isOnGround(pos) && !m_body->isAirborne(m_body->state()))
        n = Vec3{0.0f, 1.0f, 0.0f};
    const X87 ny0 = static_cast<X87>(n.y) * 0.0f;
    const float a = static_cast<float>((static_cast<X87>(n.z) * r00 + static_cast<X87>(r01) * n.x) + ny0);
    const float b = static_cast<float>((static_cast<X87>(n.z) * r10 + static_cast<X87>(r11) * n.x) + ny0);
    const float pitchTarget = static_cast<float>(math::atan2(a, n.y) * kRadToDeg);
    const float rollTarget = static_cast<float>(math::atan2(n.y, b) * kRadToDeg - kQuarterTurn);
    float dPitch = static_cast<float>(math::wrapDegrees180(ang.y) - pitchTarget);
    float dRoll = static_cast<float>(math::wrapDegrees180(ang.z) - rollTarget);
    float rate80 = m_body->state().pitchRate;
    float rate88 = m_body->state().rollRate;
    (void)engine::MoePhysics::dampedSpring(dPitch, rate80, kTerrainTiltSpring,
                                           kTerrainTiltDamping); // MA 0x00218080
    (void)engine::MoePhysics::dampedSpring(dRoll, rate88, kTerrainTiltSpring,
                                           kTerrainTiltDamping); // MA 0x00218080
    m_body->state().pitchRate = rate80;
    m_body->state().rollRate = rate88;
    Vec3 out = ang;
    out.y = static_cast<float>(static_cast<X87>(dPitch) + pitchTarget);
    out.z = static_cast<float>(static_cast<X87>(dRoll) + rollTarget);
    m_body->state().setAngles(Vec3{ang.x, out.y, out.z});
}

// MA 0x000e80b0: AlignToTerrain with a given normal (normalized in the
// heading frame) and a linear tilt: pitch = z * 70 * 0.3, roll = x * -70,
// approached with rates 100 and 2. The two Atan2 results are computed and
// dropped.
void MACorporal::alignToNormal(const Vec3& normal) {
    if (m_body == nullptr) // OpenMA: no body before activation
        return;
    const Vec3 pos = m_body->state().position;
    const Vec3 ang = m_body->state().angles();
    float s = 0, c = 0;
    math::sinCos(static_cast<float>(static_cast<X87>(ang.x) * kDegToRad), &s, &c);
    const float r00 = static_cast<float>(static_cast<X87>(c) - static_cast<X87>(s) * 0.0f);
    const float r01 = static_cast<float>(static_cast<X87>(c) * 0.0f + s);
    math::sinCos(static_cast<float>(static_cast<X87>(ang.x) * kDegToRad), &s, &c);
    const float r10 = static_cast<float>(static_cast<X87>(c) * 0.0f - s);
    const float r11 = static_cast<float>(static_cast<X87>(s) * 0.0f + c);
    Vec3 n = normal;
    if (!MAPhysicsBody::isOnGround(pos) && !m_body->isAirborne(m_body->state()))
        n = Vec3{0.0f, 1.0f, 0.0f};
    const X87 ny0 = static_cast<X87>(n.y) * 0.0f;
    Vec3 v;
    v.y = n.y;
    v.z = static_cast<float>((static_cast<X87>(n.z) * r00 + static_cast<X87>(r01) * n.x) + ny0);
    v.x = static_cast<float>((static_cast<X87>(n.z) * r10 + static_cast<X87>(r11) * n.x) + ny0);
    (void)v.normalize();
    (void)math::atan2(v.z, v.y);
    const float pitchTarget =
        static_cast<float>(static_cast<X87>(v.z) * 70.0f * 0.3f); // MA 0x002fca20, 0x002eba20
    (void)math::atan2(v.y, v.x);
    const float rollTarget = static_cast<float>(static_cast<X87>(v.x) * -70.0f); // MA 0x002fca1c
    float dPitch = static_cast<float>(math::wrapDegrees180(ang.y) - pitchTarget);
    float dRoll = static_cast<float>(math::wrapDegrees180(ang.z) - rollTarget);
    float rate80 = m_body->state().pitchRate;
    float rate88 = m_body->state().rollRate;
    (void)engine::MoePhysics::dampedSpring(dPitch, rate80, kNormalTiltSpring,
                                           kNormalTiltDamping); // MA 0x00218080
    (void)engine::MoePhysics::dampedSpring(dRoll, rate88, kNormalTiltSpring,
                                           kNormalTiltDamping); // MA 0x00218080
    m_body->state().pitchRate = rate80;
    m_body->state().rollRate = rate88;
    m_body->state().setAngles(Vec3{ang.x, static_cast<float>(static_cast<X87>(dPitch) + pitchTarget),
                                   static_cast<float>(static_cast<X87>(dRoll) + rollTarget)});
}

// MA 0x000e8b90: not for MASky2; the position put on the terrain's height.
void MACorporal::snapToTerrain() {
    if (isExactly(classId("MASky2")))
        return;
    Vec3 p = position();
    p.y = static_cast<float>(MATerrain::getHeight(p)); // MA 0x000de590
    if (m_physicsInfo)
        m_physicsInfo->position = p;
    else if (m_body)
        m_body->state().position = p;
    if (m_node)
        m_node->setPosition(p);
}

// MA 0x000e92b0: the body steps (turning at 100%), the node follows; as the
// up vector's height falls under 20 degrees' worth the model fades out
// (alpha = up.y * 2.864789, in [0, 1]); below 0 it is removed.
void MACorporal::updateToppling(std::uint32_t dtMs) {
    if (m_body == nullptr) // OpenMA: no body before activation
        return;
    m_body->step(dtMs);
    m_body->setTurnPercent(0, 100, 0, true);
    m_node->setPosition(m_body->state().position);
    if (m_corporalFlags & cf::AlignToTerrain)
        alignToTerrain();
    const Vec3 a = m_body->state().angles();
    Transform rotation;
    rotation.setEuler(static_cast<float>(static_cast<X87>(a.x) * kDegToRad),
                      static_cast<float>(static_cast<X87>(a.y) * kDegToRad),
                      static_cast<float>(static_cast<X87>(a.z) * kDegToRad));
    m_node->setRotation(rotation);
    Vec3 dir, up;
    rotation.getDirectionUp(&dir, &up);
    if (!(up.y < kToppleEnd))
        return;
    engine::MaterialRenderState state = m_node->renderState();
    const X87 alpha = static_cast<X87>(up.y) * kToppleEndInverse;
    state.bits = ((state.bits & ~0x14u) | 0x8u) & ~0x400u;
    state.mask |= 0x102u;
    if (!(alpha < 0.0) && !(alpha > 1.0)) {
        state.mask |= 0x40u;
        state.alpha = static_cast<float>(alpha);
    }
    m_node->setRenderState(state);
    if (up.y < 0.0f)
        remove();
}

// MA 0x000e9430: the burning model's scale (render state, 1 when not set)
// shrinks by 0.075 a second; at or below 0 it fades (alpha down by 0.5 a
// second) and is removed when the alpha reaches 0.
void MACorporal::updateBurning() {
    engine::MaterialRenderState state = m_node->renderState();
    const X87 base = (state.mask & 0x80u) ? static_cast<X87>(state.scale) : 1.0f; // MA 0x002e8dc0
    const double frameDt = engine::gameTimer().frameDt();
    const float dt = static_cast<float>(frameDt);
    const X87 scale = base - frameDt * 0.075f; // MA 0x002eceb8
    if (!(scale < 0.0)) {
        state.mask |= 0x80u;
        state.scale = static_cast<float>(scale);
    }
    if (scale > 0.0f || scale != scale) {
        m_node->setRenderState(state);
        return;
    }
    const X87 alpha = static_cast<X87>(state.alpha) - static_cast<X87>(dt) * 0.5f;
    state.bits = ((state.bits & ~0x14u) | 0x8u) & ~0x400u;
    state.mask |= 0x102u;
    if (!(alpha < 0.0) && !(alpha > 1.0)) {
        state.mask |= 0x40u;
        state.alpha = static_cast<float>(alpha);
    }
    if (alpha <= 0.0f)
        remove();
    m_node->setRenderState(state);
}

// --- steering and the target point -----------------------------------------------------------

// MA 0x000e7c60
bool MACorporal::freezeSteer() {
    if (!m_node)
        return false;
    m_corporalFlags |= cf::SteerFrozen;
    if (!m_body)
        return false;
    m_body->setSteerToAngle(false);
    return true;
}

// MA 0x000e61e0
void MACorporal::toggleSteer() {
    if (!(m_corporalFlags & cf::SteerFrozen)) {
        m_corporalFlags |= cf::SteerFrozen;
        if (m_body)
            m_body->setSteerToAngle(false);
        return;
    }
    m_corporalFlags &= ~cf::SteerFrozen;
    if (m_body)
        m_body->setSteerToAngle(true);
}

// MA 0x000e6580
bool MACorporal::getTargetPoint(Vec3& out) {
    if (!m_node)
        return false;
    if (m_targetNode) {
        out = m_targetNode->worldPosition();
        return true;
    }
    out = m_node->worldSphere().center;
    return true;
}

// MA 0x000e82f0: thiscall in the original, `this` unused. The haveOne flag
// is passed down by value: a child's first sphere does not count for its
// later siblings.
bool MACorporal::accumulateBounds(engine::Sphere& out, SceneNode* node, bool haveOne) {
    bool found = false;
    if (!node)
        return false;
    const std::uint32_t f = node->flags();
    if (!(f & engine::node_flags::kCollidableChildren) || !(f & engine::node_flags::kHasBounds))
        return false;
    if ((f & engine::node_flags::kCollidable) && node->volume()) {
        if (haveOne) {
            out.merge(node->volume()->bounds());
        } else {
            out = node->volume()->bounds();
            haveOne = true;
        }
        found = true;
    }
    engine::ChildIterator it = 0;
    node->childBegin(it, 1);
    for (SceneNode* c = node->childNext(it, 1); c; c = node->childNext(it, 1))
        found = accumulateBounds(out, c, haveOne) || found;
    return found;
}

// MA 0x000e9290
bool MACorporal::modelBounds(engine::Sphere& out) {
    return accumulateBounds(out, m_node, false);
}

// --- weapons ---------------------------------------------------------------------------------

// MA 0x000e5920
void MACorporal::setWeaponBits(std::uint32_t bits, std::uint32_t mask, std::uint32_t value) {
    m_weaponBits = (~mask & m_weaponBits) | (bits & mask);
    m_weaponValue = value;
}

// MA 0x000e6110 (named MAEntity::SelectedGroupInRange)
bool MACorporal::groupInRange(std::int32_t group) {
    if (!m_weaponLoadout)
        return false;
    return loadoutOf(m_weaponLoadout)->groupMaxRange(group, false, false) > 0.0f; // MA 0x000c5810
}

// MA 0x000e6150
X87 MACorporal::selectedGroupValue() {
    if (!m_weaponLoadout)
        return 0.0;
    return loadoutOf(m_weaponLoadout)->groupFuseProgress(m_selectedWeaponGroup); // MA 0x000c5760
}

// MA 0x000e6180
std::int32_t MACorporal::countSelectedBarrels() {
    if (!m_weaponLoadout)
        return 0;
    return loadoutOf(m_weaponLoadout)
        ->countActiveBarrels(m_selectedWeaponGroup, false, false); // MA 0x000c58f0
}

// MA 0x000e61a0
X87 MACorporal::groupC56b0(std::int32_t group) {
    if (!m_weaponLoadout)
        return 0.0;
    return loadoutOf(m_weaponLoadout)->groupRefireProgress(group); // MA 0x000c56b0
}

// MA 0x000e61c0 (named MAEntity::ReleaseTriggers)
void MACorporal::releaseTriggers() {
    if (m_weaponLoadout)
        loadoutOf(m_weaponLoadout)->releaseTriggers(false); // MA 0x000c5f40
}

// MA 0x000e62a0
void MACorporal::resetWeapons() {
    if (!m_weaponLoadout)
        return;
    for (std::int32_t i = 0; i < 6; ++i)
        loadoutOf(m_weaponLoadout)->refillGroup(i); // MA 0x000c6370
}

// MA 0x000e62d0
void MACorporal::resetWeaponGroups() {
    if (!m_weaponLoadout)
        return;
    for (std::int32_t i = 0; i < 3; ++i)
        loadoutOf(m_weaponLoadout)->emptyGroup(i); // MA 0x000c6790
}

// MA 0x000e7a90
X87 MACorporal::selectedGroupC56b0() {
    if (!m_weaponLoadout)
        return 0.0;
    return loadoutOf(m_weaponLoadout)->groupRefireProgress(m_selectedWeaponGroup); // MA 0x000c56b0
}

// MA 0x000e7d80: a player's corporal tells the player.
void MACorporal::notifyWeaponGroupSelected() {
    if (!m_parent || !m_parent->isExactly(classId("MAPlayer")))
        return;
    const std::uint32_t info = m_weaponLoadout
                                   ? loadoutOf(m_weaponLoadout)->targetsMultiple(m_selectedWeaponGroup)
                                   : 0u; // MA 0x000c5240
    player_access::onWeaponGroupSelected(m_parent, m_selectedWeaponGroup, info);
}

// MA 0x000e90b0 (named MAEntity::SelectWeaponGroup): a group with range is
// selected (the triggers engaged, flag 2) and the player told.
bool MACorporal::selectWeaponGroup(std::int32_t group) {
    if (!m_weaponLoadout || !(loadoutOf(m_weaponLoadout)->groupMaxRange(group, false, false) > 0.0f))
        return false;
    if (m_weaponLoadout)
        loadoutOf(m_weaponLoadout)->releaseTriggers(true); // MA 0x000c5f40
    m_selectedWeaponGroup = group;
    m_corporalFlags |= cf::WeaponGroupSelected;
    notifyWeaponGroupSelected();
    return true;
}

// MA 0x000e9120 (named MAEntity::CycleWeaponGroup): the next group with
// range in the order 0, 1, 2, 5.
void MACorporal::cycleWeaponGroup() {
    if (!m_weaponLoadout)
        return;
    const std::int32_t start = m_selectedWeaponGroup;
    std::int32_t g = start;
    do {
        ++g;
        if (g < 6) {
            if (g > 2)
                g = 5;
        } else {
            g = 0;
        }
        if (m_weaponLoadout && loadoutOf(m_weaponLoadout)->groupMaxRange(g, false, false) > 0.0f) {
            if (m_weaponLoadout)
                loadoutOf(m_weaponLoadout)->releaseTriggers(true);
            m_selectedWeaponGroup = g;
            m_corporalFlags |= cf::WeaponGroupSelected;
            notifyWeaponGroupSelected();
            return;
        }
    } while (g != start);
}

// MA 0x000e9200 (named MAEntity::TriggerDefensive)
void MACorporal::triggerDefensive(const void* input, PlayerTargeting* hud) {
    setWeaponTrigger(input, hud, 4, 0);
}

// MA 0x000e9220 (named MAEntity::TriggerSelected)
void MACorporal::triggerSelected(const void* input, PlayerTargeting* hud) {
    setWeaponTrigger(input, hud, m_selectedWeaponGroup, (m_weaponBits >> 1) & 1u);
    m_weaponBits &= ~2u;
}

// MA 0x000e9260
void MACorporal::selectWeaponGroupFor(std::int32_t group) {
    if (!m_weaponLoadout)
        return;
    loadoutOf(m_weaponLoadout)->upgradeGroup(group); // MA 0x000c67b0
    selectWeaponGroup(group);
}

// MA 0x000e96d0: each of groups 0-2 below `count` (MA 0x000c5050) is
// topped up one at a time (MA 0x000c67b0), selecting it when it has range.
void MACorporal::refillWeaponGroups(std::uint32_t count) {
    for (std::int32_t g = 0; g < 3; ++g) {
        if (!m_weaponLoadout)
            continue;
        const auto have = static_cast<std::uint32_t>(loadoutOf(m_weaponLoadout)->level(g)); // MA 0x000c5050
        if (have >= count)
            continue;
        std::uint32_t missing = count - have;
        do {
            if (m_weaponLoadout) {
                loadoutOf(m_weaponLoadout)->upgradeGroup(g); // MA 0x000c67b0
                if (m_weaponLoadout && loadoutOf(m_weaponLoadout)->groupMaxRange(g, false, false) > 0.0f) {
                    if (m_weaponLoadout)
                        loadoutOf(m_weaponLoadout)->releaseTriggers(true);
                    m_selectedWeaponGroup = g;
                    m_corporalFlags |= cf::WeaponGroupSelected;
                    notifyWeaponGroupSelected();
                }
            }
            --missing;
        } while (missing != 0);
    }
}

// MA 0x000e7ab0 (named MAEntity::SetWeaponTrigger): the loadout's firing mode
// for the input (2 for a mech that is down), the trigger value inverted when
// not 0. With an aim object (the HUD, local/re/maps/camera.md 10.4) the
// sticky lock follows the trigger and the loadout fires at the HUD's target
// list (reported in a network game unless flag 0x10000); without one the
// class effects follow the trigger.
void MACorporal::setWeaponTrigger(const void* input, PlayerTargeting* hud, std::int32_t group,
                                  std::uint32_t arg) {
    if (!m_weaponLoadout)
        return;
    MAWeaponLoadout* loadout = loadoutOf(m_weaponLoadout);
    // MA 0x000c64e0. OpenMA: no input event answers "held" (the original
    // reads it unchecked).
    std::uint32_t mode =
        input != nullptr ? loadout->triggerMode(*static_cast<const InputEvent*>(input), group, arg != 0) : 1u;
    if (isExactly(classId("MAMech")) && static_cast<MAMech*>(this)->isDown())
        mode = 2;
    // The trigger value is the float at +4 of the input.
    float value = 0;
    if (input)
        std::memcpy(&value, static_cast<const std::byte*>(input) + 4, sizeof value);
    float inverse = value;
    if (!(value == 0.0f)) // NaN divides too
        inverse = static_cast<float>(1.0f / static_cast<X87>(value));
    if (!hud) {
        loadout->setClassEffects(group, mode, !(inverse == 0.0f), 1.0f); // MA 0x000c66a0
        return;
    }
    const bool pressed = !(value == 0.0f);
    if (hud->isStickyLock()) { // slot 12 (+0x30) MA 0x001852d0
        if (!pressed)
            hud->endStickyLock(); // slot 11 (+0x2c) MA 0x001852c0
    } else if (pressed) {
        hud->beginStickyLock(); // slot 10 (+0x28) MA 0x001852b0
    }
    std::uint32_t netMode = 0;
    float netValue = 0.0f;
    if (GameOptions::get().isMultiplayer() && !(m_flags & 0x10000u)) {
        netMode = loadout->groupMaxCharge(group);    // MA 0x000c5dd0
        netValue = loadout->groupMaxFuseTime(group); // MA 0x000c5e80
    }
    // The target list (slot 13) is fetched after the other arguments, as
    // the original evaluates them, and again for the report.
    TargetList* targets = hud->targetList();                       // slot 13 (+0x34) MA 0x00199320
    if (loadout->fireSalvo(targets, group, mode, inverse, true) && // MA 0x000c6810
        GameOptions::get().isMultiplayer() && !(m_flags & 0x10000u)) {
        World::get().netSendWeaponTrigger(this, hud->targetList(), group, netMode, netValue);
    }
}

MACorporal* asCorporal(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MACorporal")) ? static_cast<MACorporal*>(entity) : nullptr;
}

} // namespace ma::game
