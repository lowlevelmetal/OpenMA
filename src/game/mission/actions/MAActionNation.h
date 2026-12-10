#pragma once

// MAActionNation (MoeClassInfo 0x0034d41c, 0x84 bytes, vtables 0x0030d150,
// 0x0030d148 at +0x20, 0x0030d140 at +0x24): changes the nation (MAEntity
// +0x90) of the members of a set and of an entity: to its own nation, or to
// the nation of the entity that set the performing trigger off.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionNation : public MAAction {
public:
    // MA 0x00168050 (unnamed; the constructor), inlined in MA 0x001681f0:
    // MAAction's, the four fields 0 and flag 0x8.
    MAActionNation();
    // MA 0x001681f0 MAActionNation::Create (0x84 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00168090 (scalar deleting), MA 0x00167e40 (the destructor)
    ~MAActionNation() override;
    // slot 2 (+0x08) MA 0x00168710 (named maybe_MAActionNation::PostLoad):
    // MoeEntity's answer (MA 0x00070e90), then a named entity must exist
    // ("Nation entity is not found in current database"), then a named set
    // ("Nation set does not exist").
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x00167eb0: "Action - Nation Set".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00167e60 MAActionNation::CopyFrom: the four
    // fields unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00167e30 MAActionNation::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00168600 MAActionNation::Execute: the nation is
    // the own one, or with m_bUseTriggerNation set and a trigger as the
    // source the triggering entity's when it is an MAEntity; then each
    // member of the set that is an MAEntity, then the entity when it is one,
    // takes it (SetEntityNation).
    void perform(engine::MoeEntity* source) override;

    // MA 0x001682d0 (unnamed; OpenMA: SetEntityNation(entity, nation)): a
    // player stands for its vehicle when it has one; MAGameState's tracked
    // list gains the entity's UID when the new nation is a side (neither 0
    // nor 5, MA 0x00107430) and forgets it when the old one was
    // (MAGameState::ForgetEntity); then +0x90 = nation. (MAGameState::Get
    // always answers the singleton, so the list is always kept.)
    static void setEntityNation(engine::MoeEntity* entity, std::int32_t nation);

    // +0x20 slot 0: MA 0x00168360 MAActionNation::SaveProperties (AISet,
    // ActionEntity uint32; Nation, m_bUseTriggerNation int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001687b0 MAActionNation::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t setUid() const { return m_setUid; }
    void setSetUid(std::uint32_t uid) { m_setUid = uid; }
    std::uint32_t entityUid() const { return m_entityUid; }
    void setEntityUid(std::uint32_t uid) { m_entityUid = uid; }
    std::int32_t nation() const { return m_nation; }
    void setNation(std::int32_t nation) { m_nation = nation; }
    bool useTriggerNation() const { return m_useTriggerNation; }
    void setUseTriggerNation(bool on) { m_useTriggerNation = on; }

protected:
    std::uint32_t m_setUid = 0;      // +0x74 AISet
    std::uint32_t m_entityUid = 0;   // +0x78 ActionEntity
    std::int32_t m_nation = 0;       // +0x7c Nation
    bool m_useTriggerNation = false; // +0x80 m_bUseTriggerNation
};

} // namespace ma::game
