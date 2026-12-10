#pragma once

// MALevelChange (MoeClassInfo 0x0034d904, 0xb8 bytes, primary vtable
// 0x003102a8 with 26 slots, property interface 0x0031029c, message receiver
// 0x00310294; unit G27, local/re/maps/gameobj.md 10): a point that requests
// the next mission (NextMission, carrying the vehicle along) when the
// player's vehicle comes within ChangeRadius of it. No shipped level holds
// one (the split missions use MAActionNewZone).
//
// Slots it keeps: 2 MA 0x00179cc0 (G21, MAEntity's Validate), 3 MA
// 0x00131af0 ("true"), 10 MA 0x0017b690 (a jump to the no-op MA 0x00124670),
// 11 MA 0x001433e0 ("true"), 24 and 25 MADummyObj's; the receiver's slot 0 MA
// 0x00131b00 (G19) is MoeEntity's HandleMessage. Slots 16-18 (MA 0x0017b6b0,
// 0x0017ba70, 0x0017b730) are the editor's.

#include "game/entity/MADummyObj.h"

#include <memory>
#include <string>

namespace ma::game {

class MALevelChange : public MADummyObj {
public:
    // MA 0x0017b8a0 MALevelChange::MALevelChange: radius 5, no next mission,
    // no vehicle; flag 0x8 cleared, 0x500 set.
    MALevelChange();
    // MA 0x0017b9a0 MALevelChange::Create (0xb8 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0017ba50 MALevelChange::ScalarDeletingDtor, MA
    // 0x0017b930 (the destructor).
    ~MALevelChange() override;
    // slot 4 (+0x10) MA 0x0017b6a0: "Level Change Trigger".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0017b790 MALevelChange::Update: with a vehicle, when
    // FastLength3 of (position - the vehicle's body position), each
    // difference rounded to float, is below the radius, Game::RequestLevelChange
    // (NextMission, the vehicle); then MA 0x00124720 (MAEntity's Update).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x0017b880 (named maybe_MALevelChange::Activate):
    // MAEntity's (MA 0x00122280), then the vehicle is found (MA 0x0017b830);
    // true whether or not it is.
    bool activate() override;
    // slot 14 (+0x38) MA 0x0017bb00 MALevelChange::CopyFrom: the radius and the
    // next mission, whatever keepIdentity says; then MADummyObj's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0017b680 MALevelChange::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0 MA 0x0017bb60 MALevelChange::SaveProperties: RadiusChange
    // (float), NextMission (string), then MADummyObj's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1 MA 0x0017bcc0 MALevelChange::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x0017b830 (unnamed; OpenMA: MALevelChange::FindVehicle): the parent
    // of the library's first MAInput (post-order from the root) is the
    // vehicle watched; false without a root or an MAInput.
    bool findVehicle();

    float changeRadius() const { return m_changeRadius; }
    void setChangeRadius(float r) { m_changeRadius = r; }
    const std::string& nextMission() const { return m_nextMission; }
    void setNextMission(const std::string& name) { m_nextMission = name; }
    engine::MoeEntity* vehicle() const { return m_vehicle; }
    void setVehicle(engine::MoeEntity* vehicle) { m_vehicle = vehicle; }

protected:
    float m_changeRadius = 5.0f;            // +0xa4 RadiusChange
    std::string m_nextMission;              // +0xa8 NextMission
    engine::MoeEntity* m_vehicle = nullptr; // +0xb4 the vehicle watched (not owned)
};

} // namespace ma::game
