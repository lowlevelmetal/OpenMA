#pragma once

// MAActionDropShip (MoeClassInfo 0x0034d3f4, 0x7c bytes, vtables 0x0030cf80,
// 0x0030cf78 at +0x20, 0x0030cf70 at +0x24): orders a drop ship (an MAFlyer,
// unit G10) to take off, land or crash by copying three flags into it.

#include "game/mission/actions/MAAction.h"

namespace ma::game {

class MAActionDropShip : public MAAction {
public:
    // MA 0x001675d0 (unnamed; the constructor), inlined in MA 0x00167780:
    // MAAction's and flag 0x8. The fields are left unset (OpenMA: 0, false).
    MAActionDropShip();
    // MA 0x00167780 MAActionDropShip::Create (0x7c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00167610 (scalar deleting), MA 0x00167440 (the destructor)
    ~MAActionDropShip() override;
    // slot 2 (+0x08) MA 0x00167b00 (named maybe_MAActionDropShip::PostLoad):
    // MoeEntity's answer (MA 0x00070e90), then a named entity must exist
    // ("DropShip Entity is not found in current database").
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x001674b0: "Action - DropShip TakeOff/Land".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00167460 MAActionDropShip::CopyFrom: the three
    // flags and the entity unless keepIdentity, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00167430 MAActionDropShip::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00167580 MAActionDropShip::Execute: the entity
    // (FindByUID), when it is an MAFlyer, takes the take-off flag at +0x447,
    // the landing flag at +0x446 and the crash flag at +0x445.
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x00167860 MAActionDropShip::SaveProperties (TakeOff,
    // Land, Crash int32; ActionEntity uint32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00167b60 MAActionDropShip::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t entityUid() const { return m_entityUid; }
    void setEntityUid(std::uint32_t uid) { m_entityUid = uid; }
    bool takeOff() const { return m_takeOff; }
    bool land() const { return m_land; }
    bool crash() const { return m_crash; }
    void setOrders(bool takeOff, bool land, bool crash) {
        m_takeOff = takeOff;
        m_land = land;
        m_crash = crash;
    }

protected:
    std::uint32_t m_entityUid = 0; // +0x74 ActionEntity
    bool m_takeOff = false;        // +0x78 TakeOff
    bool m_land = false;           // +0x79 Land
    bool m_crash = false;          // +0x7a Crash
};

} // namespace ma::game
