#pragma once

// MAModSubObjectState (MoeClassInfo 0x0034d1fc, 0xe4 bytes, vtables
// 0x0030b820, 0x0030b818 at +0x20, 0x0030b810 at +0x24, the node listener
// 0x0030b808 at +0xc4; local/re/maps/subobj.md 5.4): a passive tag on a node
// of a model. It does nothing each frame; other classes walk the corporal's
// modifier tree for the tags whose SubObjState bits they want and use the
// node the tag binds (slot 29): the aim point (MACorporal::FindTargetNode),
// the torso twist node of a 'Mech, a turret's or tank's heading and pitch
// nodes, the 'Mech armour locations and the barrels of the weapon bays.

#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectState : public MAModSubObject {
public:
    // The SubObjState bits (+0xe0).
    static constexpr std::uint32_t kTrackHeading = 0x1;
    static constexpr std::uint32_t kTrackPitch = 0x2;
    static constexpr std::uint32_t kFloorNode = 0x400; // no reader found
    static constexpr std::uint32_t kTorso = 0x800;
    static constexpr std::uint32_t kLeftLeg = 0x1000;
    static constexpr std::uint32_t kRightLeg = 0x2000;
    static constexpr std::uint32_t kLeftArm = 0x4000;
    static constexpr std::uint32_t kRightArm = 0x8000;
    static constexpr std::uint32_t kTargetNode = 0x200000;
    // The number of weapon bays WeaponBayBit knows (0..12).
    static constexpr std::uint32_t kWeaponBays = 13;

    // MA 0x0015d530 (unnamed; the constructor, also inlined in Create):
    // MAModSubObject's; no bits.
    MAModSubObjectState();
    // MA 0x0015d8a0 MAModSubObjectState::Create (0xe4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0015d980 MAModSubObjectState::`scalar deleting dtor', MA
    // 0x0015d580 (the destructor); the listener's slot 0 MA 0x0015d890.
    ~MAModSubObjectState() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x0015d5b0 (unnamed): "SubObject State".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00011b30: nothing (no gate, no work).
    void update(std::uint32_t dtMs) override;
    // slot 9: MA 0x00143510 MAModSubObject::ResetShared (the parent's Reset,
    // inherited). slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared
    // (inherited).
    // slot 14 (+0x38) MA 0x0015d830 MAModSubObjectState::CopyFrom: the bits
    // (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0015d520 MAModSubObjectState::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0015d820 (unnamed): "State - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x0015d570 (unnamed): "Set game specifc values to a
    // sub object" (sic).
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00011690: true (nothing to do).
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x00120940 (the message's type read; inherited).

    // +0x20 slot 0: MA 0x0015dc30 MAModSubObjectState::SaveProperties
    // (SubObjState, uint32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0015dd10 MAModSubObjectState::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x0015d870 MAModSubObjectState::WeaponBayBit(bay): the bit of
    // weapon bay 0..12 (0x4..0x200 for bays 0-7, 0x10000..0x100000 for bays
    // 8-12; the table 0x0034d224), 0 for any other bay.
    static std::uint32_t weaponBayBit(std::uint32_t bay);

    std::uint32_t subObjState() const { return m_subObjState; }
    void setSubObjState(std::uint32_t bits) { m_subObjState = bits; }

protected:
    std::uint32_t m_subObjState = 0; // +0xe0 (key SubObjState)
};

} // namespace ma::game
