#pragma once

// MAModSubObjPosRecoil (MoeClassInfo 0x0034d064, 0x114 bytes, vtables
// 0x00309898 with 30 slots, 0x00309890 at +0x20, 0x00309888 at +0x24 and
// the node listener 0x00309880 at +0xc4; local/re/maps/subobj.md 5.7): a
// barrel's recoil as a translation. When its corporal fires one of its
// barrels (MACorporal +0x108 bit 1 and the barrel's bit in BarrelBits), the
// bound node snaps out by SnapTo from the rest position (captured at Reset),
// at once or at SnapSpeed2 units per second along SnapTo's direction, then
// returns to the rest at SnapSpeed units per second (or at once). No retail
// .mtb file uses it.

#include "core/Vector.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjPosRecoil : public MAModSubObject {
public:
    // MA 0x00150a60 MAModSubObjPosRecoil::MAModSubObjPosRecoil:
    // MAModSubObject's; SnapTo and the rest 0, both speeds 4, SnapInstant2
    // set, no barrels, neither triggered nor recoiling.
    MAModSubObjPosRecoil();
    // MA 0x00151010 MAModSubObjPosRecoil::Create (0x114 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00150ae0 (scalar deleting), MA 0x00150780 (the destructor);
    // the listener's slot 0 MA 0x00150a50.
    ~MAModSubObjPosRecoil() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the inherited
    // Validate). slot 3: MA 0x00120790 (true, as inherited).
    // slot 4 (+0x10) MA 0x00150810 (unnamed): "SubObject Recoil Position".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001510c0 MAModSubObjPosRecoil::Tick: the parent's
    // tick (MA 0x00122570); then a triggered modifier snaps out (SnapOut);
    // otherwise, while ShouldRun says no and the node is out, it returns:
    // with SnapInstant1 to the rest at once, else by SnapSpeed * frameDt
    // along -SnapTo's direction until it reaches or passes the rest (MA
    // 0x00150e80); the node takes the position.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x001507b0 MAModSubObjPosRecoil::Reset: the parent's;
    // with a bound node, the rest and current positions are its position.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 11: MA 0x00011690 (true, as inherited).
    // slot 14 (+0x38) MA 0x001509c0 (unnamed; OpenMA: CopyFrom): unless
    // keepIdentity, SnapTo, both speeds, both instants and BarrelBits; then
    // the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slots 16-18: the editor's (MA 0x00150820 DeclareAttributes, 0x00150b00
    // SetAttribute, 0x00150c50 GetAttribute), not ported.
    // slot 20 (+0x50) MA 0x00150770 MAModSubObjPosRecoil::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00150990 (unnamed): "Recoil Pos - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 (the default help text, inherited).
    // slot 23 (+0x5c) MA 0x001509a0 MAModSubObjPosRecoil::Update: in the time
    // window the modifier is triggered. True either way (the window's
    // answer is not returned).
    bool isActiveNow() override;
    // slot 24 (+0x60) MA 0x00150930 MAModSubObjPosRecoil::ShouldRun: for an
    // MACorporal target, whether it fired this frame (+0x108 bit 1) with a
    // barrel whose bit (+0x10c, the barrel index) BarrelBits has; for any
    // other target (or none), MAModSubObject's gate.
    bool shouldRun() override;

    // +0x20 slot 0: MA 0x00151250 MAModSubObjPosRecoil::SaveProperties
    // (SnapTo vec3; SnapSpeed, SnapSpeed2 floats; SnapInstant1, SnapInstant2
    // bools; BarrelBits uint32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00151630 MAModSubObjPosRecoil::LoadProperties: the
    // same keys, then the parent's.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x00120940 (the message's type read, nothing done).

    // MA 0x00150e80 (named MAModSubObjPosRecoil::SignCrossed): whether the
    // dot product (f*c + e*b) + d*a (x87) is at most zero, NaN answering no.
    static bool signCrossed(float a, float b, float c, float d, float e, float f);
    // MA 0x00150ec0 MAModSubObjPosRecoil::SnapOut: the target is rest +
    // SnapTo (each sum rounded); with SnapInstant2 the node is there at once,
    // otherwise it moves by SnapSpeed2 * frameDt along SnapTo's normalized
    // direction and is there once -SnapTo . (current - target) is at most
    // zero; there, it recoils and is no longer triggered. The node takes the
    // position. True.
    bool snapOut();

    const Vec3& snapTo() const { return m_snapTo; }
    const Vec3& rest() const { return m_rest; }
    const Vec3& current() const { return m_current; }
    float snapSpeed() const { return m_snapSpeed; }
    float snapSpeed2() const { return m_snapSpeed2; }
    bool snapInstant1() const { return m_snapInstant1; }
    bool snapInstant2() const { return m_snapInstant2; }
    bool triggered() const { return m_triggered; }
    bool recoiling() const { return m_recoiling; }
    std::uint32_t barrelBits() const { return m_barrelBits; }

protected:
    Vec3 m_snapTo{};                // +0xe0 SnapTo (the offset of the recoil)
    Vec3 m_rest{};                  // +0xec the node's position at Reset
    Vec3 m_current{};               // +0xf8 (not set by the constructor; Reset sets it)
    float m_snapSpeed = 4.0f;       // +0x104 SnapSpeed (the return, units per second)
    float m_snapSpeed2 = 4.0f;      // +0x108 SnapSpeed2 (the snap out)
    bool m_snapInstant1 = false;    // +0x10c SnapInstant1 (the return at once)
    bool m_snapInstant2 = true;     // +0x10d SnapInstant2 (the snap out at once)
    bool m_triggered = false;       // +0x10e
    bool m_recoiling = false;       // +0x10f
    std::uint32_t m_barrelBits = 0; // +0x110 BarrelBits
};

} // namespace ma::game
