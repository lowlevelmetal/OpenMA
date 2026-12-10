#pragma once

// MAActionSwitchModel (MoeClassInfo 0x0034d37c, 0x80 bytes, vtables
// 0x0030cbc0, 0x0030cbb4 at +0x20, 0x0030cbac at +0x24): selects a child of
// a corporal's switch node (a model with variants): a fixed index, or the
// team index of the source's nation. No retail level holds one.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionSwitchModel : public MAAction {
public:
    // MA 0x00165df0 (unnamed; the constructor), inlined in MA 0x00165fc0:
    // MAAction's, the three fields 0 and flag 0x8.
    MAActionSwitchModel();
    // MA 0x00165fc0 MAActionSwitchModel::Create (0x80 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00165e20 (scalar deleting), MA 0x00165cd0 (the destructor)
    ~MAActionSwitchModel() override;
    // slot 4 (+0x10) MA 0x00165d40: "Action - Switch Model".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00165cf0 MAActionSwitchModel::CopyFrom: the three
    // fields unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00165cc0 MAActionSwitchModel::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00165f40 MAActionSwitchModel::Execute: the index
    // is the own one, or with m_bUseNation set and an MAEntity source the
    // team index of the source's nation (Nation::ToTeamIndex); the entity
    // (FindByUID) must be a corporal whose scene node (+0xa8) is a basic
    // switch (type 7), which then selects the index.
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x001660a0 MAActionSwitchModel::SaveProperties
    // (m_nEntityID uint32, m_nSwitchIndex and m_bUseNation int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001662b0 MAActionSwitchModel::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t entityUid() const { return m_entityUid; }
    void setEntityUid(std::uint32_t uid) { m_entityUid = uid; }
    std::int32_t switchIndex() const { return m_switchIndex; }
    void setSwitchIndex(std::int32_t index) { m_switchIndex = index; }
    std::int32_t useNation() const { return m_useNation; }
    void setUseNation(std::int32_t on) { m_useNation = on; }

protected:
    std::uint32_t m_entityUid = 0;  // +0x74 m_nEntityID
    std::int32_t m_switchIndex = 0; // +0x78 m_nSwitchIndex
    std::int32_t m_useNation = 0;   // +0x7c m_bUseNation (kept as an int)
};

} // namespace ma::game
