#pragma once

// MAVehicle, the soft vehicles: trucks, jeeps, civilian cars (MoeClassInfo
// 0x0034cca0, 0x3fc bytes, primary vtable 0x00306d10 with 47 slots, scene
// node observer 0x00306cf4 at +0x98, message receiver 0x00306cfc at +0x24,
// property interface 0x00306d04 at +0x20; unit G10, local/re/maps/mech.md 9,
// ai.md 2.1 and 2.4): an MAMover that follows the ground's slope, steered by
// its MAVehicleAIBrain (+0x1e4, unit G11). A 'Mech that destroys a kickable
// one kicks it: it keeps the destroyed message (+0x38c), flies off along the
// 'Mech's velocity (turned by up to 45 degrees either way) with a lift from
// the 'Mech's mass and speed, tumbling, and hands the message to
// MACorporal::OnMessage when it lands or hits a building (which it damages).
//
// Slots it keeps from MAMover: 0, 5, 6, 8, 11-13, 15, 19, 21-37, 39, 40,
// 43-46. Slot 2 is MA 0x001378e0 and slot 10 MA 0x001286f0 (see MAPerson.h):
// inherited. Slots 16-18 (MA 0x0013afb0 DeclareAttributes, 0x0013b160
// SetAttribute, 0x0013b1b0 GetAttribute) are the editor's and not ported.
// The receiver's slot 1 is MoeEntity's.

#include "game/mech/MAMessages.h"
#include "game/mech/MAMover.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAVehicle : public MAMover {
public:
    // MA 0x0013b090 MAVehicle::MAVehicle: MAMover's; the brain (MA
    // 0x00190e90, unit G11); the destroyed message built empty; the
    // corporal's flags 0x1800 and MoeEntity's 0x8 set; kickable; collision
    // type 2.
    MAVehicle();
    // MA 0x0013b420 MAVehicle::Create (0x3fc bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00306d10 ------------------------------------------------
    // slot 1 (+0x04) MA 0x0013b140 MAVehicle::ScalarDeletingDtor, MA 0x0013aef0
    // (the destructor: the message's, the brain's MA 0x00190e30, MAMover's).
    ~MAVehicle() override;
    // slot 3 (+0x0c) MA 0x00137910: false without a parent, else MAMover's.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x0013b010: "Vehicle".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0013b1f0 MAVehicle::Update: MAMover's, the brain
    // (slot 6); a kicked vehicle back on the ground, not dying, hands its
    // kept message to MACorporal::OnMessage.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x0013af70 (named maybe_MAVehicle::Activate):
    // MAMover's, the brain attaches, the corporal's flags 0x8000040.
    bool activate() override;
    // slot 14 (+0x38) MA 0x0013b040 MAVehicle::CopyFrom
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0013aee0 MAVehicle::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 38 (+0x98) MA 0x0013b020: the sender read (and dropped), then
    // MAMover's.
    void preDamage(const engine::MoeMsg& msg) override;
    // slot 41 (+0xa4) MA 0x0013b250 MAVehicle::PostDamage
    void postDamage(const engine::MoeMsg& msg) override;
    // slot 42 (+0xa8) MA 0x001113f0: the brain (+0x1e4).
    MAAIBrain* brain() override { return m_brain.get(); }

    // --- message receiver (+0x24, vtable 0x00306cfc) -----------------------------
    // slot 0 MA 0x0013b7d0 (unnamed; OpenMA: MAVehicle::OnMessage): a
    // destroyed message (0x66) to OnDestroyedMessage, any other to
    // MACorporal's.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x00306d04) ---------------------------
    // slot 0 MA 0x0013b800 MAVehicle::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0013b8e0 MAVehicle::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x00306cf4) --------------------------
    // slot 0 MA 0x0013b080 (the thunk to the deleting destructor).

    // --- non-virtual -------------------------------------------------------------
    // MA 0x0013b4d0 MAVehicle::OnDestroyedMessage: see the definition.
    void onDestroyedMessage(const engine::MoeMsg& msg);

    // --- fields --------------------------------------------------------------------
    const MADestroyedMsg& kickMessage() const { return m_kickMsg; }
    bool kicked() const { return m_kicked; }
    bool mechKickable() const { return m_mechKickable; }

protected:
    // +0x1e4: the MAVehicleAIBrain (embedded in the original; unit G11 owns
    // the class, null while it is pending).
    std::unique_ptr<MAAIBrain> m_brain;
    // +0x38c: the destroyed message kept for the landing (MADestroyedMsg(0, 0)
    // until a 'Mech kicks the vehicle).
    MADestroyedMsg m_kickMsg{static_cast<engine::MoeMsgReceiver*>(nullptr), nullptr};
    bool m_kicked = false;      // +0x3f8 (not set by the constructor)
    bool m_mechKickable = true; // +0x3f9 MechKickable
};

// The entity as an MAVehicle: null when it is none.
MAVehicle* asVehicle(engine::MoeEntity* entity);

} // namespace ma::game
