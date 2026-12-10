#pragma once

// MAActionNationWin (MoeClassInfo 0x0034c4f4, 0x7c bytes, vtables 0x002ffe90,
// 0x002ffe84 at +0x20, 0x002ffe7c at +0x24): names the nation that wins the
// game (the static 0x388b18 the end-of-mission screen and the network game
// read): its own, or the nation of the entity that set the performing
// trigger off. No retail level holds one.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionNationWin : public MAAction {
public:
    // MA 0x001046b0 (unnamed; the constructor), inlined in MA 0x001047d0:
    // MAAction's and flag 0x8. The fields are left unset (OpenMA: 0, false).
    MAActionNationWin();
    // MA 0x001047d0 MAActionNationWin::Create (0x7c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x001046e0 (scalar deleting), MA 0x001044a0 (the destructor)
    ~MAActionNationWin() override;
    // slot 4 (+0x10) MA 0x00104510: "Action - Nation Win".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x001044d0 MAActionNationWin::CopyFrom: the nation
    // and the flag unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00104490 MAActionNationWin::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00104640 MAActionNationWin::Execute: unless the
    // flag is set and the source is a trigger, the winner is the own nation;
    // otherwise the triggering entity's nation (+0x90) when it is an
    // MAEntity, and nothing changes without one.
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x001048a0 MAActionNationWin::SaveProperties
    // (m_nWinNation, m_bUseTriggerNation; int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00104a20 MAActionNationWin::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::int32_t nation() const { return m_nation; }
    void setNation(std::int32_t nation) { m_nation = nation; }
    bool useTriggerNation() const { return m_useTriggerNation; }
    void setUseTriggerNation(bool on) { m_useTriggerNation = on; }

    // 0x388b18: the winning nation (0 until an action names one).
    static std::int32_t winningNation();
    static void setWinningNation(std::int32_t nation);

protected:
    std::int32_t m_nation = 0;       // +0x74 m_nWinNation
    bool m_useTriggerNation = false; // +0x78 m_bUseTriggerNation
};

} // namespace ma::game
