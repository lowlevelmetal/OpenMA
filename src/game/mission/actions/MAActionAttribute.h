#pragma once

// MAActionAttribute (MoeClassInfo 0x0034d624, 0x84 bytes, vtables 0x0030e188,
// 0x0030e180 at +0x20, 0x0030e178 at +0x24; objects.md 7, 10): changes a
// fixed gameplay attribute of an entity, of the members of a set, or of the
// entity that set the performing trigger off. The attribute is an enum
// (Modifier), not a reflected name:
//
//   0 Accuracy      a mover's base accuracy += delta (clamped 0..100)
//   1 Engage Radius a mover's engagement radius = delta
//   2 Heat          a mech's heat += delta * frame step, clamped 0..capacity
//   3 Invulnerable  an entity's Indestructible = delta != 0
//   4 JumpJet       a mech's slot 47 (delta != 0)
//   5 Defense       a mover's slot 43 (delta != 0, 0)
//   6 Loadout Upgrade Lvl (2 or 3)  a corporal's weapon groups refilled to
//                   delta - 1 (only for a delta of exactly 2.0 or 3.0)
//   7 Infinite Ammo (Cur Upgrade Lvl)  a corporal's weapon groups reset

#include "core/X87.h"
#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionAttribute : public MAAction {
public:
    // MA 0x0016e600 (unnamed; the constructor), inlined in MA 0x0016ea10:
    // MAAction's, the four fields 0 and flag 0x8.
    MAActionAttribute();
    // MA 0x0016ea10 MAActionAttribute::Create (0x84 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016e640 (scalar deleting), MA 0x0016e430 (the destructor)
    ~MAActionAttribute() override;
    // slot 2 (+0x08) MA 0x0016ee60 (named maybe_MAActionAttribute::PostLoad):
    // MoeEntity's answer, then a named entity ("Attribute Entity is not found
    // in current database") and a named set ("Attribute set is not found in
    // current database") must exist, and modifier 6 needs a delta of exactly
    // 2.0 or 3.0 ("Minimum Weapon Upgrade Level must be set to 2 or 3!").
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x0016e4a0: "Action Attribute".
    const char* typeName() const override;
    // slot 12 (+0x30) MA 0x00169a00 (shared with MAActionRemoveEntity): the
    // set and the entity UID follow the replacement, then MoeEntity's.
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x0016e450 MAActionAttribute::CopyFrom: the four
    // fields unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016e420 MAActionAttribute::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016eb00 MAActionAttribute::Execute: the entity and
    // the set are looked up; the entity gets the change, then each member of
    // the set. Without either, a trigger source's triggering entity gets it,
    // or, when that entity is a set, each of its members.
    void perform(engine::MoeEntity* source) override;

    // MA 0x0016e7a0 (unnamed; OpenMA: Apply(entity)): the change of the
    // table above on one entity, when it is of the class the modifier needs.
    void apply(engine::MoeEntity* entity);
    // The heat modifier 2 hands MAMech::SetHeat: float(frameDt * delta +
    // heat) clamped to 0..capacity with the original's compares (OpenMA: a
    // function of its own, for the tests).
    static float heatAfter(X87 frameDt, float delta, float heat, float capacity);

    // +0x20 slot 0: MA 0x0016ebc0 MAActionAttribute::SaveProperties
    // (ActionSet, ActionEntity, Modifier uint32; ModifierDelta float).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016ef40 MAActionAttribute::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t setUid() const { return m_setUid; }
    void setSetUid(std::uint32_t uid) { m_setUid = uid; }
    std::uint32_t entityUid() const { return m_entityUid; }
    void setEntityUid(std::uint32_t uid) { m_entityUid = uid; }
    std::uint32_t modifier() const { return m_modifier; }
    void setModifier(std::uint32_t modifier) { m_modifier = modifier; }
    float delta() const { return m_delta; }
    void setDelta(float delta) { m_delta = delta; }

protected:
    std::uint32_t m_setUid = 0;    // +0x74 ActionSet
    std::uint32_t m_entityUid = 0; // +0x78 ActionEntity
    std::uint32_t m_modifier = 0;  // +0x7c Modifier (0..7)
    float m_delta = 0.0f;          // +0x80 ModifierDelta
};

} // namespace ma::game
