// MABarrel's firing: the trigger, the refire time, charge and fuse, the
// effects and the fire sound, the heat, the projectile it spawns and the burst
// (local/re/maps/mech.md 7.3-7.4). Unit G08.

#include "core/Transform.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/audio/ChatterBox.h"
#include "game/entity/MACorporal.h"
#include "game/fx/MAEffect.h"
#include "game/hud/MAPlayerHUD.h"
#include "game/mech/MAMech.h"
#include "game/player/GameOptions.h"
#include "game/player/InputEvent.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAProjectile.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/world/GameClassIds.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "input/InputLayer.h"

#include <array>

namespace ma::game {

using engine::MoeEntity;
using engine::SceneNode;

namespace {

// MA 0x002f5c84: percent to fraction.
constexpr float kPercent = 0.01f;
// MA 0x002e9b94: milliseconds to seconds.
constexpr float kMsToSeconds = 0.001f;
// MA 0x002e95d0: the charge's ceiling (percent).
constexpr float kFullCharge = 100.0f;
// MA 0x002e9e64: the charge rumble's scale.
constexpr float kHalf = 0.5f;
// MA 0x002ea128: degrees to radians.
constexpr float kDegToRad = 0.017453292f;
// MA 0x002f6cc0: radians to degrees.
constexpr float kRadToDeg = 57.295776f;
// MA 0x0034c5b8 (a float in .data, never written): the arc walk's step, in
// units of the maximum arc.
constexpr float kArcStep = 1.0f;
// MA 0x0034c5a0 (a byte in .data, never written): SpawnProjectile's
// scene-node argument to World::SpawnTemplate.
constexpr bool kProjectileSceneNodes = true;
// MA 0x0034c5a4 (a float in .data, never written): the smallest building hole
// a barrel whose ProjectileBuildingHoleSize is at least this size makes.
constexpr float kMinHoleSize = 2.0f;
// MA 0x0034c560 (a float in .data, never written): what a mech's +0x1c4
// becomes at each shot.
constexpr float kMechShotValue = 0.7f;
// MA 0x0034c5a8-0x0034c5b4 (floats in .data, never written): the fire
// sound's volume for 1-4 barrels sharing it.
constexpr std::array<float, 4> kSoundVolumes = {0.66f, 0.77f, 0.88f, 1.0f};
// MA 0x00388b70, 0x00388b71, 0x00388b72 (bytes in .bss that nothing writes,
// so always 0): the fire effect and the charge effect suppressed, the fire
// sound played for a burst's follow-up shots too.
constexpr bool kNoFireEffects = false;
constexpr bool kNoChargeEffects = false;
constexpr bool kBurstFireSounds = false;
// The weapon groups' fire class 3 (defensive systems, jump jets) and the
// rumble of the charge (MA 0x0010a490): a sustained effect of 5000 ms.
constexpr std::int32_t kDefensiveClass = 3;
constexpr std::uint32_t kChargeRumbleMs = 5000;
constexpr float kChargeRumble = 5.0f;
constexpr float kChargeRumbleMin = 0.01f;
constexpr float kDefensiveRumble = 0.35f;
// The entity flag of a network player's copy (the remote side's barrels).
constexpr std::uint32_t kRemoteFlag = 0x10000;

// 0x00388b38: the charge per player (MA 0x00109ab0 writes it, 0x00109b00
// reads it, 0x00109b30 clears it).
std::array<std::uint32_t, MABarrel::kChargeSlots> s_playerCharge{};

std::int32_t playerCount() {
    return static_cast<std::int32_t>(PlayerList::players().size());
}

// Rumble::Modify(slot, 0, 0, 0, 0): the sustained charge rumble ended.
void stopRumble(std::int32_t& slot) {
    if (slot == -1)
        return;
    if (input::InputLayer* input = World::inputLayer()) // OpenMA: no input layer in tests
        input->rumble().modify(slot, input::Rumble::kLeft, 0.0f, 0);
    slot = -1;
}

engine::MoePhysicsBody* bodyOf(MoeEntity* entity) {
    MACorporal* corporal = asCorporal(entity);
    return corporal != nullptr ? corporal->physicsBody() : nullptr;
}

float toDegrees(float radians) {
    return static_cast<float>(static_cast<X87>(radians) * kRadToDeg);
}

} // namespace

MoeEntity* MABarrel::findOwner() const {
    return m_library != nullptr ? m_library->findByUid(m_ownerUid, true) : nullptr;
}

// MA 0x001091f0
std::int32_t MABarrel::fireClassToHeatSlot(std::int32_t fireClass) {
    switch (fireClass) {
    case 0:
        return 3;
    case 1:
        return 4;
    case 2:
        return 5;
    case 3:
        return 6;
    default:
        return 0;
    }
}

// MA 0x00109240
void MABarrel::stopChargeRumble() {
    stopRumble(m_rumbleSlot);
}

// MA 0x00109270
X87 MABarrel::fuseProgress() const {
    if (m_fusedAmmo && 0.0f < m_fuseMaxTime)
        return static_cast<X87>(m_fuseTime) / m_fuseMaxTime;
    return 0.0;
}

// MA 0x001092b0: five or more barrels count as four; none clears the sound.
void MABarrel::setSoundVolume(std::int32_t count) {
    if (count >= 5) {
        count = 4;
    } else if (count < 1) {
        count = 0;
        m_playsSound = false;
    }
    if (count >= 1)
        m_soundVolume = kSoundVolumes[static_cast<std::size_t>(count - 1)];
}

// MA 0x00109330
std::uint32_t MABarrel::fireEffectTemplate() const {
    if (!m_chargeable) {
        if (m_fusedAmmo) {
            const float fuse = m_burstActive ? m_burstFuseTime : m_fuseTime;
            if (fuse < m_fuseMinTime)
                return m_fizzleEffect;
        }
    } else {
        if (m_chargePercent < 50 && m_fizzleEffect != 0)
            return m_fizzleEffect;
        if (m_chargePercent < 75 && m_partialChargeFire != 0)
            return m_partialChargeFire;
    }
    return m_fireEffect;
}

// MA 0x001093a0
void MABarrel::applyHeat(float scale) {
    MoeEntity* owner = findOwner();
    if (owner == nullptr || !m_ownerIsMech)
        return;
    if (scale == -1.0f) { // MA 0x002e8dc4
        static_cast<MAMech*>(owner)->setHeat(
            static_cast<float>(static_cast<X87>(static_cast<const MAMech*>(owner)->heat()) + m_heatUnits));
        return;
    }
    const X87 heat = ((static_cast<X87>(m_chargeHeatRate) * m_heatUnits) * kPercent) * scale;
    static_cast<MAMech*>(owner)->setHeat(
        static_cast<float>(heat + static_cast<const MAMech*>(owner)->heat()));
}

// MA 0x00109430
bool MABarrel::isMissileClass() const {
    return m_barrelClassName == 1 || m_barrelClassName == 3;
}

// MA 0x00109450
std::uint32_t MABarrel::triggerMode(const InputEvent& input, bool forcePress) const {
    if (input.value != 0.0f && input.previousValue == 0.0f)
        return barrel_trigger::Pressed;
    if (input.value != 0.0f) {
        if (forcePress)
            return barrel_trigger::Pressed;
        if ((m_chargeable || m_fusedAmmo) && !m_triggerHeld)
            return barrel_trigger::Pressed;
    }
    if (input.value == 0.0f && input.previousValue != 0.0f)
        return barrel_trigger::Released;
    if (input.value == 0.0f && m_triggerHeld)
        return barrel_trigger::Released;
    return barrel_trigger::Held;
}

// MA 0x00109ab0: the first MAPlayer at or above the entity (an index outside
// the table is ignored, OpenMA: the original writes past it).
void MABarrel::storeCharge(MoeEntity* entity) const {
    for (MoeEntity* e = entity; e != nullptr; e = e->parent()) {
        if (!e->isKindOf(class_ids::MAPlayer()))
            continue;
        const std::int32_t index = player_access::index(e);
        if (index >= 0 && index < kChargeSlots)
            s_playerCharge[static_cast<std::size_t>(index)] = m_chargePercent;
        return;
    }
}

// MA 0x00109b00
std::uint32_t MABarrel::playerCharge(std::int32_t index) {
    if (index < 0 || index >= playerCount() || index >= kChargeSlots)
        return 0;
    return s_playerCharge[static_cast<std::size_t>(index)];
}

// MA 0x00109b30
void MABarrel::clearPlayerCharge(std::int32_t index) {
    if (index > -1 && index < playerCount() && index < kChargeSlots)
        s_playerCharge[static_cast<std::size_t>(index)] = 0;
}

void MABarrel::resetPlayerCharges() {
    s_playerCharge.fill(0);
}

// MA 0x00109b60: the charge back to 0 (and the player's slot with it), the
// charge's latch, the fuse time and the rumble.
void MABarrel::resetCharge() {
    m_chargePercent = 0;
    storeCharge(m_parent);
    m_chargeStarted = false;
    m_fuseTime = 0.0f;
    stopRumble(m_rumbleSlot);
}

// MA 0x00109bb0
void MABarrel::clearBurst() {
    m_burstAimLocal = Vec3{};
    m_burstOffset = Vec3{};
    m_burstRemaining = 0;
    m_burstProjectile = 0;
    m_burstTargetUid = 0;
    m_burstFuseTime = 0.0f;
    m_burstCharge = 0;
    m_burstLocked = false;
    m_burstTriggerToggle = false;
    m_burstTriggerHeld = false;
    m_burstActive = false;
    m_releasedAfterHold = false;
}

// MA 0x00109c30: true unless the owner mech's player executes and is not
// local.
bool MABarrel::ownerPlayerIsLocal() const {
    MoeEntity* owner = findOwner();
    if (owner != nullptr && m_ownerIsMech && owner->parent() != nullptr) {
        MoeEntity* player = owner->parent();
        if (player->isKindOf(class_ids::MAPlayer()) && player->hasFlag(engine::moe_flag::ExecuteEnabled))
            return player_access::isLocal(player); // +0xc2
    }
    return true;
}

// MA 0x00109c90
MoeEntity* MABarrel::ownerPlayer() const {
    MoeEntity* owner = findOwner();
    if (owner != nullptr && m_ownerIsMech && owner->parent() != nullptr) {
        MoeEntity* player = owner->parent();
        if (player->isKindOf(class_ids::MAPlayer()) && player->hasFlag(engine::moe_flag::ExecuteEnabled))
            return player;
    }
    return nullptr;
}

// MA 0x00109ce0
std::int32_t MABarrel::ownerPlayerPort() const {
    MoeEntity* owner = findOwner();
    if (owner != nullptr && m_ownerIsMech && owner->parent() != nullptr) {
        MoeEntity* player = owner->parent();
        if (player->isKindOf(class_ids::MAPlayer()) && player->hasFlag(engine::moe_flag::ExecuteEnabled))
            return player_access::port(player); // MA 0x000d2390
    }
    return -1;
}

// MA 0x00109d40
X87 MABarrel::refireProgress() const {
    if (m_burstRemaining != 0)
        return 0.0;
    if (m_fireRate != 0) {
        const std::uint32_t elapsed = engine::gameTimer().gameTimeMs() - m_lastFireMs;
        if (elapsed <= m_fireRate)
            return static_cast<X87>(elapsed) / static_cast<X87>(m_fireRate);
    }
    return 1.0;
}

// MA 0x00109da0: the arc for the heat, (min + (max - min) * heat) degrees,
// a random angle within it, kept within one maximum arc of the previous one.
X87 MABarrel::randomizeInaccuracyArc(float previous, float heatFraction) {
    GameRandom& random = GameRandom::get(); // MA 0x000c74a0
    const float arc = static_cast<float>(
        ((static_cast<X87>(m_maxInaccuracyArc) - m_minInaccuracyArc) * heatFraction + m_minInaccuracyArc) *
        kDegToRad);
    const X87 angle = random.randFloatRange(-arc, arc); // MA 0x001f7110
    const X87 step = static_cast<X87>(kArcStep) * m_maxInaccuracyArc;
    const float low = static_cast<float>(static_cast<X87>(previous) - step);
    const X87 raised = angle > low ? angle : static_cast<X87>(low); // NaN takes the bound
    const float high = static_cast<float>(static_cast<X87>(previous) + step);
    if (!(raised < high))
        return high;
    return angle > low ? angle : static_cast<X87>(low);
}

// MA 0x00109e40: ammunition left, not damaged, not overheated (a mech's);
// a network player's copy, or a barrel of one, always has ammunition.
bool MABarrel::hasAmmo(bool overheated) const {
    MoeEntity* owner = findOwner();
    if (owner == nullptr)
        return false;
    if (!(m_flags & kRemoteFlag) && !(owner->flags() & kRemoteFlag)) {
        if (m_ownerIsMech && overheated)
            return false;
        if (m_damaged)
            return false;
        if (m_maxAmmo != 0 && m_curAmmo < 1)
            return false;
    }
    return true;
}

// MA 0x00109ea0: the charge effects (MAEffect children of kind 1) deleted.
void MABarrel::removeChargeEffects() {
    for (MoeEntity* c = m_child; c != nullptr; c = c->sibling()) {
        if (c->isKindOf(class_ids::MAEffect()) && asEffect(c)->barrelKind() == barrel_effect::Charge)
            c->setPendingDelete(true);
    }
}

namespace {

// The effect a barrel spawns (MA 0x00109ee0, 0x00109fd0): not collidable, its
// node under the barrel node, the entity under the barrel, the corporal flag
// 0x1000 cleared, tagged with `kind`. OpenMA: a stand-in for an effect class
// not ported yet has no node.
void attachEffect(MoeEntity* effect, SceneNode* barrelNode, MoeEntity* barrel, std::int32_t kind) {
    (void)effect->isKindOf(class_ids::MAEffect()); // the original's cast check, its answer unused
    MACorporal* corporal = asCorporal(effect);
    SceneNode* node = corporal != nullptr ? corporal->sceneNode() : nullptr; // MACorporal +0xa8
    if (node != nullptr) {
        node->setCollidable(false, 1); // MA 0x0004c1c0
        if (barrelNode != nullptr)
            barrelNode->addChild(node); // slot 1
    }
    effect->attachTo(barrel, true); // MA 0x00070bc0
    if (corporal != nullptr)
        corporal->setCorporalFlags(corporal->corporalFlags() & ~corporal_flag::StaticModel);
    asEffect(effect)->setBarrelKind(kind);
}

} // namespace

// MA 0x00109ee0: without a charge effect nothing; ending, the first charge
// effect child is deleted; starting, one is spawned (scene nodes, loadouts,
// activated) unless there is one.
bool MABarrel::playChargeEffect(SceneNode* node, bool on) {
    if (m_chargeEffect == 0)
        return true;
    bool found = false;
    for (MoeEntity* c = m_child; c != nullptr; c = c->sibling()) {
        if (c->isKindOf(class_ids::MAEffect()) && asEffect(c)->barrelKind() == barrel_effect::Charge) {
            if (!on) {
                c->setPendingDelete(true);
                return true;
            }
            found = true;
        }
    }
    if (!on || found)
        return true;
    MoeEntity* effect =
        World::get().spawnTemplate(m_library, m_chargeEffect, true, true, true); // MA 0x000cb450
    if (effect == nullptr)
        return false;
    attachEffect(effect, node, this, barrel_effect::Charge);
    return true;
}

// MA 0x00109fd0: the fire effect children (kind 2) are deleted when the
// barrel resets its effect, otherwise one present stops a new one; then the
// effect for the charge or fuse (MA 0x00109330) is spawned. Answers whether
// one was spawned (true too without a fire effect).
bool MABarrel::playFireEffect(SceneNode* node) {
    if (m_fireEffect == 0)
        return true;
    bool found = false;
    for (MoeEntity* c = m_child; c != nullptr; c = c->sibling()) {
        if (c->isKindOf(class_ids::MAEffect()) && asEffect(c)->barrelKind() == barrel_effect::Fire) {
            if (m_resetFireEffect)
                c->setPendingDelete(true);
            else
                found = true;
        }
    }
    if (found)
        return false;
    World& world = World::get(); // MA 0x000cb000
    const std::uint32_t effectTemplate = fireEffectTemplate();
    if (effectTemplate == 0)
        return false;
    MoeEntity* effect = world.spawnTemplate(m_library, effectTemplate, true, true, true);
    if (effect == nullptr)
        return false;
    attachEffect(effect, node, this, barrel_effect::Fire);
    return true;
}

// MA 0x0010a0c0
Vec3 MABarrel::placeProjectile(const Vec3& position, Transform& orientation, MoeEntity* projectile) {
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    orientation.getEuler(&yaw, &pitch, &roll);               // MA 0x001f5750
    if (engine::MoePhysicsBody* body = bodyOf(projectile)) { // OpenMA: a stand-in has no body
        engine::MoeMotionState& state = body->state();       // +0x48
        state.position = position;
        state.heading = toDegrees(yaw);
        state.pitch = toDegrees(pitch);
        state.roll = toDegrees(roll);
    }
    return position;
}

// MA 0x0010a150
void MABarrel::aimProjectile(MoeEntity* projectile, const Vec3& direction) {
    engine::MoePhysicsBody* body = bodyOf(projectile);
    Transform t;
    t.setDirectionUp(direction, Vec3{0.0f, 1.0f, 0.0f}); // MA 0x001f56e0
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    t.getEuler(&yaw, &pitch, &roll);
    if (body != nullptr) { // OpenMA: a stand-in has no body
        body->state().heading = toDegrees(yaw);
        body->state().pitch = toDegrees(pitch);
        body->state().roll = toDegrees(roll);
    }
}

// MA 0x0010a330
bool MABarrel::canFire(bool checkReady, bool ignoreHeat) const {
    if (m_damaged)
        return false;
    if (m_maxAmmo != 0 && m_curAmmo < 1)
        return false;
    if (!checkReady)
        return true;
    if (m_ownerIsMech && !ignoreHeat) {
        if (MoeEntity* owner = findOwner()) {
            const float heat = static_cast<const MAMech*>(owner)->heat();
            const float maximum = static_cast<const MAMech*>(owner)->heatMax();
            if (maximum < heat || maximum == heat)
                return false;
        }
    }
    if (!m_chargeable && !m_fusedAmmo)
        return engine::gameTimer().gameTimeMs() - m_lastFireMs > m_fireRate;
    return true;
}

// MA 0x0010a3e0
void MABarrel::setPlayerChargeEffects(std::int32_t index, bool on) {
    if (index < 0 || index >= playerCount())
        return;
    MoeEntity* player = PlayerList::getPlayer(index, nullptr); // MA 0x000d2770
    if (player == nullptr)
        return;
    MACorporal* vehicle = asCorporal(player_access::vehicle(player)); // MA 0x000d2880
    if (vehicle == nullptr || vehicle->weaponLoadout() == nullptr)
        return;
    MAWeaponLoadout* loadout = asWeaponLoadout(vehicle->weaponLoadout());
    if (loadout == nullptr)
        return;
    for (MoeEntity* group = loadout->firstGroup(); group != nullptr;
         group = MAWeaponLoadout::nextGroup(group)) {
        MABarrel* barrel = asBarrel(asWpnGrp(group)->barrel()); // MA 0x00113630
        if (asWpnGrp(group)->fireClass() != kDefensiveClass && barrel != nullptr && barrel->m_chargeable) {
            SceneNode* node = asWpnGrp(group)->updateBayNode(); // MA 0x00113770
            barrel->playChargeEffect(node, node != nullptr && on);
        }
    }
}

namespace {

// The charge rumble's strength and motor (MA 0x0010a490, 0x0010a5e0): 5 by
// default, half the fuse's progress, half the charge's fraction; a mech's
// defensive class (3) rumbles 0.35 on the left motor.
struct ChargeRumble {
    float strength = kChargeRumble;
    int motor = input::Rumble::kRight;
};

} // namespace

// MA 0x0010a490: a mech's sounding barrel on a local player's pad, without a
// rumble yet, when the vibration is on (asked of the barrel's parent).
void MABarrel::startChargeRumble() {
    if (!m_ownerIsMech || !m_playsSound)
        return;
    const std::int32_t port = ownerPlayerPort();
    if (port <= -1 || !ownerPlayerIsLocal() || m_rumbleSlot != -1 || m_parent == nullptr)
        return;
    if (!MAMech::isVibrationEnabledFor(m_parent))
        return;
    ChargeRumble r;
    if (m_fusedAmmo)
        r.strength = static_cast<float>((static_cast<X87>(m_fuseTime) / m_fuseMaxTime) * kHalf);
    if (m_chargeable)
        r.strength = static_cast<float>((static_cast<X87>(m_chargePercent) * kPercent) * kHalf);
    if (r.strength == 0.0f)
        r.strength = kChargeRumbleMin;
    std::int32_t fireClass = kDefensiveClass;
    if (m_parent != nullptr && m_parent->isExactly(class_ids::MAWpnGrp()))
        fireClass = asWpnGrp(m_parent)->fireClass();
    if (m_ownerIsMech && fireClass == kDefensiveClass) {
        r.strength = kDefensiveRumble;
        r.motor = input::Rumble::kLeft;
    }
    // MA 0x0001c7e0 Rumble::Start(port, motor, strength, 10, 5000, sustained)
    if (input::InputLayer* input = World::inputLayer()) // OpenMA: no input layer in tests
        m_rumbleSlot = input->rumble().start(port, r.motor, r.strength, kChargeRumbleMs, true,
                                             engine::gameTimer().gameTimeMs());
}

// MA 0x0010a5e0: the running rumble follows the charge (no floor at 0).
void MABarrel::updateChargeRumble() {
    if (!m_ownerIsMech || !m_playsSound)
        return;
    if (ownerPlayerPort() <= -1 || !ownerPlayerIsLocal() || m_rumbleSlot == -1 || m_parent == nullptr)
        return;
    if (!MAMech::isVibrationEnabledFor(m_parent))
        return;
    ChargeRumble r;
    if (m_fusedAmmo)
        r.strength = static_cast<float>((static_cast<X87>(m_fuseTime) / m_fuseMaxTime) * kHalf);
    if (m_chargeable)
        r.strength = static_cast<float>((static_cast<X87>(m_chargePercent) * kPercent) * kHalf);
    std::int32_t fireClass = kDefensiveClass;
    if (m_parent != nullptr && m_parent->isExactly(class_ids::MAWpnGrp()))
        fireClass = asWpnGrp(m_parent)->fireClass();
    if (m_ownerIsMech && fireClass == kDefensiveClass) {
        r.strength = kDefensiveRumble;
        r.motor = input::Rumble::kLeft;
    }
    // MA 0x0001c720 Rumble::Modify(slot, motor, strength, 10, 5000)
    if (input::InputLayer* input = World::inputLayer())
        input->rumble().modify(m_rumbleSlot, r.motor, r.strength, kChargeRumbleMs);
}

// MA 0x0010a710
void MABarrel::release(bool clearTrigger) {
    if (m_burstActive) {
        m_releasePending = true;
        m_releaseClearsTrigger = clearTrigger;
        return;
    }
    resetCharge();
    if (clearTrigger)
        m_triggerHeld = false;
    clearBurst();
    m_releasePending = false;
}

// MA 0x0010a760: with the trigger up, a remote call or a release does
// nothing (false), anything else resets the charge (true). With it held the
// charge or fuse runs from the first call's time: the fuse time grows at its
// rate up to the maximum, the charge at its rate (percent per second) up to
// 100 (truncated to an integer, and stored for the player's meter); the
// rumble follows, the charge heats the mech by the frame's share, and the
// charge effect plays.
bool MABarrel::updateChargeOrFuse(std::uint32_t trigger, std::uint32_t nowMs, SceneNode* node,
                                  MoeEntity* owner, bool remote) {
    if (!m_triggerHeld) {
        if (remote || trigger == barrel_trigger::Released)
            return false;
        resetCharge();
        return true;
    }
    if (!m_chargeStarted) {
        m_chargeStarted = true;
        m_chargeStartMs = nowMs;
        startChargeRumble(); // MA 0x0010a490 (its argument unused)
    }
    const X87 elapsed = static_cast<X87>(nowMs - m_chargeStartMs) * kMsToSeconds;
    if (m_fusedAmmo) {
        X87 fuse = elapsed * m_fuseRate;
        if (fuse > m_fuseMaxTime) // ordered: NaN keeps the product
            fuse = m_fuseMaxTime;
        m_fuseTime = static_cast<float>(fuse);
    }
    if (m_chargeable) {
        X87 charge = elapsed * static_cast<X87>(m_chargeRate);
        if (kFullCharge < charge)
            charge = kFullCharge;
        m_chargePercent = ftolU32(charge); // MA 0x001d0a50
        storeCharge(owner);                // MA 0x00109ab0
    }
    updateChargeRumble(); // MA 0x0010a5e0
    applyHeat(static_cast<float>(engine::gameTimer().frameDt()));
    if (!kNoChargeEffects)
        playChargeEffect(node, true); // MA 0x00109ee0
    return true;
}

// MA 0x0010a890
Mat44 MABarrel::ownerInverseMatrix() const {
    MoeEntity* owner = findOwner();
    if (owner != nullptr) { // OpenMA: the original reads the owner unchecked
        if (owner->isKindOf(class_ids::MAMech())) {
            if (SceneNode* torso = static_cast<const MAMech*>(owner)->torsoNode())
                return torso->inverseWorldMatrix(); // MA 0x0004c250
        }
        MACorporal* corporal = asCorporal(owner);
        if (corporal != nullptr && corporal->sceneNode() != nullptr)
            return corporal->sceneNode()->inverseWorldMatrix();
    }
    return Mat44::identity();
}

// MA 0x0010a910: a local player's HUD target, else the target's aim point
// (slot 36), else the burst's stored aim turned back into the world and
// placed at the node.
Vec3 MABarrel::burstAimPoint(MoeEntity* target, SceneNode* node) const {
    MoeEntity* owner = findOwner();
    if (owner != nullptr && owner->parent() != nullptr) {
        MoeEntity* player = owner->parent();
        if (player->isKindOf(class_ids::MAPlayer()) && player_access::isLocal(player)) {
            if (MAPlayerHUD* hud = player_access::hud(player)) {
                TargetRec rec;
                if (hud->primaryTarget(&rec)) // slot 16 (the record's point at +0x00)
                    return rec.point;
            }
        }
    }
    Vec3 p;
    if (MACorporal* corporal = asCorporal(target)) {
        if (corporal->getTargetPoint(p)) // slot 36
            return p;
    }
    p = m_burstAimLocal;
    Mat44 m = ownerInverseMatrix();
    m.transpose();         // MA 0x001f6520
    m.rotateInPlace(p);    // MA 0x001f6770
    if (node != nullptr) { // OpenMA: the original reads the node unchecked
        const Vec3 at = node->worldPosition();
        p = Vec3{static_cast<float>(static_cast<X87>(p.x) + at.x),
                 static_cast<float>(static_cast<X87>(p.y) + at.y),
                 static_cast<float>(static_cast<X87>(p.z) + at.z)};
    }
    return p;
}

// MA 0x0010aa50
Vec3 MABarrel::localAimOffset(const Vec3* point, SceneNode* node) const {
    Vec3 v;
    if (node == nullptr)
        return v;
    if (point != nullptr) {
        const Vec3 at = node->worldPosition();
        v = Vec3{static_cast<float>(static_cast<X87>(point->x) - at.x),
                 static_cast<float>(static_cast<X87>(point->y) - at.y),
                 static_cast<float>(static_cast<X87>(point->z) - at.z)};
    }
    const Mat44 m = ownerInverseMatrix();
    m.rotateInPlace(v);
    return v;
}

// MA 0x0010ab00 MABarrel::SpawnProjectile (local/re/maps/mech.md 7.3).
bool MABarrel::spawnProjectile(std::uint32_t projectileTemplate, const Vec3& muzzle, Transform& orientation,
                               SceneNode* node, const Vec3* aim, MoeEntity* target, const Vec3* offset,
                               bool locked, float speed) {
    World& world = World::get(); // MA 0x000cb000
    MoeEntity* projectile =
        world.spawnTemplate(m_library, projectileTemplate, kProjectileSceneNodes, false, true);
    if (projectile == nullptr)
        return false;
    (void)projectile->isKindOf(engine::classId("MAProjectile")); // the original's cast check, unused
    // OpenMA: a template of another class is left as spawned (the original
    // writes the projectile's fields into it regardless).
    MAProjectile* shot = asProjectile(projectile);
    if (shot == nullptr)
        return false;

    Vec3 origin = muzzle;
    Vec3 aimPoint = aim != nullptr ? *aim : Vec3{};
    if (m_ownerIsMech) {
        if (MoeEntity* owner = findOwner())
            static_cast<MAMover*>(owner)->setCloakAlpha(kMechShotValue);
    }
    // The point the shot goes to. OpenMA: zero where the original leaves it
    // uninitialised (no aim point and not a dropped projectile; the burst
    // reads it).
    Vec3 dest;
    if (shot->projectileType() == 2) {
        // Dropped from above: the target point (the aim, or the first
        // player's vehicle's position pushed forward by the inaccuracy
        // radius) scattered by the radius; the projectile starts above it at
        // the terrain height plus the drop height plus the muzzle's height.
        if (aim == nullptr) {
            engine::MoeEntityLibrary* library = projectile->library();
            MoeEntity* player = library->findByUid(PlayerList::playerUid(0), true); // MA 0x000d2740
            MAPlayer* asPlayer = asMAPlayer(player);
            MoeEntity* vehicle = asPlayer != nullptr ? library->findByUid(asPlayer->vehicleUid(), true)
                                                     : nullptr;   // MA 0x000d2840
            if (engine::MoePhysicsBody* body = bodyOf(vehicle)) { // OpenMA: the original reads them unchecked
                const float radius = m_inaccuracyRadius;
                dest = body->state().position;
                Vec3 forward;
                body->getForward(forward); // MA 0x002191e0
                const X87 fx = static_cast<X87>(radius) * forward.x;
                const X87 fy = static_cast<X87>(radius) * forward.y;
                const float fz = static_cast<float>(static_cast<X87>(radius) * forward.z);
                dest.x = static_cast<float>(fx + dest.x);
                dest.y = static_cast<float>(dest.y + fy);
                dest.z = static_cast<float>(static_cast<X87>(fz) + dest.z);
            }
        } else {
            dest = *aim;
        }
        GameRandom& random = GameRandom::get(); // MA 0x000c74a0
        const X87 rx = random.randFloatRange(-m_inaccuracyRadius, m_inaccuracyRadius);
        dest.x = static_cast<float>(rx + dest.x);
        origin.x = dest.x;
        const X87 rz = random.randFloatRange(-m_inaccuracyRadius, m_inaccuracyRadius);
        dest.z = static_cast<float>(rz + dest.z);
        origin.z = dest.z;
        const X87 ground = MATerrain::getHeightXZ(dest.x, dest.z); // MA 0x000de970
        origin.y = static_cast<float>((ground + m_dropHeight) + origin.y);
        placeProjectile(origin, orientation, projectile); // MA 0x0010a0c0
        aimProjectile(projectile, Vec3{});                // MA 0x0010a150
    } else {
        placeProjectile(origin, orientation, projectile);
        if (target != nullptr)
            shot->setTargetUid(target->uid());
        bool aimed = true;
        if (shot->seeker()) {
            // A seeker homes only on a locked target; a missile class fired
            // at a mech with +0x9a8 set goes for that entity instead.
            if (!locked) {
                shot->setSeeker(false);
            } else if (target != nullptr) {
                const std::uint32_t decoy = isMissileClass() && target->isExactly(class_ids::MAMech())
                                                ? static_cast<const MAMech*>(target)->antiMissileEffectUid()
                                                : 0u;
                if (decoy != 0) {
                    shot->setTargetUid(decoy);
                    if (aim == nullptr) {
                        aimed = false;
                    } else if (MoeEntity* other = m_library->findByUid(decoy, true)) {
                        if (MACorporal* c = asCorporal(other)) // OpenMA: the original reads it unchecked
                            aimPoint = c->position();          // MA 0x000e7700
                        target = other;
                    }
                }
                if (aimed && aim != nullptr) {
                    if (engine::MoePhysicsBody* body = bodyOf(target)) {
                        const Vec3& at = body->state().position; // +0x48
                        shot->setTargetOffset(Vec3{static_cast<float>(static_cast<X87>(aimPoint.x) - at.x),
                                                   static_cast<float>(static_cast<X87>(aimPoint.y) - at.y),
                                                   static_cast<float>(static_cast<X87>(aimPoint.z) - at.z)});
                    }
                }
            }
        }
        if (aimed && aim != nullptr) {
            dest = aimPoint;
            if (offset != nullptr)
                dest = Vec3{static_cast<float>(static_cast<X87>(aimPoint.x) + offset->x),
                            static_cast<float>(static_cast<X87>(aimPoint.y) + offset->y),
                            static_cast<float>(static_cast<X87>(aimPoint.z) + offset->z)};
            shot->setTargetPoint(dest);
            // The arc walk (hotter mechs miss more): the direction turned by
            // the yaw arc, then the pitch arc, and the turn's displacement
            // added to the aim point and to the destination.
            float heat = 0.0f;
            if (m_ownerIsMech) {
                if (MoeEntity* owner = findOwner())
                    heat = static_cast<float>(
                        static_cast<X87>(static_cast<const MAMech*>(owner)->heatPercent()) * kPercent);
            }
            const Vec3 d{static_cast<float>(static_cast<X87>(dest.x) - origin.x),
                         static_cast<float>(static_cast<X87>(dest.y) - origin.y),
                         static_cast<float>(static_cast<X87>(dest.z) - origin.z)};
            Vec3 dir = d;
            const float yaw = static_cast<float>(randomizeInaccuracyArc(m_yawArc, heat));
            dir = rotateY(dir, yaw); // MA 0x00037d00
            m_yawArc = yaw;
            const float pitch = static_cast<float>(randomizeInaccuracyArc(m_pitchArc, heat));
            engine::vec3RotateX(dir, pitch, dir); // MA 0x00037cb0
            m_pitchArc = pitch;
            const X87 ex = static_cast<X87>(dir.x) - d.x;
            const X87 ey = static_cast<X87>(dir.y) - d.y;
            const float ez = static_cast<float>(static_cast<X87>(dir.z) - d.z);
            aimPoint.x = static_cast<float>(ex + aimPoint.x);
            aimPoint.y = static_cast<float>(aimPoint.y + ey);
            aimPoint.z = static_cast<float>(static_cast<X87>(ez) + aimPoint.z);
            dest.x = static_cast<float>(ex + dest.x);
            dest.y = static_cast<float>(ey + dest.y);
            dest.z = static_cast<float>(static_cast<X87>(ez) + dest.z);
            aimProjectile(projectile, Vec3{static_cast<float>(static_cast<X87>(dest.x) - origin.x),
                                           static_cast<float>(static_cast<X87>(dest.y) - origin.y),
                                           static_cast<float>(static_cast<X87>(dest.z) - origin.z)});
        }
        if (shot->swarmer()) {
            if (aim != nullptr) {
                shot->startSpread(dest);
            } else {
                // The point at the barrel's range straight out of the muzzle.
                Vec3 forward{0.0f, 0.0f, 1.0f};
                orientation.matrix().rotateInPlace(forward); // MA 0x001f55e0, 0x001f6770
                Ray ray;
                ray.set(origin, forward);                // MA 0x001f7d20
                shot->startSpread(ray.pointAt(m_range)); // MA 0x001f7d50
            }
        }
    }

    if (m_antiMissile)
        shot->initAntiMissile();
    MoeEntity* owner = findOwner();
    if (owner == nullptr)
        return false;

    // The damage: a charge scales the damage (at least the minimum), the
    // splash radius (not below 0) and the hole by its percentage.
    std::uint32_t damage = m_damage;
    float splash = m_splashRadius;
    float hole = m_holeSize;
    if (m_chargeable) {
        const std::uint32_t charge = m_burstRemaining != 0 ? m_burstCharge : m_chargePercent;
        const std::uint32_t scaled = (m_damage * charge) / 100u;
        damage = m_minChargeDamage > scaled ? m_minChargeDamage : scaled;
        const X87 fraction = static_cast<X87>(charge);
        const X87 s = (fraction * m_splashRadius) * kPercent;
        splash = s < 0.0 ? 0.0f : static_cast<float>(s);
        hole = static_cast<float>((fraction * m_holeSize) * kPercent);
    }
    if (m_holeSize >= kMinHoleSize && hole < kMinHoleSize)
        hole = kMinHoleSize;

    shot->setShooterUid(owner->uid());
    if (MoeEntity* terrain = MATerrain::instance()) // OpenMA: a level may have none
        projectile->attachTo(terrain, false);
    shot->setBarrel(this);
    shot->setStartPosition(origin);
    shot->setDamage(damage);                 // +0x218
    shot->blast().setRadius(splash);         // +0x1ec
    shot->blast().setAmount(m_splashDamage); // +0x1f0
    shot->setBuildingHoleRadius(hole);       // +0x204
    shot->setFuse(m_fusedAmmo, static_cast<float>(engine::gameTimer().gameTime() + m_fuseTime),
                  m_fusedDirectDamage);

    // The projectile's body: its speed is the shooter body's Max Speed; its
    // free velocity is the shooter's velocity (or `speed` along its forward)
    // projected on the shot's direction turned a quarter about Y.
    engine::MoePhysicsBody* shooterBody = bodyOf(owner);
    engine::MoePhysicsBody* body = bodyOf(projectile);
    if (shooterBody != nullptr && body != nullptr)       // OpenMA: a stand-in has no body
        body->state().setSpeed(shooterBody->maxSpeed()); // MA 0x0021b0c0
    if (owner->parent() != nullptr && owner->parent()->isExactly(class_ids::MAPlayer())) {
        shot->setOwnerIsPlayer(true);                                // +0x254
        shot->setPlayerIndex(player_access::index(owner->parent())); // +0x258
    }
    if (body != nullptr && shooterBody != nullptr) {
        Vec3 dir;
        body->getForward(dir);
        if (aim != nullptr) {
            dir = Vec3{static_cast<float>(static_cast<X87>(aimPoint.x) - origin.x),
                       static_cast<float>(static_cast<X87>(aimPoint.y) - origin.y),
                       static_cast<float>(static_cast<X87>(aimPoint.z) - origin.z)};
            (void)dir.normalize(); // MA 0x00037c50
        }
        const float side = -dir.z;
        dir.z = dir.x;
        dir.x = side;
        Vec3 v;
        if (speed == 0.0f) {
            v = shooterBody->state().velocity; // +0x54
        } else {
            Vec3 forward;
            shooterBody->getForward(forward);
            v = Vec3{static_cast<float>(static_cast<X87>(speed) * forward.x),
                     static_cast<float>(static_cast<X87>(speed) * forward.y),
                     static_cast<float>(static_cast<X87>(speed) * forward.z)};
        }
        const X87 dot =
            (static_cast<X87>(v.z) * dir.z + static_cast<X87>(v.x) * dir.x) + static_cast<X87>(dir.y) * v.y;
        body->freeState().velocity = Vec3{static_cast<float>(dir.x * dot), static_cast<float>(dir.y * dot),
                                          static_cast<float>(dot * dir.z)}; // +0x1ac
    }

    // A burst weapon's first shot arms the burst with this shot's aim.
    if (m_burstShots > 1 && m_burstRemaining == 0) {
        m_burstRemaining = m_burstShots;
        m_burstProjectile = projectileTemplate;
        m_burstAimLocal = localAimOffset(&dest, node); // MA 0x0010aa50
        m_burstTargetUid = target != nullptr ? target->uid() : 0u;
        m_burstOffset = offset != nullptr ? *offset : Vec3{};
        m_burstFuseTime = m_fuseTime;
        m_burstLocked = locked;
        m_burstCharge = m_chargePercent;
        m_burstTriggerToggle = false;
        if (m_burstShots == m_burstRemaining)
            m_burstTriggerHeld = m_triggerHeld;
        m_burstSpeed = speed;
        m_burstActive = true;
    }
    if (m_burstRemaining != 0)
        --m_burstRemaining;
    if (m_burstRemaining == 0)
        resetCharge(); // MA 0x00109b60
    return true;
}

// MA 0x0010b510 MABarrel::Fire (local/re/maps/mech.md 7.3).
bool MABarrel::fire(std::uint32_t projectileTemplate, SceneNode* node, bool overheated, std::uint32_t trigger,
                    const Vec3* aim, MoeEntity* target, const Vec3* offset, float rateScale, bool locked,
                    bool burst, float speed, bool remote) {
    // A network player's copy fires as the network says.
    if (GameOptions::get().isMultiplayer() && (m_flags & kRemoteFlag)) {
        speed = m_remoteSpeed;
        remote = true;
        if (m_chargeable || m_fusedAmmo)
            m_chargeStarted = true;
    }
    if (!burst) {
        // While a burst runs the trigger is only remembered.
        if (m_burstRemaining != 0) {
            m_burstTriggerHeld =
                trigger == barrel_trigger::Pressed || (trigger == barrel_trigger::Held && m_burstTriggerHeld);
            return false;
        }
        bool replayed = false;
        if (m_burstActive) {
            const bool heldDuringBurst = m_burstTriggerHeld;
            m_burstActive = false;
            // The trigger changed during the burst: replay the change.
            if (heldDuringBurst != m_triggerHeld && trigger == barrel_trigger::Held) {
                if (m_releasedAfterHold)
                    trigger = barrel_trigger::ReleasedAfterHold;
                else
                    trigger = heldDuringBurst ? barrel_trigger::Pressed : barrel_trigger::Released;
                m_releasedAfterHold = trigger == barrel_trigger::ReleasedAfterHold;
                replayed = true;
            }
        }
        if (!replayed)
            m_releasedAfterHold = trigger == barrel_trigger::ReleasedAfterHold;
    }

    MoeEntity* owner = findOwner();
    if (owner == nullptr)
        return false;
    const std::uint32_t now = engine::gameTimer().gameTimeMs();
    MACorporal* corporal = nullptr;
    bool tooFast = false;

    // The way out without a shot: a sounding barrel's press that came too
    // early says so (once per press), by its group's fire class.
    const auto noShot = [&]() {
        if (!m_playsSound || !tooFast || burst || m_parent == nullptr ||
            !m_parent->isExactly(class_ids::MAWpnGrp()))
            return false;
        const char* event = nullptr;
        switch (asWpnGrp(m_parent)->fireClass()) {
        case 0:
            event = "Wpn-TooFast-Energy";
            break;
        case 1:
            event = "Wpn-TooFast-Ballistic";
            break;
        case 2:
            event = "Wpn-TooFast-Missile";
            break;
        case 4:
            event = "Wpn-TooFast-Defensive";
            break;
        default:
            break;
        }
        if (event != nullptr)
            ChatterBox::get()->playEvent(event, owner, false); // MA 0x000d2220, 0x000d2060
        return false;
    };

    const bool chargeOrFuse = m_chargeable || m_fusedAmmo;
    if (!m_triggerHeld) {
        if (chargeOrFuse && trigger == barrel_trigger::Released) {
            m_chargeStarted = false;
            return noShot();
        }
    } else if (chargeOrFuse && !m_chargeStarted) {
        trigger = barrel_trigger::Pressed;
    }
    const bool ammo = hasAmmo(overheated); // MA 0x00109e40
    if (!ammo && !m_chargeStarted && chargeOrFuse)
        return noShot();
    if (trigger == barrel_trigger::Pressed) {
        m_triggerHeld = true;
    } else if (trigger == barrel_trigger::Released || trigger == barrel_trigger::ReleasedAfterHold) {
        m_triggerHeld = false;
        m_chargeStarted = false;
    }
    if (!ammo) {
        if (trigger == barrel_trigger::Pressed || trigger == barrel_trigger::ReleasedAfterHold)
            return noShot();
        if (m_triggerHeld && !chargeOrFuse && trigger == barrel_trigger::Held)
            return noShot();
    }
    if (chargeOrFuse) {
        // A charge may start only once the refire time has passed.
        if (trigger == barrel_trigger::Pressed) {
            const std::uint32_t rate = burst ? m_burstFireRate : m_fireRate;
            if (now - m_lastFireMs > rate) {
                m_refireLatch = false;
            } else {
                if (!m_refireLatch)
                    tooFast = true;
                m_refireLatch = true;
            }
        }
        if (!remote && m_refireLatch)
            return noShot();
    }

    if (owner->isKindOf(class_ids::MACorporal()))
        corporal = static_cast<MACorporal*>(owner);
    if (trigger == barrel_trigger::Pressed) {
        if (corporal != nullptr)
            corporal->setWeaponBits(1, 1, static_cast<std::uint32_t>(m_barrelClass)); // MA 0x000e5920
    } else if (trigger == barrel_trigger::Released || trigger == barrel_trigger::ReleasedAfterHold) {
        if (corporal != nullptr)
            corporal->setWeaponBits(0, 1, static_cast<std::uint32_t>(m_barrelClass));
    }
    std::int32_t fireClass = kDefensiveClass;
    if (m_parent != nullptr && m_parent->isExactly(class_ids::MAWpnGrp()))
        fireClass = asWpnGrp(m_parent)->fireClass();
    if (m_ownerIsMech && fireClass != kDefensiveClass)
        static_cast<MAMech*>(owner)->setResourceInUse(fireClassToHeatSlot(fireClass), m_triggerHeld);
    if (m_ownerIsMech && m_antiMissile && static_cast<const MAMech*>(owner)->antiMissileEffectUid() != 0)
        return noShot();

    std::uint32_t projectile = projectileTemplate;
    if (!chargeOrFuse) {
        // The refire time, scaled by the trigger's rate (1 on a press or a
        // release after a hold).
        if (trigger == barrel_trigger::Pressed || trigger == barrel_trigger::ReleasedAfterHold)
            rateScale = 1.0f;
        if (trigger == barrel_trigger::Held) {
            if (!m_triggerHeld)
                return noShot();
        } else if (trigger != barrel_trigger::Pressed && trigger != barrel_trigger::ReleasedAfterHold) {
            return noShot();
        }
        const std::uint32_t rate = burst ? m_burstFireRate : m_fireRate;
        const std::uint32_t elapsed = now - m_lastFireMs;
        const std::uint32_t limit = ftolU32(static_cast<X87>(rate) * rateScale); // MA 0x001d0a50
        if (!(elapsed > limit)) {
            if (trigger == barrel_trigger::Pressed) {
                tooFast = true;
                return noShot();
            }
            if (!(m_flags & kRemoteFlag))
                return noShot();
        }
    } else {
        if (updateChargeOrFuse(trigger, now, node, owner, remote)) // MA 0x0010a760
            return noShot();
        stopChargeRumble();
        if (!kNoChargeEffects)
            playChargeEffect(node, false);
        if (m_chargeable) {
            // A charge whose scaled damage (at least the minimum) is 0 fires nothing.
            const std::uint32_t charge = burst ? m_burstCharge : m_chargePercent;
            std::uint32_t chargedDamage =
                ftolU32((static_cast<X87>(charge) * kPercent) * static_cast<X87>(m_damage));
            if (m_minChargeDamage > chargedDamage)
                chargedDamage = m_minChargeDamage;
            if (chargedDamage == 0)
                return noShot();
        }
    }

    if (!kNoFireEffects)
        playFireEffect(node);
    if (m_chargeable) {
        stopChargeRumble();
        // Below 50 percent the charge fizzles; below 75 it fires the partial
        // charge projectile when there is one.
        const std::uint32_t charge = burst ? m_burstCharge : m_chargePercent;
        if (charge < 50)
            return false;
        if (charge < 75 && m_partialChargeProjectile != 0)
            projectile = m_partialChargeProjectile;
    }
    if (!remote && m_fusedAmmo) {
        stopChargeRumble();
        const float fuse = burst ? m_burstFuseTime : m_fuseTime;
        if (fuse < m_fuseMinTime)
            return false;
    }
    if (corporal != nullptr)
        corporal->setWeaponBits(2, 2, static_cast<std::uint32_t>(m_barrelClass));
    if (m_playsSound && !m_fireSound.empty() && (kBurstFireSounds || !burst)) {
        const std::uint32_t handle = ChatterBox::get()->playEvent(m_fireSound, owner, false);
        ChatterBox::get()->setEventVolumeScale(handle, m_soundVolume); // MA 0x000d12c0
    }
    if (GameOptions::get().isMultiplayer() && !(m_flags & kRemoteFlag)) {
        if (MoeEntity* player = ownerPlayer())       // MA 0x00109c90
            player_access::addStat(player, 0x10, 1); // MA 0x000e5850, the shots fired
    }
    m_lastFireMs = now;
    applyHeat(-1.0f);
    const auto left = static_cast<std::int32_t>(static_cast<std::uint32_t>(m_curAmmo) - 1u);
    m_curAmmo = left < 0 ? 0 : left;
    if (node == nullptr) // OpenMA: the original reads the node unchecked
        return false;
    Transform orientation = node->worldTransform(); // MA 0x0004c220
    const Vec3 muzzleAt = node->worldPosition();    // MA 0x0004c900
    return spawnProjectile(projectile, muzzleAt, orientation, node, aim, target, offset, locked, speed);
}

// MA 0x0010bc70: the next shot of a burst at the burst's fire rate (as the
// trigger states a charge or fuse needs), aimed by MA 0x0010a910; a damaged
// or empty barrel, or one whose group lost its barrel node, ends the burst.
void MABarrel::updateBurst() {
    if (m_burstRemaining == 0) {
        if (m_releasePending)
            release(m_releaseClearsTrigger);
        return;
    }
    if (!m_damaged && (m_curAmmo > 0 || m_maxAmmo < 1) && m_parent != nullptr &&
        m_parent->isExactly(class_ids::MAWpnGrp())) {
        if (SceneNode* node = asWpnGrp(m_parent)->updateBayNode()) { // MA 0x00113770
            std::uint32_t trigger = barrel_trigger::Held;
            if (m_releasedAfterHold) {
                trigger = barrel_trigger::ReleasedAfterHold;
            } else if (m_chargeable || m_fusedAmmo) {
                if (!m_burstTriggerToggle) {
                    trigger = barrel_trigger::Pressed;
                    m_burstTriggerToggle = true;
                } else if (m_burstFireRate < engine::gameTimer().gameTimeMs() - m_lastFireMs) {
                    trigger = barrel_trigger::Released;
                    m_burstTriggerToggle = false;
                }
            }
            MoeEntity* target = m_library != nullptr ? m_library->findByUid(m_burstTargetUid, true) : nullptr;
            if (target != nullptr && !target->isKindOf(class_ids::MACorporal()))
                target = nullptr;
            const Vec3 aimAt = burstAimPoint(target, node);
            fire(m_burstProjectile, node, false, trigger, &aimAt, target, &m_burstOffset, 1.0f, m_burstLocked,
                 true, m_burstSpeed, false);
            return;
        }
    }
    m_burstRemaining = 0;
}

} // namespace ma::game
