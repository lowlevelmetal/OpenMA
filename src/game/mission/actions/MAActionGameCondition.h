#pragma once

// MAActionGameCondition (MoeClassInfo 0x0034d55c, 0x84 bytes, vtables
// 0x0030dc08, 0x0030dc00 at +0x20, 0x0030dbf8 at +0x24; ai.md 3.3): ends the
// mission: the game options' condition (GameOptions +0x11c) becomes failure
// (1), success (2) or done (3, multiplayer).

#include "game/mission/actions/MAAction.h"

#include <string>

namespace ma::game {

class MAActionGameCondition : public MAAction {
public:
    // MA 0x0016c1a0 MAActionGameCondition::MAActionGameCondition: MAAction's,
    // no condition, an empty string and flag 0x8.
    MAActionGameCondition();
    // MA 0x0016c270 MAActionGameCondition::Create (0x84 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016c320 (scalar deleting), MA 0x0016c210 (the destructor)
    ~MAActionGameCondition() override;
    // slot 4 (+0x10) MA 0x0016c040: "Action - Game Conditions".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016c000 MAActionGameCondition::CopyFrom: the
    // condition whatever keepIdentity says, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016bff0 MAActionGameCondition::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016c0f0 MAActionGameCondition::Execute:
    // GameOptions::Get() +0x11c = condition (through MA 0x00216f80, an ICF
    // "+0x11c" setter).
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x0016c340 MAActionGameCondition::SaveProperties
    // (GameCondition, int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016c420 MAActionGameCondition::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::int32_t condition() const { return m_condition; }
    void setCondition(std::int32_t condition) { m_condition = condition; }

protected:
    std::int32_t m_condition = 0; // +0x74 GameCondition
    std::string m_unused78;       // +0x78 (empty; no reader or writer found)
};

} // namespace ma::game
