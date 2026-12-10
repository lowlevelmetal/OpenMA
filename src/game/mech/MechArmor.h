#pragma once

// MechArmor, the location armour of a 'Mech (0x7c bytes at MAMech +0x1e4,
// constructor MA 0x00104bb0; unit G07, local/re/maps/mech.md 6.2): the mech
// it belongs to and six locations, each with a maximum, current hit points,
// a percentage, the bit its MAModSubObjectState modifiers carry for it and a
// lock. The front torso takes every hit in full; a random limb takes it too
// for AI mechs (and for network legs); a destroyed arm is cut off the model
// and dropped as a limb corporal.
//
// | location      | node mask |
// | 0 front torso | 0x800     |
// | 1 back torso  | 0x800     |
// | 2 left leg    | 0x1000    |
// | 3 right leg   | 0x2000    |
// | 4 left arm    | 0x4000    |
// | 5 right arm   | 0x8000    |

#include <array>
#include <cstdint>

namespace ma::engine {
class MoeEntity;
class MoeMsg;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MACorporal;

// One location (0x14 bytes). Both functions sit at the start of the AI
// brains' address range, which the plan files with unit G11; only MechArmor
// calls them, so they are ported here (the plan's rules give them to G07).
struct ArmorLocation {
    // MA 0x00189ed0 ArmorLocation::ArmorLocation: 1 of 1 hit points (100%),
    // no node mask, damage taken (the member initialisers below).
    std::int32_t maxHitPoints = 1; // +0x00
    std::int32_t hitPoints = 1;    // +0x04
    std::int32_t percent = 100;    // +0x08
    std::uint32_t nodeMask = 0;    // +0x0c (set by MechArmor's constructor)
    bool ignoresDamage = false;    // +0x10 (ArmorLocation::Damage skips a location with it set)

    // MA 0x00189ef0 ArmorLocation::Damage(amount): false for a location that
    // ignores damage; otherwise the hit points drop by the amount (32-bit
    // wrap), stop at 0, the percentage follows, and true.
    bool damage(std::int32_t amount);
};

class MechArmor {
public:
    enum Location : std::int32_t {
        FrontTorso = 0,
        BackTorso = 1,
        LeftLeg = 2,
        RightLeg = 3,
        LeftArm = 4,
        RightArm = 5,
        LocationCount = 6,
    };

    // MA 0x00104bb0 MechArmor::MechArmor(owner): the six locations
    // constructed, then their node masks.
    explicit MechArmor(MACorporal* owner);
    // MA 0x00104c00 MechArmor::~MechArmor: the locations' (no-op)
    // destructors.
    ~MechArmor();
    MechArmor(const MechArmor&) = delete;
    MechArmor& operator=(const MechArmor&) = delete;

    // MA 0x00104cd0 MechArmor::LocationFromNodeMask: the first of 0x800 (0),
    // 0x1000 (2), 0x2000 (3), 0x4000 (4), 0x8000 (5) set in the mask; -1 for
    // none.
    static std::int32_t locationFromNodeMask(std::uint32_t mask);
    // MA 0x00104d20 MechArmor::IsVibrationEnabled: the profile's Vibration of
    // the player whose local index is above 0 (the second player) when the
    // mech is under such an MAPlayer and its rumble is on, else the first
    // player's.
    bool isVibrationEnabled() const;
    // MA 0x00104d70 MechArmor::DamageRumble(amount): above 160 (capped at
    // 300), a rumble of amount/300 on the right motor for amount/300 * 400
    // ms, when vibration is on and the MAPlayer above the mech has a port
    // and its +0xc2 set.
    void damageRumble(std::int32_t amount);
    // MA 0x00104e00 MechArmor::SetMaxHP, MA 0x00104e30 MechArmor::SetCurHP:
    // within 0..5, the value and the percentage (hit points * 100 / maximum,
    // in 32-bit integers).
    void setMaxHitPoints(std::int32_t location, std::int32_t value);
    void setHitPoints(std::int32_t location, std::int32_t value);
    // MA 0x00104e70 MechArmor::GetMaxHP, MA 0x00104e90 MechArmor::GetPercent,
    // MA 0x00104eb0 MechArmor::GetCurHP: -1, 0 and -1 outside 0..5.
    std::int32_t maxHitPoints(std::int32_t location) const;
    std::int32_t percent(std::int32_t location) const;
    std::int32_t hitPoints(std::int32_t location) const;
    // MA 0x00104f30 MechArmor::LocationFromHitNode(node): the location of the
    // state modifier whose node is `node` or one of its ancestors (post-order
    // over the mech's tree, MA 0x00104ed0); 0 when none has a location bit,
    // -1 without a mech or a node.
    std::int32_t locationFromHitNode(engine::SceneNode* node) const;
    // MA 0x00104f80 MechArmor::IsLocationDestroyed: hit points below 1 (-1
    // outside 0..5, so destroyed).
    bool isLocationDestroyed(std::int32_t location) const;
    // MA 0x00104fb0 MechArmor::IsDestroyed: the front or the back torso below
    // 1 hit point.
    bool isDestroyed() const;
    // MA 0x00104fd0 MechArmor::DetachArm(left, parentNode): the mech's left
    // or right limb template is spawned (its tree's templates applied, the
    // mech prepares it, its tree activated), described "Left Arm" or "Right
    // Arm", attached to the mech, and its node added to `parentNode`.
    void detachArm(bool left, engine::SceneNode* parentNode);
    // MA 0x001050f0 MechArmor::DestroyArmLocation(location, node, state): for
    // an arm (4, 5) with its state modifier: the modifier's parent marked for
    // deletion, the modifiers under the arm's node removed, the limb dropped
    // (DetachArm), the arm's node tree destroyed, the mech's node rebinds its
    // bones and the loadout its weapon groups. False only without a mech or
    // its node. (`node` is not read.)
    bool destroyArmLocation(std::int32_t location, engine::SceneNode* node, engine::MoeEntity* state);
    // MA 0x001051a0 (unnamed; OpenMA: DamageLocationWith): within 0..5, a
    // location with hit points takes the damage (ArmorLocation::Damage); one
    // left at 0 is destroyed (DestroyArmLocation's answer). False otherwise.
    bool damageLocationWith(std::int32_t amount, std::int32_t location, engine::SceneNode* node,
                            engine::MoeEntity* state);
    // MA 0x00105200 (unnamed; OpenMA: SetLocationHitPoints): for a location
    // other than 0 its state modifier must be found first (false otherwise);
    // a location with hit points takes `value` and its percentage, and one
    // set to 0 is destroyed (DestroyArmLocation's answer). False otherwise.
    bool setLocationHitPoints(std::int32_t value, std::int32_t location);
    // MA 0x00105290 MechArmor::DamageLocation(amount, location): as
    // DamageLocationWith, with the location's state modifier and its node
    // found first for a location other than 0 (false when none is).
    bool damageLocation(std::int32_t amount, std::int32_t location);
    // MA 0x001052f0 MechArmor::ApplyDamage(amount, attacker, rumbleTag): see
    // the definition.
    void applyDamage(std::int32_t amount, std::int32_t attacker, std::int32_t rumbleTag);
    // MA 0x00105530 (named MAMover::PreDamageLocations; ECX is the armour,
    // MAMech::PreDamage MA 0x000f2c90 calls it): the amount and the attacker
    // of a damage message by its sender's class, the single-player
    // difficulty scale for a player's mech, then ApplyDamage(amount,
    // attacker, 1).
    void damageFromMessage(const engine::MoeMsg& msg);

    // MA 0x00104c20 MechArmor::FindLocationStateCallback(entity, location): a
    // traversal callback; the first MAModSubObjectState whose flags carry the
    // location's bit is kept (0x00388b24) and the walk stops.
    static bool findLocationStateCallback(engine::MoeEntity& entity, std::int32_t location);
    // MA 0x00104ed0 MechArmor::FindStateForHitNodeCallback(entity, node): the
    // first MAModSubObjectState with a location bit whose node is `node` or
    // one of its ancestors gives its flags (0x00388b20) and stops the walk.
    static bool findStateForHitNodeCallback(engine::MoeEntity& entity, engine::SceneNode* node);
    // MA 0x00104ca0 (unnamed; OpenMA: ApplyTemplateCB): the entity's library
    // applies its template; always true.
    static bool applyTemplateCB(engine::MoeEntity& entity);

    MACorporal* owner() const { return m_owner; }
    const ArmorLocation& location(std::int32_t i) const { return m_locations[static_cast<std::size_t>(i)]; }
    ArmorLocation& location(std::int32_t i) { return m_locations[static_cast<std::size_t>(i)]; }

    // 0x00388b24 and 0x00388b20 (the callbacks' results), for tests.
    static engine::MoeEntity* foundState();
    static std::uint32_t foundHitMask();

private:
    MACorporal* m_owner = nullptr;                          // +0x00 the MAMech
    std::array<ArmorLocation, LocationCount> m_locations{}; // +0x04
};

} // namespace ma::game
