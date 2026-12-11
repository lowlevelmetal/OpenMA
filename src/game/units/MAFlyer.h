#pragma once

// MAFlyer, the helicopters, planes and drop ships (MoeClassInfo 0x0034c628,
// 0x448 bytes, primary vtable 0x00301fa8 with 48 slots, scene node observer
// 0x00301f8c at +0x98, message receiver 0x00301f94 at +0x24, property
// interface 0x00301f9c at +0x20; unit G10, local/re/maps/mech.md 9, ai.md
// 2.1 and 2.4): an MAMover with gravity off (its body turns in all three
// angles) steered by its MAFlyerAIBrain (+0x1e4, unit G11). A helicopter
// pitches forward, banks into its turns, hovers with a slow bob and holds
// the height its brain chose; a plane banks while airborne. Destroyed, a
// flyer does not swap to its wreck at once: it keeps the destroyed message
// (+0x3d8), falls under a stronger gravity with its nose down, and hands the
// message to MACorporal::OnMessage when it lands or hits a building (which
// it damages).
//
// Slots it keeps from MAMover: 0, 5, 6, 8, 11-13, 15, 19, 22-35, 37-40, 43,
// 46. Slot 2 is MA 0x001378e0 and slot 10 MA 0x001286f0 (see MAPerson.h):
// inherited. Slots 16-18 (MA 0x00111400 DeclareAttributes, 0x001117e0
// SetAttribute, 0x00111940 GetAttribute) are the editor's and not ported.
// The receiver's slot 1 is MoeEntity's.

#include "game/mech/MAMessages.h"
#include "game/mech/MAMover.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAFlyer : public MAMover {
public:
    // MA 0x001115f0 MAFlyer::MAFlyer: see the members; the brain (MA
    // 0x0018ca70, unit G11); the destroyed message built empty (MA
    // 0x00186ed0); MoeEntity's flag 0x8 set; collision type 2.
    MAFlyer();
    // MA 0x001122e0 MAFlyer::Create (0x448 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00301fa8 ------------------------------------------------
    // slot 1 (+0x04) MA 0x001116f0 MAFlyer::ScalarDeletingDtor, MA 0x00111370
    // (the destructor: the destroyed message's, the brain's MA 0x0018ca60,
    // MAMover's).
    ~MAFlyer() override;
    // slot 3 (+0x0c) MA 0x00137910: false without a parent, else MAMover's.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00111510: "Flyer".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00112110 MAFlyer::Update: see the definition.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00111710 MAFlyer::Activate
    bool activate() override;
    // slot 14 (+0x38) MA 0x00111520 MAFlyer::CopyFrom
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00111360 MAFlyer::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00137980: MACorporal's, then true.
    bool syncModelToBody(std::uint32_t dtMs) override;
    // slot 36 (+0x90) MA 0x001115a0 (unnamed; OpenMA:
    // MAFlyer::GetTargetPoint): the node's world position; false without a
    // node.
    bool getTargetPoint(Vec3& out) override;
    // slot 41 (+0xa4) MA 0x00111a80 MAFlyer::PostDamage
    void postDamage(const engine::MoeMsg& msg) override;
    // slot 42 (+0xa8) MA 0x001113f0 (MATurret, MATank and MAVehicle share
    // it): the brain (+0x1e4).
    MAAIBrain* brain() override { return m_brain.get(); }
    // slot 44 (+0xb0) MA 0x00112190 (OpenMA: MAFlyer::SetTurn)(fraction,
    // unused): in the air and not steering to an angle, the body's yaw turn
    // percent ftol(fraction * 100) (clamped).
    void setTurn(float fraction, float unused) override;
    // slot 45 (+0xb4) MA 0x00112200 (OpenMA: MAFlyer::SetThrottle)(fraction):
    // the same with the throttle percent.
    void setThrottle(float fraction) override;
    // slot 47 (+0xbc) MA 0x00112270 (OpenMA: MAFlyer::SetClimb)(value): not
    // steering to an angle, the free velocity becomes (0, value * 10, 0). The
    // flyer controller's lateral input (MA 0x00184740, unit G03).
    virtual void setClimb(float value);

    // --- message receiver (+0x24, vtable 0x00301f94) -----------------------------
    // slot 0 MA 0x00112560 (unnamed; OpenMA: MAFlyer::OnMessage): a destroyed
    // message (0x66) starts the crash; any other goes to MACorporal's.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x00301f9c) ---------------------------
    // slot 0 MA 0x00112590 MAFlyer::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00112b60 MAFlyer::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x00301f8c) --------------------------
    // slot 0 MA 0x001115e0 (the thunk to the deleting destructor).

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00111c10 (named maybe_MAFlyer::UpdateFlight; OpenMA:
    // MAFlyer::UpdateHelicopter): see the definition.
    void updateHelicopter();
    // MA 0x00111f40 (unnamed; OpenMA: MAFlyer::UpdatePlane)
    void updatePlane();
    // MA 0x00112390 (unnamed; OpenMA: MAFlyer::StartCrash)(msg): the
    // destroyed message kept, see the definition.
    void startCrash(const engine::MoeMsg& msg);

    // --- fields --------------------------------------------------------------------
    float flyerEngageRadius() const { return m_flyerEngageRadius; }
    bool isHelicopter() const { return m_isHelicopter; }
    float bobPhase() const { return m_bobPhase; }
    const Vec3& bobCentre() const { return m_bobCentre; }
    bool bobbing() const { return m_bobbing; }
    float maxHeight() const { return m_maxHeight; }
    float defaultHeight() const { return m_defaultHeight; }
    bool isDropShip() const { return m_isDropShip; }
    bool isPlane() const { return m_isPlane; }
    bool slowToFire() const { return m_slowToFire; }
    float maxFireSpeed() const { return m_maxFireSpeed; }
    float atSpeedTime() const { return m_atSpeedTime; }
    const MADestroyedMsg& crashMessage() const { return m_crashMsg; }
    bool crashing() const { return m_crashing; }
    // +0x447, +0x446, +0x445, as MAActionDropShip::Execute (MA 0x00167580,
    // unit G29) writes them: the drop ship's take-off, landing and crash
    // orders (read by its brain's states, units G11 and G42).
    void setDropShipOrders(bool takeOff, bool land, bool crash) {
        m_orderTakeOff = takeOff;
        m_orderLand = land;
        m_orderCrash = crash;
    }
    bool orderTakeOff() const { return m_orderTakeOff; }
    bool orderLand() const { return m_orderLand; }
    bool orderCrash() const { return m_orderCrash; }

protected:
    // +0x1e4: the MAFlyerAIBrain (embedded in the original; unit G11 owns the
    // class, null while it is pending).
    std::unique_ptr<MAAIBrain> m_brain;
    float m_flyerEngageRadius = 100.0f; // +0x3a8 EngageRadius (MAMover's +0x1a0 takes it when 0)
    bool m_isHelicopter = false;        // +0x3ac IsHelicopter
    float m_bobPhase = 0.0f;            // +0x3b0 the hover bob's phase (radians)
    Vec3 m_bobCentre;                   // +0x3b4 the position the hover bobs about
    bool m_bobbing = false;             // +0x3c0
    float m_maxHeight = 30.0f;          // +0x3c4 MaxHeight (above the terrain; the brain's)
    float m_defaultHeight = 15.0f;      // +0x3c8 DefaultHeight (the brain's)
    bool m_isDropShip = false;          // +0x3cc IsDropShip
    bool m_isPlane = false;             // +0x3cd IsPlane
    bool m_slowToFire = false;          // +0x3ce SlowToFire
    float m_maxFireSpeed = 0.0f;        // +0x3d0 MaxFireSpeed
    float m_atSpeedTime = 0.01f;        // +0x3d4 AtSpeedTime
    // +0x3d8: the destroyed message kept for the landing (MADestroyedMsg(0, 0)
    // until the flyer is destroyed).
    MADestroyedMsg m_crashMsg{static_cast<engine::MoeMsgReceiver*>(nullptr), nullptr};
    bool m_crashing = false;     // +0x444
    bool m_orderCrash = false;   // +0x445 (not set by the constructor)
    bool m_orderLand = false;    // +0x446
    bool m_orderTakeOff = false; // +0x447
};

// The entity as an MAFlyer: null when it is none.
MAFlyer* asFlyer(engine::MoeEntity* entity);

} // namespace ma::game
