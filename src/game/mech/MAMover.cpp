#include "game/mech/MAMover.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAAIBrain.h"
#include "game/audio/ChatterBox.h"
#include "game/fx/MAEffectShield.h"
#include "game/fx/MARubble.h"
#include "game/mech/G07Pending.h"
#include "game/mech/MAPhysicsBody.h"
#include "game/player/GameOptions.h"
#include "game/weapons/MAProjectile.h"
#include "game/units/MATurret.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

using engine::classId;
using engine::MaterialRenderState;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;
namespace pending = g07_pending;
namespace mf = mover_flag;

namespace {

// MA 0x002e95d0: the fraction-to-percent scale of slots 44 and 45.
constexpr float kPercent = 100.0f;
// MA 0x0034c544, 0x0034c548: the cloak's alpha range (the floor before the
// heat bonus).
constexpr float kCloakFloor = 0.03f;
constexpr float kCloakCeiling = 0.9f;
// MA 0x0034c554, 0x0034c558: the cloak's alpha per second while fast or in
// the air, and while slow on the ground.
constexpr float kCloakRiseRate = 0.02f;
constexpr float kCloakFallRate = 0.3f;
// MA 0x0034c55c: the speed fraction above which the cloak fades in.
constexpr float kCloakFastFraction = 0.9f;
// MA 0x0034c54c: the cloak's alpha after a projectile hit.
constexpr float kCloakHitAlpha = 0.7f;
// MA 0x0034c574, 0x0034c570: the power-down warning ahead of the end, for
// the cloak and for the jammer.
constexpr float kCloakWarning = 1.5f;
constexpr float kJammerWarning = 1.85f;
// MA 0x00300704: the shield's height above the body, a fraction of its radius.
constexpr float kShieldHeight = 0.6666667f;
// MA 0x00300710, 0x0030070c, 0x00300708: the jammer pulse's rate and range.
constexpr float kJammerRate = 5.0f;
constexpr float kJammerLow = 0.2f;
constexpr float kJammerHigh = 5.0f;
// MA 0x0034c56c area (0x002e8db8, 0x002e9558): the doubles 0.0 and 1.0 the
// cloak's alpha is checked against.
constexpr double kZero = 0.0;
constexpr double kOne = 1.0;

// kNoModelNote. OpenMA: the defense's looks need the mover's model (+0xa8)
// and the cloak its body (+0xa0), which the original always has once the
// mover is activated. A mover without a model (the resource cache, unit
// G27, not ported yet, makes none) keeps the defense's timing and flags and
// skips the looks instead of failing.

MoeEntity* entityOf(engine::MoeMsgReceiver* r) {
    return r ? static_cast<MoeEntity*>(r) : nullptr;
}

double gameTime() {
    return engine::gameTimer().gameTime(); // 0x00364610
}

double frameDt() {
    return engine::gameTimer().frameDt(); // 0x00364600
}

} // namespace

MAMover* asMover(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAMover")) ? static_cast<MAMover*>(entity) : nullptr;
}

// MA 0x00107430
void trackEntityUid(MAGameState& state, std::uint32_t uid) {
    // The tracked list holds UIDs (MA 0x00181fe0 compares them).
    state.tracked().push_back(uid);
}

// --- lifetime ----------------------------------------------------------------------------

// MA 0x00105ca0 MAMover::MAMover
MAMover::MAMover() {
    m_flags &= ~engine::moe_flag::Group;
    MoeEntity::setCollidable(true); // MA 0x0006d820, not the slot
    if (m_node)
        m_node->setCollidable(true, 1); // MA 0x0004c1c0
}

// MA 0x00107040 MAMover::Create
std::unique_ptr<MoeEntity> MAMover::create() {
    return std::make_unique<MAMover>();
}

// MA 0x00105710, MA 0x00105dd0 (scalar deleting)
MAMover::~MAMover() = default;

// MA 0x00105700 MAMover::GetClassInfo
const moe::ClassInfo* MAMover::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAMover");
    return info;
}

// MA 0x00105740 MAMover::IsValidParent
bool MAMover::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return MACorporal::isValidParent(parent);
}

// --- properties ---------------------------------------------------------------------------

// MA 0x00107570 MAMover::SaveProperties
bool MAMover::saveProperties(moe::PropertyBag& bag) {
    bag.set("BaseAccuracy", Variant::makeFloat(m_baseAccuracy));
    bag.set("AccuracyBonus", Variant::makeFloat(m_accuracyBonus));
    bag.set("AccuracyTimeout", Variant::makeFloat(m_accuracyTimeout));
    bag.set("AccuracyRadius", Variant::makeFloat(m_accuracyRadius));
    bag.set("AccuracyOverrideRadius", Variant::makeFloat(m_accuracyOverrideRadius));
    bag.set("m_bAIEnabled", Variant::makeInt32(static_cast<std::int32_t>(m_moverFlags & 1u)));
    bag.set("OverrideEnable", Variant::makeInt32(static_cast<std::int32_t>((m_moverFlags >> 1) & 1u)));
    bag.set("EngageRadius", Variant::makeFloat(m_engageRadius));
    bag.set("DisengageRadius", Variant::makeFloat(m_disengageRadius));
    bag.set("PreferredRange", Variant::makeFloat(m_preferredRange));
    bag.set("ShieldUID", Variant::makeUInt32(m_shieldUid));
    bag.set("DefensiveDuration", Variant::makeFloat(m_defenseDuration));
    bag.set("DefenseRechargeTime", Variant::makeFloat(m_defenseRechargeTime));
    bag.set("DefenseType", Variant::makeInt32(m_defenseType));
    bag.set("FireTime", Variant::makeFloat(m_fireTime));
    bag.set("FireDelay", Variant::makeFloat(m_fireDelay));
    bag.set("ShieldUID", Variant::makeUInt32(m_shieldUid)); // a second time, as the original does
    return MACorporal::saveProperties(bag);
}

// MA 0x00107fe0 MAMover::LoadProperties: each key with the current value as
// its default.
bool MAMover::loadProperties(const moe::PropertyBag& bag) {
    m_baseAccuracy = bag.get("BaseAccuracy", Variant::makeFloat(m_baseAccuracy)).asFloat();
    m_accuracyBonus = bag.get("AccuracyBonus", Variant::makeFloat(m_accuracyBonus)).asFloat();
    m_accuracyTimeout = bag.get("AccuracyTimeout", Variant::makeFloat(m_accuracyTimeout)).asFloat();
    m_accuracyRadius = bag.get("AccuracyRadius", Variant::makeFloat(m_accuracyRadius)).asFloat();
    m_accuracyOverrideRadius =
        bag.get("AccuracyOverrideRadius", Variant::makeFloat(m_accuracyOverrideRadius)).asFloat();
    const bool ai =
        bag.get("m_bAIEnabled", Variant::makeInt32(static_cast<std::int32_t>(m_moverFlags & 1u))).asInt32() !=
        0;
    m_moverFlags = ai ? (m_moverFlags | mf::AiEnabled) : (m_moverFlags & ~mf::AiEnabled);
    const bool override =
        bag.get("OverrideEnable", Variant::makeInt32(static_cast<std::int32_t>((m_moverFlags >> 1) & 1u)))
            .asInt32() != 0;
    m_moverFlags = override ? (m_moverFlags | mf::OverrideEnable) : (m_moverFlags & ~mf::OverrideEnable);
    m_engageRadius = bag.get("EngageRadius", Variant::makeFloat(m_engageRadius)).asFloat();
    m_disengageRadius = bag.get("DisengageRadius", Variant::makeFloat(m_disengageRadius)).asFloat();
    m_preferredRange = bag.get("PreferredRange", Variant::makeFloat(m_preferredRange)).asFloat();
    m_shieldUid = bag.get("ShieldUID", Variant::makeUInt32(m_shieldUid)).asUInt32();
    m_defenseDuration = bag.get("DefensiveDuration", Variant::makeFloat(m_defenseDuration)).asFloat();
    m_defenseRechargeTime =
        bag.get("DefenseRechargeTime", Variant::makeFloat(m_defenseRechargeTime)).asFloat();
    m_defenseType = bag.get("DefenseType", Variant::makeInt32(m_defenseType)).asInt32();
    m_fireTime = bag.get("FireTime", Variant::makeFloat(m_fireTime)).asFloat();
    m_fireDelay = bag.get("FireDelay", Variant::makeFloat(m_fireDelay)).asFloat();
    m_shieldUid = bag.get("ShieldUID", Variant::makeUInt32(m_shieldUid)).asUInt32(); // read twice
    return MACorporal::loadProperties(bag);
}

// MA 0x00105aa0 MAMover::CopyFrom: the AI's and the defense's settings and
// the defense's on and recharging bits; without keepIdentity also the AI and
// override bits; then MACorporal's.
void MAMover::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks whether the source is an MAMover and reads it as one
    // whatever the answer. OpenMA: a source that is none gives nothing.
    if (src.isKindOf(classId("MAMover"))) {
        const auto& s = static_cast<const MAMover&>(src);
        m_baseAccuracy = s.m_baseAccuracy;
        m_accuracyBonus = s.m_accuracyBonus;
        m_accuracyTimeout = s.m_accuracyTimeout;
        m_accuracyRadius = s.m_accuracyRadius;
        m_accuracyOverrideRadius = s.m_accuracyOverrideRadius;
        m_engageRadius = s.m_engageRadius;
        m_disengageRadius = s.m_disengageRadius;
        m_preferredRange = s.m_preferredRange;
        m_fireTime = s.m_fireTime;
        m_fireDelay = s.m_fireDelay;
        m_shieldUid = s.m_shieldUid;
        m_defenseDuration = s.m_defenseDuration;
        m_defenseRechargeTime = s.m_defenseRechargeTime;
        m_defenseType = s.m_defenseType;
        const auto take = [&](std::uint32_t bit) {
            m_moverFlags = (m_moverFlags & ~bit) | (s.m_moverFlags & bit);
        };
        take(mf::Recharging);
        take(mf::DefenseOn);
        if (!keepIdentity) {
            take(mf::AiEnabled);
            take(mf::OverrideEnable);
        }
    }
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x00105bd0
void MAMover::setBaseAccuracy(float accuracy) {
    m_baseAccuracy = accuracy;
    if (100.0f < accuracy)
        m_baseAccuracy = 100.0f;
    if (m_baseAccuracy < 0.0f)
        m_baseAccuracy = 0.0f;
}

// --- activation -----------------------------------------------------------------------------

// MA 0x00106870 (named MAEntityShared_OnRemove_106870): with a ShieldUID the
// shield template is spawned (scene nodes and loadouts, not activated); an
// MAEffectShield is preloaded (MoeEntityLibrary::PreActivateTree, MA
// 0x0006be30) and destroyed again; anything else is reported (with the
// destroyed template's id, as the original's message says) and fails.
// MACorporal's Preload runs either way.
bool MAMover::preActivate() {
    bool ok = true;
    World& world = World::get();
    (void)world.sceneMgr(); // MA 0x0002fba0, the getter's answer dropped
    if (m_shieldUid != 0) {
        MoeEntity* shield = world.spawnTemplate(m_library, m_shieldUid, true, true, false);
        if (shield != nullptr && shield->isExactly(classId("MAEffectShield"))) {
            // OpenMA: E15's PreActivateTree drops its answer; the same walk
            // keeps it.
            ok = engine::traversePreOrder(*shield, [](MoeEntity& e) { return e.preActivate(); });
            m_library->destroyEntityTree(*shield); // MA 0x0006c840
            const bool base = MACorporal::preActivate();
            return base && ok;
        }
        world.reportError(this,
                          std::format("Failed to create destroyed object from template ID {} for precaching",
                                      static_cast<std::int32_t>(m_destroyedTemplate))
                              .c_str()); // MA 0x002fcb38
        ok = false;
    }
    const bool base = MACorporal::preActivate(); // MA 0x000e9c20
    return base && ok;
}

// MA 0x00107470 MAMover::Activate: MACorporal's first; the brain runs as "AI
// Enabled" says; a mover of a nation other than 0 and 5 is tracked by the
// game state; a turret's engagement radius comes from its own field; the
// shield's radius is the node's world radius; outside the editor in single
// player the fire time, fire delay and base accuracy take the difficulty's
// rows 2, 1 and 0.
bool MAMover::activate() {
    if (!MACorporal::activate()) // MA 0x000eeb20
        return false;
    if (brain() != nullptr)
        brain()->m_awake = (m_moverFlags & mf::AiEnabled) != 0; // MAAIBrain +0x84
    if (m_nation != 5 && m_nation != 0)
        trackEntityUid(MAGameState::get(), m_uid); // MA 0x000cbff0
    if (isExactly(classId("MATurret")))
        m_engageRadius = static_cast<MATurret*>(this)->turretRadius(); // MATurret +0x890 (unit G10)
    if (m_node != nullptr)
        m_shieldRadius = m_node->worldSphere().radius; // node +0xe4
    if (m_library != nullptr && !MoeEntityLibrary::editorMode() && !GameOptions::get().isMultiplayer()) {
        (void)MAGameState::get();
        m_fireTime = static_cast<float>(MADifficulty::getScale(2, 4) * m_fireTime);
        m_fireDelay = static_cast<float>(MADifficulty::getScale(1, 4) * m_fireDelay);
        m_baseAccuracy = static_cast<float>(MADifficulty::getScale(0, 4) * m_baseAccuracy);
    }
    return true;
}

// --- the frame ----------------------------------------------------------------------------

// MA 0x00107410 MAMover::Update
void MAMover::update(std::uint32_t dtMs) {
    updateDefense();
    MACorporal::update(dtMs); // MA 0x000e9530
}

// MA 0x001067d0
void MAMover::setTurn(float fraction, float /*unused*/) {
    if (m_body == nullptr || m_body->steerToAngle() || m_body->isAirborne(m_body->state()))
        return;
    m_body->setTurnPercent(ftol32(static_cast<X87>(fraction) * kPercent), 0, 0, true);
}

// MA 0x00106820
void MAMover::setThrottle(float fraction) {
    if (m_body == nullptr || m_body->steerToAngle() || m_body->isAirborne(m_body->state()))
        return;
    m_body->setThrottlePercent(ftol32(static_cast<X87>(fraction) * kPercent), true);
}

// --- damage ----------------------------------------------------------------------------------

// MA 0x00105c30 MAMover::PreDamage: rubble whose contact damage is above the
// threshold hurts a mover that has hit points (TakeDamage, slot 23, with no
// source); then MACorporal's.
void MAMover::preDamage(const engine::MoeMsg& msg) {
    MoeEntity* sender = entityOf(msg.sender());
    if (sender != nullptr && sender->isKindOf(classId("MARubble"))) {
        const auto* rubble = static_cast<const MARubble*>(sender);
        if (m_damageThreshold < rubble->damage() && m_hitPoints != 0) // +0x230
            takeDamage(static_cast<std::int32_t>(rubble->damage()), nullptr);
    }
    MACorporal::preDamage(msg); // MA 0x000e6ee0
}

// MA 0x001070f0 MAMover::PostDamage: a projectile's hit brings the cloak's
// alpha to 0.7 and tells the brain; the blocker push; then MACorporal's
// no-op (MA 0x00011b30).
void MAMover::postDamage(const engine::MoeMsg& msg) {
    MoeEntity* sender = entityOf(msg.sender());
    MAAIBrain* ai = brain();
    if (sender != nullptr && sender->isKindOf(classId("MAProjectile"))) {
        m_cloakAlpha = kCloakHitAlpha;
        if (ai != nullptr)
            ai->notifyAttacker(static_cast<MAProjectile*>(sender)->shooterUid()); // MA 0x0018ac50; +0x228
    }
    pushOffBlocker(sender);
    MACorporal::postDamage(msg);
}

// MA 0x00106f90
void MAMover::pushOffBlocker(MoeEntity* sender) {
    if (sender == nullptr || m_body == nullptr || !m_body->blocked() || !m_body->steerToAngle())
        return;
    if (!sender->isExactly(classId("MACorporal")) && !sender->isExactly(classId("MABuilding")))
        return;
    MACorporal* other = asCorporal(sender);
    engine::MoePhysicsBody* theirs = other ? other->physicsBody() : nullptr;
    if (theirs == nullptr) // OpenMA: a building not ported yet, or no body
        return;
    const Vec3& mine = m_body->state().position;
    const Vec3& at = theirs->state().position;
    Vec3 away{static_cast<float>(static_cast<X87>(mine.x) - at.x), 0.0f,
              static_cast<float>(static_cast<X87>(mine.z) - at.z)};
    (void)away.normalize();                                   // MA 0x00037c50
    static_cast<MAPhysicsBody*>(m_body)->setPush(true, away); // MA 0x00187170
}

// --- the defensive systems ---------------------------------------------------------------------

// MA 0x00106910
void MAMover::hideLightsWhileCloaked(SceneNode* node, bool cloaked) {
    const engine::SceneNodeType type = node->type();
    if (type == engine::SceneNodeType::Light || type == engine::SceneNodeType::FxNode)
        node->setVisible(!cloaked, 1); // MA 0x0004c180
    engine::ChildIterator it = 0;
    node->childBegin(it, engine::kActiveChildren);
    while (SceneNode* child = node->childNext(it, engine::kActiveChildren))
        hideLightsWhileCloaked(child, cloaked);
}

// MA 0x00106990 MAMover::UpdateCloak: while the cloak is on, its alpha rises
// at 0.02/s when the body runs above 90% of its maximum speed or is in the
// air, otherwise falls at 0.3/s; it is kept in [0.03 + the heat bonus, 0.9]
// and, within [0, 1], given to the node as its alpha (mask bit 0x40).
void MAMover::updateCloak() {
    if (!(m_moverFlags & mf::DefenseOn))
        return;
    if (m_node == nullptr || m_body == nullptr) // OpenMA: see kNoModelNote
        return;
    MaterialRenderState rs = m_node->renderState(); // MA 0x0004c290
    const float maxSpeed = m_body->maxSpeed();      // body +0x114
    const X87 ratio = m_body->state().getSpeed() / static_cast<X87>(maxSpeed);
    if (ratio > kCloakFastFraction || m_body->isAirborne(m_body->state()))
        m_cloakAlpha = static_cast<float>(frameDt() * kCloakRiseRate + m_cloakAlpha);
    else
        m_cloakAlpha = static_cast<float>(m_cloakAlpha - frameDt() * kCloakFallRate);
    const X87 floor = static_cast<X87>(kCloakFloor) + m_cloakFloorBonus;
    X87 alpha;
    if (floor > m_cloakAlpha)
        alpha = floor;
    else if (m_cloakAlpha > kCloakCeiling)
        alpha = kCloakCeiling;
    else
        alpha = m_cloakAlpha;
    m_cloakAlpha = static_cast<float>(alpha);
    if (!(alpha < kZero) && !(alpha > kOne)) {
        rs.mask |= MaterialRenderState::kAlphaSet;
        rs.alpha = static_cast<float>(alpha);
    }
    m_node->setRenderState(rs); // slot 15
}

// MA 0x00106ac0 MAMover::SpawnShield: on, with a ShieldUID, the shield is
// spawned (activated), attached to this mover, placed 2/3 of its radius
// above the body without rotation, given the radius and made non-static; the
// defense is on. Off (or without a ShieldUID), the first MAEffectShield below
// this mover is marked for deletion and the defense is off.
void MAMover::spawnShield(bool on) {
    if (!on || m_shieldUid == 0) {
        MoeEntity* shield = m_library->findFirstOfClass(*this, classId("MAEffectShield")); // MA 0x0006bdc0
        if (shield != nullptr) {
            m_moverFlags &= ~mf::DefenseOn;
            shield->setPendingDelete(true);
        }
        return;
    }
    MoeEntity* shield = World::get().spawnTemplate(m_library, m_shieldUid, true, true, true);
    if (shield == nullptr)
        return;
    // The terrain entity is looked up under the library's root, and the
    // answer dropped.
    if (MoeEntity* root = m_library->root())
        (void)m_library->findFirstOfClass(*root, classId("MATerrain"));
    shield->attachTo(this, true); // MA 0x00070bc0
    MACorporal* s = asCorporal(shield);
    engine::MoePhysicsBody* theirs = s ? s->physicsBody() : nullptr;
    if (theirs != nullptr && m_body != nullptr) { // OpenMA: a shield not ported yet has neither
        const Vec3 at = m_body->state().position;
        theirs->state().position =
            Vec3{at.x, static_cast<float>(static_cast<X87>(m_shieldRadius) * kShieldHeight + at.y), at.z};
        theirs->state().setAngles(Vec3{0.0f, 0.0f, 0.0f});
    }
    if (shield->isKindOf(classId("MAEffectShield"))) // OpenMA: the original writes +0x230 of any class
        static_cast<MAEffectShield*>(shield)->setRadius(m_shieldRadius); // +0x230
    if (s != nullptr)
        s->setCorporalFlags(s->corporalFlags() & ~corporal_flag::StaticModel);
    m_moverFlags |= mf::DefenseOn;
}

// MA 0x00106bf0: on, the node's render state is set again as it is and the
// pulse starts at 1, falling; off (when on), the node's scale bit (0x80)
// cleared. The defense bit follows.
void MAMover::setJammer(bool on) {
    if (!on) {
        if ((m_moverFlags & mf::DefenseOn) && m_node != nullptr) { // OpenMA: the node, see kNoModelNote
            MaterialRenderState rs = m_node->renderState();
            rs.mask &= ~0x80u;
            m_node->setRenderState(rs);
        }
    } else {
        if (m_node != nullptr) { // OpenMA: see kNoModelNote
            MaterialRenderState rs = m_node->renderState();
            m_node->setRenderState(rs);
        }
        m_jammerPulse = 1.0f;
        m_jammerRising = false;
    }
    m_moverFlags = on ? (m_moverFlags | mf::DefenseOn) : (m_moverFlags & ~mf::DefenseOn);
}

// MA 0x00106cc0 MAMover::UpdateJammerPulse: while the jammer is on, the pulse
// runs between 0.2 and 5 at 5/s, turning at each end, and the node gets it
// as its scale (mask bit 0x80) when not negative.
void MAMover::updateJammerPulse() {
    if (!(m_moverFlags & mf::DefenseOn))
        return;
    if (m_node == nullptr) // OpenMA: see kNoModelNote
        return;
    MaterialRenderState rs = m_node->renderState();
    const X87 step = frameDt() * kJammerRate;
    m_jammerPulse = static_cast<float>(m_jammerRising ? step + m_jammerPulse : m_jammerPulse - step);
    if (m_jammerPulse <= kJammerLow) {
        m_jammerPulse = kJammerLow;
        m_jammerRising = true;
    } else if (m_jammerPulse >= kJammerHigh) {
        m_jammerPulse = kJammerHigh;
        m_jammerRising = false;
    }
    if (!(m_jammerPulse < kZero)) {
        rs.mask |= 0x80u;
        rs.scale = m_jammerPulse;
    }
    m_node->setRenderState(rs);
}

// MA 0x00106db0 MAMover::PlayDefensePowerUpSound: the cloak's or the
// jammer's power-up event; the warning may play again.
void MAMover::playDefensePowerUpSound() {
    const char* name = nullptr;
    switch (m_defenseType) {
    case defense_type::NullSignature:
        name = "Wpn-Def-NullSig-PwrUp";
        break;
    case defense_type::TargetJammer:
        name = "Wpn-Def-TargetJam-PwrUp";
        break;
    default:
        return;
    }
    ChatterBox::get()->playEvent(name, this, false); // MA 0x000d2220, 0x000d2060
    m_moverFlags &= ~mf::PowerDownPlayed;
}

// MA 0x00106e00 MAMover::PlayDefensePowerDownSound
void MAMover::playDefensePowerDownSound() {
    m_moverFlags |= mf::PowerDownPlayed;
    switch (m_defenseType) {
    case defense_type::NullSignature:
        ChatterBox::get()->playEvent(("Wpn-Def-NullSig-PwrDown"), this, false); // MA 0x000d2220, 0x000d2060
        return;
    case defense_type::TargetJammer:
        ChatterBox::get()->playEvent(("Wpn-Def-TargetJam-PwrDown"), this, false); // MA 0x000d2220, 0x000d2060
        return;
    default:
        return;
    }
}

// MA 0x00106e60 MAMover::IsDefenseAboutToExpire
bool MAMover::isDefenseAboutToExpire() const {
    if (m_defenseType != defense_type::NullSignature && m_defenseType != defense_type::TargetJammer)
        return false;
    const float warning = m_defenseType == defense_type::NullSignature ? kCloakWarning : kJammerWarning;
    return static_cast<X87>(m_defenseEndTime) - warning < gameTime();
}

// MA 0x00106ec0: for a shield, cloak or jammer, the time left (rounded) as a
// fraction of the duration while on, 1 less it as a fraction of the recharge
// while recharging, 1 when neither; with no time left 0 while on and 1
// otherwise; a zero duration gives 1 and a zero recharge 0. The AMS (3)
// answers the loadout's charge of group 4 (MA 0x000e61a0); anything else 0.
X87 MAMover::defenseMeter() {
    switch (m_defenseType) {
    case defense_type::Ams:
        return groupC56b0(4);
    case defense_type::Shield:
    case defense_type::NullSignature:
    case defense_type::TargetJammer:
        break;
    default:
        return 0.0f; // MA 0x002e83ac
    }
    const X87 remaining = static_cast<X87>(m_defenseEndTime) - gameTime();
    const float left = static_cast<float>(remaining);
    if (!(remaining > 0.0f))
        return (m_moverFlags & mf::DefenseOn) ? 0.0f : 1.0f;
    if (m_moverFlags & mf::DefenseOn) {
        if (m_defenseDuration == 0.0f)
            return 1.0f; // MA 0x002e8dc0
        return static_cast<X87>(left) / m_defenseDuration;
    }
    if (m_moverFlags & mf::Recharging) {
        if (m_defenseRechargeTime == 0.0f)
            return 0.0f;
        return 1.0f - static_cast<X87>(left) / m_defenseRechargeTime;
    }
    return 1.0f;
}

// MA 0x00107170: on, the node is drawn additive without z writes (blend
// mode 3, mask bits 0x2 and 0x100), the alpha starts at 5 (the next update
// clamps it) and the lights hide; off (when on), the blend bits are cleared
// and the lights show. The defense bit follows.
void MAMover::setCloak(bool on) {
    if (on) {
        if (m_node != nullptr) { // OpenMA: see kNoModelNote
            MaterialRenderState rs = m_node->renderState();
            rs.bits = (rs.bits & ~0x410u) | 0xcu;
            rs.mask |= 0x102u;
            m_node->setRenderState(rs);
        }
        m_cloakAlpha = 5.0f;
        if (m_node != nullptr)
            hideLightsWhileCloaked(m_node, true);
    } else if ((m_moverFlags & mf::DefenseOn) && m_node != nullptr) {
        MaterialRenderState rs = m_node->renderState();
        rs.mask &= ~0x2u;
        rs.bits &= ~0x1cu;
        m_node->setRenderState(rs);
        hideLightsWhileCloaked(m_node, false);
    }
    m_moverFlags = on ? (m_moverFlags | mf::DefenseOn) : (m_moverFlags & ~mf::DefenseOn);
}

// MA 0x00107270 MAMover::UpdateDefense: with a duration above 0, a finished
// recharge clears its bit; an active defense warns once before its end and
// is switched off (slot 43 with false, false) after it, which ends the
// update. Then the cloak's or the jammer's frame.
void MAMover::updateDefense() {
    if (m_defenseDuration > 0.0f) {
        if (m_moverFlags & mf::Recharging) {
            if (gameTime() > m_defenseEndTime)
                m_moverFlags &= ~mf::Recharging;
        } else if (m_moverFlags & mf::DefenseOn) {
            if (!(m_moverFlags & mf::PowerDownPlayed) && isDefenseAboutToExpire())
                playDefensePowerDownSound();
            if (gameTime() > m_defenseEndTime) {
                setDefense(false, false);
                return;
            }
        }
    }
    switch (m_defenseType) {
    case defense_type::NullSignature:
        updateCloak();
        return;
    case defense_type::TargetJammer:
        updateJammerPulse();
        return;
    default:
        return;
    }
}

// MA 0x00107320 (named MAMover::DeactivateDefense): nothing in the editor's
// mode. A local change in a network game is reported (MA 0x000c72d0). A
// recharging defense plays "Wpn-TooFast-Defensive" (so does switching on one
// already on); a mover without hit points changes nothing. Off: recharging
// until now + the recharge time. On: the power-up sound, on until now + the
// duration. Then the shield, the cloak or the jammer follows.
void MAMover::setDefense(bool on, bool remote) {
    if (MoeEntityLibrary::editorMode()) // 0x00368630
        return;
    if (!remote && GameOptions::get().isMultiplayer())
        World::get().netSendDefense(this, on);
    if (m_moverFlags & mf::Recharging) {
        ChatterBox::get()->playEvent(("Wpn-TooFast-Defensive"), this,
                                     false); // MA 0x000d2220, 0x000d2060 // MA 0x00300778
        return;
    }
    if (m_hitPoints <= 0)
        return;
    if (!on) {
        m_moverFlags |= mf::Recharging;
        m_defenseEndTime = static_cast<float>(gameTime() + m_defenseRechargeTime);
    } else {
        if (m_moverFlags & mf::DefenseOn) {
            ChatterBox::get()->playEvent(("Wpn-TooFast-Defensive"), this, false); // MA 0x000d2220, 0x000d2060
            return;
        }
        playDefensePowerUpSound();
        m_defenseEndTime = static_cast<float>(gameTime() + m_defenseDuration);
    }
    switch (m_defenseType) {
    case defense_type::Shield:
        spawnShield(on);
        return;
    case defense_type::NullSignature:
        setCloak(on);
        return;
    case defense_type::TargetJammer:
        setJammer(on);
        return;
    default:
        return;
    }
}

} // namespace ma::game
