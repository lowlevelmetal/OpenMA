#pragma once

// MAActionLights (MoeClassInfo 0x0034d584, 0x7c bytes, vtables 0x0030dc90,
// 0x0030dc88 at +0x20, 0x0030dc80 at +0x24): switches the lights of the
// corporals of a set. No retail level holds one. (The body without a
// function the analysis lists at 0x0016c509 is the NOP padding after
// GetClassInfo, not code.)

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionLights : public MAAction {
public:
    // MA 0x0016c6c0 (unnamed; the constructor), inlined in MA 0x0016c840:
    // MAAction's, flag 0x8, no set and action 2.
    MAActionLights();
    // MA 0x0016c840 MAActionLights::Create (0x7c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016c700 (scalar deleting), MA 0x0016c510 (the destructor)
    ~MAActionLights() override;
    // slot 2 (+0x08) MA 0x0016caa0 (named maybe_MAActionLights::PostLoad):
    // MoeEntity's answer, then a named set must exist ("Light set does not
    // exist").
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x0016c570: "Lights".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016c530 MAActionLights::CopyFrom: the set and the
    // action unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016c500 MAActionLights::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016c7e0 MAActionLights::Execute: each member of
    // the set gets the action (ApplyLightAction).
    void perform(engine::MoeEntity* source) override;

    // MA 0x0016c650 (unnamed; OpenMA: ApplyLightAction(entity, action)): on a
    // corporal, action 0 and 1 SetLightsDisabled(false / true), 2 and 3
    // SetLightsOn(false / true); other actions do nothing. (The editor's
    // choice list names 1 "Disable Light", 2 "Light On" and 3 "Light Off":
    // the code turns the lights off for 2 and on for 3.)
    static void applyLightAction(engine::MoeEntity* entity, std::int32_t action);

    // +0x20 slot 0: MA 0x0016c920 MAActionLights::SaveProperties (LightSet
    // uint32, LightAction int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016cb00 MAActionLights::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t setUid() const { return m_setUid; }
    void setSetUid(std::uint32_t uid) { m_setUid = uid; }
    std::int32_t action() const { return m_action; }
    void setAction(std::int32_t action) { m_action = action; }

protected:
    std::uint32_t m_setUid = 0; // +0x74 LightSet
    std::int32_t m_action = 2;  // +0x78 LightAction
};

} // namespace ma::game
