#pragma once

// MAActionAI (MoeClassInfo 0x0034d50c, 0x80 bytes, vtables 0x0030d898,
// 0x0030d88c at +0x20, 0x0030d884 at +0x24; ai.md 3.3): enables or disables
// the members of a set and an entity: a spawner (MASpawner::SetEnabled), a
// mover's AI (its slot-42 object's +0x84 "AI Enabled") or a trigger
// (MATrigger::SetEnabled). The most common action of the retail levels.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionAI : public MAAction {
public:
    // MA 0x0016ae30 (unnamed; the constructor), inlined in MA 0x0016b0f0:
    // MAAction's, both UIDs 0, disable, and flag 0x8.
    MAActionAI();
    // MA 0x0016b0f0 MAActionAI::Create (0x80 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016ae60 (scalar deleting), MA 0x0016acd0 (the destructor)
    ~MAActionAI() override;
    // slot 2 (+0x08) MA 0x0016b3e0 (named maybe_MAActionAI::PostLoad):
    // MoeEntity's answer, then a named entity ("AI Entity is not found in
    // current database") and a named set ("AI enable/disable set does not
    // exist") must exist.
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x0016ad40: "Action - Entity Enable/Disable".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016acf0 MAActionAI::CopyFrom: the set, the flag
    // and the entity unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016acc0 MAActionAI::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016af80 MAActionAI::Execute: each member of the
    // set, then the entity, is switched (Apply below).
    void perform(engine::MoeEntity* source) override;

    // The switch both halves of Execute inline (OpenMA: Apply): a spawner is
    // enabled or disabled; else a mover's AI object (slot 42), when it has
    // one whose flag differs, takes the flag; else a trigger is enabled or
    // disabled.
    void apply(engine::MoeEntity* target);

    // +0x20 slot 0: MA 0x0016b1d0 MAActionAI::SaveProperties (AISet uint32,
    // EnableAI int32, ActionEntity uint32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016b480 MAActionAI::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t setUid() const { return m_setUid; }
    void setSetUid(std::uint32_t uid) { m_setUid = uid; }
    std::uint32_t entityUid() const { return m_entityUid; }
    void setEntityUid(std::uint32_t uid) { m_entityUid = uid; }
    bool enable() const { return m_enable; }
    void setEnable(bool on) { m_enable = on; }

protected:
    std::uint32_t m_setUid = 0;    // +0x74 AISet
    std::uint32_t m_entityUid = 0; // +0x78 ActionEntity
    bool m_enable = false;         // +0x7c EnableAI
};

} // namespace ma::game
