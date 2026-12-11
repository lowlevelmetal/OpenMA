#include "game/mech/MechArmor.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/SceneNode.h"
#include "game/entity/MACorporal.h"
#include "game/frontend/PlayerProfile.h"
#include "game/fx/MACorporalDestroyed.h"
#include "game/fx/MAEffect.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMessages.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/structures/MABuildingDestroyed.h"
#include "game/subobj/MAModSubObject.h"
#include "game/subobj/MAModSubObjectState.h"
#include "game/weapons/MAProjectile.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/GameRandom.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "input/InputLayer.h"

#include <string>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
namespace {

// MA 0x00388b24: the state modifier FindLocationStateCallback found.
MoeEntity* s_foundState = nullptr;
// MA 0x00388b20: the flags FindStateForHitNodeCallback found.
std::uint32_t s_foundHitMask = 0;

// MA 0x00300020: 1/300, the rumble strength per point of damage.
constexpr float kRumblePerDamage = 0.0033333334f;
// MA 0x0030001c: the rumble's milliseconds per unit of strength.
constexpr float kRumbleMsPerStrength = 400.0f;
// MA 0x002eba20: the network game's per-target damage cooldown (s).
constexpr float kNetDamageCooldown = 0.3f;
// MA 0x002e98bc: 2^32, the unsigned-to-float correction.
constexpr float kTwoPow32 = 4294967296.0f;

bool inRange(std::int32_t location) {
    return location > -1 && location < MechArmor::LocationCount;
}

MoeEntity* entityOf(engine::MoeMsgReceiver* r) {
    return r ? static_cast<MoeEntity*>(r) : nullptr;
}

// The armour location bit a state modifier carries for `location`
// (FindLocationStateCallback's tests).
bool carriesLocation(std::uint32_t flags, std::int32_t location) {
    switch (location) {
    case 0:
    case 1:
        return (flags & 0x800u) != 0;
    case 2:
        return (flags & 0x1000u) != 0;
    case 3:
        return (flags & 0x2000u) != 0;
    case 4:
        return (flags & 0x4000u) != 0;
    case 5:
        return (flags & 0x8000u) != 0;
    default:
        return false;
    }
}

// The rumble the damage starts (Rumble::Start(port, 1, strength, 100,
// ftol(strength * 400), 0) through the game's input layer).
void startDamageRumble(std::int32_t port, std::int32_t amount) {
    const float strength = static_cast<float>(static_cast<X87>(amount) * kRumblePerDamage);
    const std::uint32_t durationMs = ftolU32(static_cast<X87>(strength) * kRumbleMsPerStrength);
    if (input::InputLayer* input = World::inputLayer()) // OpenMA: no input layer in tests
        input->rumble().start(port, input::Rumble::kRight, strength, durationMs, false,
                              engine::gameTimer().gameTimeMs());
}

} // namespace

// --- one location -------------------------------------------------------------------------------

// MA 0x00189ef0 ArmorLocation::Damage
bool ArmorLocation::damage(std::int32_t amount) {
    if (ignoresDamage)
        return false;
    // SUB wraps; a result at or below 0 is masked to 0.
    const auto left =
        static_cast<std::int32_t>(static_cast<std::uint32_t>(hitPoints) - static_cast<std::uint32_t>(amount));
    hitPoints = left > 0 ? left : 0;
    percent = hitPercentOf(hitPoints, maxHitPoints); // IMUL by 100, IDIV by the maximum
    return true;
}

// --- construction -----------------------------------------------------------------------------

// MA 0x00104bb0 MechArmor::MechArmor
MechArmor::MechArmor(MACorporal* owner) : m_owner(owner) {
    // The locations' constructor (MA 0x00189ed0, eh_vector_constructor_iterator
    // over the six) gives their initialisers; then the masks.
    m_locations[FrontTorso].nodeMask = 0x800;
    m_locations[BackTorso].nodeMask = 0x800;
    m_locations[LeftLeg].nodeMask = 0x1000;
    m_locations[RightLeg].nodeMask = 0x2000;
    m_locations[LeftArm].nodeMask = 0x4000;
    m_locations[RightArm].nodeMask = 0x8000;
}

// MA 0x00104c00 MechArmor::~MechArmor
MechArmor::~MechArmor() = default;

MoeEntity* MechArmor::foundState() {
    return s_foundState;
}

std::uint32_t MechArmor::foundHitMask() {
    return s_foundHitMask;
}

// --- callbacks ---------------------------------------------------------------------------------

// MA 0x00104c20 MechArmor::FindLocationStateCallback
bool MechArmor::findLocationStateCallback(MoeEntity& entity, std::int32_t location) {
    if (!entity.isKindOf(classId("MAModSubObjectState")))
        return true;
    if (carriesLocation(static_cast<const MAModSubObjectState&>(entity).subObjState(), location)) {
        s_foundState = &entity;
        return false;
    }
    return true;
}

// MA 0x00104ca0
bool MechArmor::applyTemplateCB(MoeEntity& entity) {
    entity.library()->applyTemplate(entity);
    return true;
}

// MA 0x00104ed0 MechArmor::FindStateForHitNodeCallback
bool MechArmor::findStateForHitNodeCallback(MoeEntity& entity, SceneNode* node) {
    if (!entity.isKindOf(classId("MAModSubObjectState")))
        return true;
    const std::uint32_t flags = static_cast<const MAModSubObjectState&>(entity).subObjState(); // +0xe0
    if ((flags & 0xf800u) == 0)
        return true;
    // Slot 29 (GetNode) of the state modifier, an MAModSubObject.
    SceneNode* bound = static_cast<MAModSubObject&>(entity).node();
    if (bound == nullptr)
        return true;
    for (SceneNode* n = node; n != nullptr; n = n->parent()) {
        if (n == bound) {
            s_foundHitMask = flags;
            return false;
        }
    }
    return true;
}

// --- the locations ------------------------------------------------------------------------------

// MA 0x00104cd0 MechArmor::LocationFromNodeMask
std::int32_t MechArmor::locationFromNodeMask(std::uint32_t mask) {
    if (mask & 0x800u)
        return 0;
    if (mask & 0x1000u)
        return 2;
    if (mask & 0x2000u)
        return 3;
    if (mask & 0x4000u)
        return 4;
    if (mask & 0x8000u)
        return 5;
    return -1;
}

// MA 0x00104e00 MechArmor::SetMaxHP
void MechArmor::setMaxHitPoints(std::int32_t location, std::int32_t value) {
    if (!inRange(location))
        return;
    ArmorLocation& l = m_locations[static_cast<std::size_t>(location)];
    l.maxHitPoints = value;
    l.percent = hitPercentOf(l.hitPoints, value);
}

// MA 0x00104e30 MechArmor::SetCurHP (the percentage computed twice, the same)
void MechArmor::setHitPoints(std::int32_t location, std::int32_t value) {
    if (!inRange(location))
        return;
    ArmorLocation& l = m_locations[static_cast<std::size_t>(location)];
    l.hitPoints = value;
    l.percent = hitPercentOf(value, l.maxHitPoints);
}

// MA 0x00104e70 MechArmor::GetMaxHP
std::int32_t MechArmor::maxHitPoints(std::int32_t location) const {
    return inRange(location) ? m_locations[static_cast<std::size_t>(location)].maxHitPoints : -1;
}

// MA 0x00104e90 MechArmor::GetPercent
std::int32_t MechArmor::percent(std::int32_t location) const {
    return inRange(location) ? m_locations[static_cast<std::size_t>(location)].percent : 0;
}

// MA 0x00104eb0 MechArmor::GetCurHP
std::int32_t MechArmor::hitPoints(std::int32_t location) const {
    return inRange(location) ? m_locations[static_cast<std::size_t>(location)].hitPoints : -1;
}

// MA 0x00104f80 MechArmor::IsLocationDestroyed
bool MechArmor::isLocationDestroyed(std::int32_t location) const {
    return hitPoints(location) < 1;
}

// MA 0x00104fb0 MechArmor::IsDestroyed
bool MechArmor::isDestroyed() const {
    return m_locations[FrontTorso].hitPoints < 1 || m_locations[BackTorso].hitPoints < 1;
}

// MA 0x00104f30 MechArmor::LocationFromHitNode
std::int32_t MechArmor::locationFromHitNode(SceneNode* node) const {
    if (m_owner == nullptr || node == nullptr)
        return -1;
    s_foundHitMask = 0;
    // MA 0x0006d900 MoeTreeNode::TraversePostOrderThis over the mech.
    engine::traversePostOrder(*m_owner,
                              [node](MoeEntity& e) { return findStateForHitNodeCallback(e, node); });
    if ((s_foundHitMask & 0xf800u) == 0)
        return 0;
    return locationFromNodeMask(s_foundHitMask);
}

// --- vibration ---------------------------------------------------------------------------------

// MA 0x00104d20 MechArmor::IsVibrationEnabled
bool MechArmor::isVibrationEnabled() const {
    const bool first = profiles::slot(0).vibration(); // 0x0038637d, read first
    MoeEntity* player = m_owner->parent();
    if (player != nullptr && player->isKindOf(classId("MAPlayer")) &&
        (asMech(m_owner) == nullptr || asMech(m_owner)->playerRumbleOn())) { // MA 0x000ef5c0
        if (player_access::localIndex(player) > 0)                           // MA 0x000d2700
            return profiles::slot(1).vibration();                            // 0x00384b0d
    }
    return first;
}

// MA 0x00104d70 MechArmor::DamageRumble
void MechArmor::damageRumble(std::int32_t amount) {
    if (!isVibrationEnabled())
        return;
    MoeEntity* player = m_owner->parent();
    if (player == nullptr || !player->isKindOf(classId("MAPlayer")) ||
        !player_access::isLocal(player)) // +0xc2
        return;
    const std::int32_t port = player_access::port(player);
    if (port <= -1 || amount <= 0xa0)
        return;
    if (amount > 300)
        amount = 300;
    startDamageRumble(port, amount);
}

// --- arms ---------------------------------------------------------------------------------------

// MA 0x00104fd0 MechArmor::DetachArm
void MechArmor::detachArm(bool left, SceneNode* parentNode) {
    if (m_owner == nullptr || parentNode == nullptr)
        return;
    const MAMech* mech = asMech(m_owner);
    const std::uint32_t templateUid =
        mech == nullptr ? 0u : (left ? mech->leftArmLimb() : mech->rightArmLimb()); // +0x970 / +0x974
    if (templateUid == 0)
        return;
    MoeEntity* limb = World::get().spawnTemplate(m_owner->library(), templateUid, true, false, false);
    if (limb == nullptr)
        return;
    (void)limb->isKindOf(classId("MACorporal")); // the original asks and drops the answer
    engine::traversePreOrder(*limb, &applyTemplateCB);
    mech->applySkinToLimb(limb);                            // MA 0x000f5f30
    engine::traversePreOrder(*limb, &MAEntity::activateCB); // MA 0x00104cb0
    limb->setDescription(left ? "Left Arm" : "Right Arm");  // MA 0x00300030 / 0x00300024
    limb->attachTo(m_owner, true);                          // MA 0x00070bc0
    // The limb's node (+0xa8) joins the arm's parent node (its slot 1).
    // OpenMA: a limb that is not a ported corporal, or has no node, adds
    // nothing (the original hands the node to AddChild as it is).
    MACorporal* limbCorporal = asCorporal(limb);
    if (SceneNode* limbNode = limbCorporal ? limbCorporal->sceneNode() : nullptr)
        parentNode->addChild(limbNode);
}

// MA 0x001050f0 MechArmor::DestroyArmLocation
bool MechArmor::destroyArmLocation(std::int32_t location, SceneNode* /*node*/, MoeEntity* state) {
    if (m_owner == nullptr)
        return false;
    SceneNode* mechNode = m_owner->sceneNode();
    if (mechNode == nullptr)
        return false;
    if (location < 4 || location > 5 || state == nullptr)
        return true;
    (void)state->isKindOf(classId("MAModSubObject"));                 // asked and dropped
    SceneNode* armNode = static_cast<MAModSubObject*>(state)->node(); // slot 29
    if (MoeEntity* holder = state->parent())
        holder->setPendingDelete(true);
    World::removeModifiersUnderNode(m_owner, armNode); // MA 0x000c8010 through World::Get
    detachArm(location == LeftArm, armNode ? armNode->parent() : nullptr);
    if (armNode != nullptr)
        armNode->destroyTree(); // slot 4
    // MA 0x00053d30 AnimNode::BindBones on the mech's node. OpenMA: only an
    // animation node (the original calls it unchecked).
    if (mechNode->type() == engine::SceneNodeType::AnimNode)
        static_cast<engine::AnimNode*>(mechNode)->bindBones();
    if (MAWeaponLoadout* loadout = asWeaponLoadout(m_owner->weaponLoadout()))
        loadout->updateDamagedBarrels(); // MA 0x000c6110
    return true;
}

// --- damage --------------------------------------------------------------------------------------

// MA 0x001051a0
bool MechArmor::damageLocationWith(std::int32_t amount, std::int32_t location, SceneNode* node,
                                   MoeEntity* state) {
    if (!inRange(location))
        return false;
    ArmorLocation& l = m_locations[static_cast<std::size_t>(location)];
    if (l.hitPoints == 0)
        return false;
    (void)l.damage(amount); // MA 0x00189ef0, its answer dropped
    if (l.hitPoints != 0)
        return false;
    return destroyArmLocation(location, node, state);
}

// MA 0x00105200
bool MechArmor::setLocationHitPoints(std::int32_t value, std::int32_t location) {
    MoeEntity* state = nullptr;
    SceneNode* node = nullptr;
    if (location != 0) {
        if (m_owner == nullptr)
            return false;
        s_foundState = nullptr;
        engine::traversePreOrder(*m_owner,
                                 [location](MoeEntity& e) { return findLocationStateCallback(e, location); });
        if (s_foundState == nullptr)
            return false;
        state = s_foundState;
        node = static_cast<MAModSubObject*>(state)->node(); // slot 29
    }
    if (!inRange(location))
        return false;
    ArmorLocation& l = m_locations[static_cast<std::size_t>(location)];
    if (l.hitPoints == 0)
        return false;
    l.hitPoints = value;
    l.percent = hitPercentOf(value, l.maxHitPoints);
    if (l.hitPoints != 0)
        return false;
    return destroyArmLocation(location, node, state);
}

// MA 0x00105290 MechArmor::DamageLocation
bool MechArmor::damageLocation(std::int32_t amount, std::int32_t location) {
    if (location == 0)
        return damageLocationWith(amount, location, nullptr, nullptr);
    if (m_owner == nullptr)
        return false;
    s_foundState = nullptr;
    engine::traversePreOrder(*m_owner,
                             [location](MoeEntity& e) { return findLocationStateCallback(e, location); });
    if (s_foundState == nullptr)
        return false;
    MoeEntity* state = s_foundState;
    SceneNode* node = static_cast<MAModSubObject*>(state)->node(); // slot 29
    return damageLocationWith(amount, location, node, state);
}

// MA 0x001052f0 MechArmor::ApplyDamage(amount, attacker, rumbleTag): nothing
// for an amount at or below 0. A limb is drawn from the game RNG ({4, 5, 2,
// 3}[next() & 3]). In a network game only the host applies damage, and a
// player's mech ignores damage within 0.3 s of its player's +0xe8. The front
// torso takes the amount in full when it has hit points; the drawn limb
// takes it too for a mech no player drives, or in a network game when the
// draw is a leg. A player's mech then rumbles above 160 (no cap here) unless
// rumbleTag is -1. A network game reports the damage (when the front torso
// had hit points) and, when that destroyed it, the kill.
void MechArmor::applyDamage(std::int32_t amount, std::int32_t attacker, std::int32_t rumbleTag) {
    const MAMech* mech = asMech(m_owner);
    const std::int32_t port = mech != nullptr ? mech->playerPort() : -1; // MA 0x000ef5f0
    if (amount <= 0)
        return;
    static constexpr std::int32_t kLimbs[4] = {LeftArm, RightArm, LeftLeg, RightLeg};
    const std::uint32_t draw = GameRandom::get().next() & 3u; // MA 0x000c74a0, 0x001f70d0
    World& world = World::get();
    if (GameOptions::get().isMultiplayer() && !world.netIsHost()) // MA 0x000c7260
        return;
    MoeEntity* player = m_owner->parent();
    const bool underPlayer = player != nullptr && player->isKindOf(classId("MAPlayer"));
    if (GameOptions::get().isMultiplayer() && underPlayer) {
        const X87 since =
            engine::gameTimer().gameTime() - static_cast<X87>(player_access::respawnTime(player)); // +0xe8
        if (since < kNetDamageCooldown)
            return;
    }
    const std::int32_t front = m_locations[FrontTorso].hitPoints;
    const bool frontHadHitPoints = front > 0;
    if (front != 0)
        (void)m_locations[FrontTorso].damage(amount); // MA 0x00189ef0
    const std::int32_t limb = kLimbs[draw];
    if (!underPlayer || (GameOptions::get().isMultiplayer() && draw > 1))
        damageLocation(amount, limb);
    const bool vibration = isVibrationEnabled();
    if (port > -1 && (mech == nullptr || mech->playerRumbleOn()) && vibration && rumbleTag != -1 &&
        amount > 0xa0)
        startDamageRumble(port, amount);
    if (!GameOptions::get().isMultiplayer())
        return;
    MoeEntity* vehicle = nullptr;
    if (attacker >= 0) {
        if (MoeEntity* attackerPlayer = PlayerList::getPlayer(attacker, nullptr))
            vehicle = player_access::vehicle(attackerPlayer);
    }
    if (frontHadHitPoints) {
        const std::int32_t limbHitPoints =
            inRange(limb) ? m_locations[static_cast<std::size_t>(limb)].hitPoints : -1;
        world.netSendDamage(vehicle, m_owner, m_locations[FrontTorso].hitPoints, limbHitPoints,
                            limb); // MA 0x000c7350
    }
    if (frontHadHitPoints && m_locations[FrontTorso].hitPoints <= 0) {
        m_owner->setLastAttacker(attacker);                              // +0x110
        if (mech == nullptr || mech->mechType() != mech_type::Special22) // +0x4bc
            world.netSendKill(m_owner, 0, vehicle, 0);                   // MA 0x000c72b0
        world.netSendDestroyed(m_owner, 1, 1, 0, attacker, -1);          // MA 0x000c7330
    }
}

// MA 0x00105530 (named MAMover::PreDamageLocations)
void MechArmor::damageFromMessage(const engine::MoeMsg& msg) {
    MoeEntity* sender = entityOf(msg.sender());
    const MADamageMsg* damage = MADamageMsg::from(msg);
    const bool splash = damage != nullptr && damage->splash;
    // The amount by default: the impact's +0x4c (an MAMech's collision
    // damage), truncated.
    std::uint32_t amount = ftolU32(damage ? damage->impact.amount : 0.0f);
    std::int32_t attacker = -1;
    if (sender == nullptr) {
        // OpenMA: the original asks a null sender for its class (a crash).
    } else if (sender->isExactly(classId("MAProjectile"))) {
        const auto* projectile = static_cast<const MAProjectile*>(sender);
        amount = splash ? projectile->splashDamage() : projectile->damage(); // +0x1f0, +0x218
        attacker = projectile->playerIndex();                                // +0x258
        if (attacker >= 0) {
            if (MoeEntity* p = PlayerList::getPlayer(attacker, nullptr))
                player_access::addStat(p, 0x11, 1); // inlined: slot 0, slot 1 with one more, slot 0
        }
    } else if (sender->isExactly(classId("MABuildingDestroyed"))) {
        amount = ftolU32(static_cast<X87>(static_cast<MABuildingDestroyed*>(sender)->damageRate()) * // +0x194
                         engine::gameTimer().frameDt());
        attacker = static_cast<MACorporal*>(sender)->lastAttacker(); // +0x110
    } else if (sender->isExactly(classId("MACorporalDestroyed"))) {
        amount = ftolU32(static_cast<X87>(static_cast<MACorporalDestroyed*>(sender)->damageAmount()) *
                         engine::gameTimer().frameDt());
        attacker = static_cast<MACorporal*>(sender)->lastAttacker(); // +0x110
    } else if (const MAEffect* effect = asEffect(sender)) {
        amount = splash ? effect->blastDamage() : effect->directDamage(); // +0x190, +0x220
        attacker = effect->playerIndex();                                 // +0x22c
    } else if (sender->isExactly(classId("MAMech"))) {
        MoeEntity* owner = sender->parent();
        if (owner != nullptr && owner->isExactly(classId("MAPlayer")))
            attacker = player_access::index(owner); // +0xa8
    }
    // A player's mech in single player: the difficulty's row 5 (MA
    // 0x00181b00 MADifficulty::GetScale(5, 4)) times the amount read as
    // unsigned.
    if (!GameOptions::get().isMultiplayer()) {
        MoeEntity* receiver = entityOf(msg.receiver());
        MoeEntity* player = receiver ? receiver->parent() : nullptr;
        if (receiver != nullptr && receiver->isKindOf(classId("MAMech")) && player != nullptr &&
            player->isKindOf(classId("MAPlayer"))) {
            const X87 scale = MADifficulty::getScale(5, 4);
            X87 value = static_cast<X87>(static_cast<std::int32_t>(amount));
            if (static_cast<std::int32_t>(amount) < 0)
                value += kTwoPow32;
            amount = ftolU32(scale * value);
        }
    }
    applyDamage(static_cast<std::int32_t>(amount), attacker, 1);
}

} // namespace ma::game
