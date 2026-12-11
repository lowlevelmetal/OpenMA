#pragma once

// MAModSubObjectBlink (MoeClassInfo 0x0034d2b4, 0x100 bytes, vtables
// 0x0030c118 with 30 slots, 0x0030c110 at +0x20, 0x0030c108 at +0x24 and the
// node listener 0x0030c100 at +0xc4; local/re/maps/subobj.md 5.7): blinks
// its bound node (beacons, warning lights). After a wait of Offset plus a
// random part of RandOffset milliseconds, counted from its first update, the
// node is shown for On and hidden for Off milliseconds in turn (with its
// children). It ignores its time window: the gate (ShouldRun) alone decides
// whether it runs.
//
// The editor slots 16-18 (MA 0x00161940 DeclareAttributes, 0x00161be0
// SetAttribute, 0x00161cc0 GetAttribute) are not ported.

#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectBlink : public MAModSubObject {
public:
    // MA 0x00161890 MAModSubObjectBlink::MAModSubObjectBlink:
    // MAModSubObject's; off, not on when disabled, Off and On 2500 ms, the
    // offsets, wait and times 0.
    MAModSubObjectBlink();
    // MA 0x00161a90 MAModSubObjectBlink::Create (0x100 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00161b40 (scalar deleting), MA 0x00161900 (the destructor:
    // MAModSubObject's); the listener's slot 0 MA 0x00161a80.
    ~MAModSubObjectBlink() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x00161930 (unnamed): "MAModSubObjectBlink".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00161b60 MAModSubObjectBlink::Reset: the parent's
    // (false stops); off, no start, no toggle yet, the wait Offset plus
    // RandMod(RandOffset) of the game RNG (0 when RandOffset is 0; the RNG is
    // asked for first in any case), and the bound node hidden with its
    // children. True.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x00161a10 (unnamed): Off, On, Offset, RandOffset
    // and BlinkOnWhenDisabled (whatever keepIdentity says), then the
    // parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00161880 MAModSubObjectBlink::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00161a00 (unnamed): "Blink - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 (inherited).
    // slot 23 (+0x5c) MA 0x00161d80 MAModSubObjectBlink::Update: the first
    // call records the start (the game time; a time of 0 records nothing);
    // nothing until `wait` ms have passed since the start; then the state
    // toggles when it has been on for more than On ms or off for more than
    // Off ms since the last toggle, and the node is shown or hidden with its
    // children. Unsigned millisecond arithmetic. True; no time window.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x00161e10 MAModSubObjectBlink::SaveProperties
    // ("Blink Off Time", "Blink On Time", "Blink Offset", "Blink Rand Offset"
    // uint32; "BlinkOnWhenDisabled" int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00162150 MAModSubObjectBlink::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    bool on() const { return m_on; }
    bool onWhenDisabled() const { return m_onWhenDisabled; }
    std::uint32_t offTime() const { return m_offTime; }
    std::uint32_t onTime() const { return m_onTime; }
    std::uint32_t lastToggle() const { return m_lastToggle; }
    std::uint32_t randOffset() const { return m_randOffset; }
    std::uint32_t offset() const { return m_offset; }
    std::uint32_t wait() const { return m_wait; }
    std::uint32_t firstTime() const { return m_firstTime; }

protected:
    bool m_on = false;              // +0xe0
    bool m_onWhenDisabled = false;  // +0xe1 (key BlinkOnWhenDisabled; no run-time reader)
    std::uint32_t m_offTime = 2500; // +0xe4 (ms)
    std::uint32_t m_onTime = 2500;  // +0xe8 (ms)
    std::uint32_t m_lastToggle = 0; // +0xec (game ms)
    std::uint32_t m_randOffset = 0; // +0xf0 (ms)
    std::uint32_t m_offset = 0;     // +0xf4 (ms)
    std::uint32_t m_wait = 0;       // +0xf8 (ms)
    std::uint32_t m_firstTime = 0;  // +0xfc (game ms of the first update)
};

} // namespace ma::game
