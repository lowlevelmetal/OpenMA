#pragma once

// MAActionNewZone (MoeClassInfo 0x0034d5fc, 0x80 bytes, vtables 0x0030e100,
// 0x0030e0f4 at +0x20, 0x0030e0ec at +0x24; ai.md 3.3): changes level to
// another .wdf ("Next Mission"), carrying the first player's vehicle over
// (Game::RequestLevelChange, executed at the end of the frame). No retail
// level holds one.

#include "game/mission/actions/MAAction.h"

#include <string>

namespace ma::game {

class MAActionNewZone : public MAAction {
public:
    // MA 0x0016dfb0 MAActionNewZone::MAActionNewZone: MAAction's, an empty
    // name and flag 0x8.
    MAActionNewZone();
    // MA 0x0016e110 MAActionNewZone::Create (0x80 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016e1c0 (scalar deleting), MA 0x0016e020 (the destructor)
    ~MAActionNewZone() override;
    // slot 4 (+0x10) MA 0x0016df00: "Action New Zone".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016e1e0 MAActionNewZone::CopyFrom: the name
    // whatever keepIdentity says, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016ded0 MAActionNewZone::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016e080 MAActionNewZone::Execute: when player 0
    // (PlayerList::GetPlayer(0, null)) has a vehicle, a level change to the
    // name (a copy of its characters up to the first NUL) carrying that
    // vehicle is requested.
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x0016e290 MAActionNewZone::SaveProperties
    // (NextMission, a string of the whole STL string, MA 0x0002c950).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016e340 MAActionNewZone::LoadProperties (up to the
    // first NUL).
    bool loadProperties(const moe::PropertyBag& bag) override;

    const std::string& nextMission() const { return m_nextMission; }
    void setNextMission(const std::string& path) { m_nextMission = path; }

protected:
    std::string m_nextMission; // +0x74 NextMission (a .wdf path)
};

} // namespace ma::game
