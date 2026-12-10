#pragma once

// MAActionMissionVariableSet (MoeClassInfo 0x0034d46c, 0x7c bytes, vtables
// 0x0030d3e0, 0x0030d3d4 at +0x20, 0x0030d3cc at +0x24): sets one of the 30
// mission variables (the byte array 0x388670 the triggers test, which
// MARoot loads and saves; unit G27).

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionMissionVariableSet : public MAAction {
public:
    // MA 0x001692f0 (unnamed; the constructor), inlined in MA 0x00169410:
    // MAAction's and flag 0x8. The fields are left unset (OpenMA: 0, false).
    MAActionMissionVariableSet();
    // MA 0x00169410 MAActionMissionVariableSet::Create (0x7c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00169320 (scalar deleting), MA 0x00169170 (the destructor)
    ~MAActionMissionVariableSet() override;
    // slot 4 (+0x10) MA 0x001691d0: "Action - Set Mission Variable".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00169190 MAActionMissionVariableSet::CopyFrom: the
    // variable and the state whatever keepIdentity says, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00169160 MAActionMissionVariableSet::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001692d0 MAActionMissionVariableSet::Execute: a
    // variable in 0..29 takes the state.
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x001694e0 MAActionMissionVariableSet::SaveProperties
    // (MissionVariableSet, VariableState; int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00169660 MAActionMissionVariableSet::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::int32_t variable() const { return m_variable; }
    void setVariable(std::int32_t variable) { m_variable = variable; }
    bool state() const { return m_state; }
    void setState(bool state) { m_state = state; }

protected:
    std::int32_t m_variable = 0; // +0x74 MissionVariableSet
    bool m_state = false;        // +0x78 VariableState
};

} // namespace ma::game
