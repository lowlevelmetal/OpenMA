#pragma once

// MAElemental, a walker driven from a pad for testing (MoeClassInfo
// 0x0034cc08, 0x208 bytes, primary vtable 0x003066a8 with 47 slots, scene
// node observer 0x00306690 at +0x98, message receiver 0x00306698 at +0x24,
// property interface 0x003066a0 at +0x20; unit G10, local/re/maps/mech.md 9,
// input.md 6): an MAMover without a brain. Input messages sent to it drive
// its body straight from a pad (the debug drive, MA 0x00137a70, unit G03);
// its model stands, walks or runs by its speed. Nothing in the retail data
// sends it input messages.
//
// Slots it keeps from MAMover: 0, 5, 6, 8, 11-13, 15, 19, 22-29, 31-46. Slot
// 2 is MA 0x001378e0 and slot 10 MA 0x001286f0 (see MAPerson.h): inherited.
// Slots 16-18 (MA 0x00137930 DeclareAttributes, 0x00137950, 0x00137960) are
// the editor's and not ported. The receiver's slot 1 is MoeEntity's.

#include "game/mech/MAMover.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

class MAElemental : public MAMover {
public:
    // MA 0x001379d0 MAElemental::MAElemental: MAMover's; MoeEntity's flag 0x8
    // set; the thresholds 0.05, 0.3 (and 0.6), state 0, four speeds 1;
    // collision type 2.
    MAElemental();
    // MA 0x00137c50 MAElemental::Create (0x208 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x003066a8 ------------------------------------------------
    // slot 1 (+0x04) MA 0x00137a50 (scalar deleting), MA 0x00137880 (the
    // destructor: MAMover's).
    ~MAElemental() override;
    // slot 3 (+0x0c) MA 0x00137910: false without a parent, else MAMover's.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00137900: "Elemental".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00137970: MAMover's UpdateDefense, then
    // MACorporal's Update (MAMover's Update inlined; no brain).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x001378b0: MAMover's.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00137990: MAMover's (the source's class asked and
    // the answer dropped).
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00137870 MAElemental::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00137980: MACorporal's, then true.
    bool syncModelToBody(std::uint32_t dtMs) override;
    // slot 30 (+0x78) MA 0x00137d00 (unnamed; OpenMA:
    // MAElemental::UpdateAnimation): see the definition.
    void updateAfterStep(std::uint32_t dtMs) override;

    // --- message receiver (+0x24, vtable 0x00306698) -----------------------------
    // slot 0 MA 0x00137c20 (unnamed; OpenMA: MAElemental::OnMessage):
    // MACorporal's, then an input message (0x67) drives the body (MA
    // 0x00137a70, the debug drive).
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x003066a0) ---------------------------
    // slot 0 MA 0x001378c0 (named MAElemental::SaveProperties) and slot 1 MA
    // 0x001378d0: jumps to MAMover's (inherited).

    // --- scene node observer (+0x98, vtable 0x00306690) --------------------------
    // slot 0 MA 0x001379c0 (the thunk to the deleting destructor).

    // --- fields --------------------------------------------------------------------
    float walkThreshold() const { return m_walkThreshold; }
    // +0x1e8: also the debug drive's throttle scale.
    float runThreshold() const { return m_runThreshold; }
    std::int32_t animState() const { return m_animState; }
    float animRate(std::int32_t state) const { return m_animRates[static_cast<std::size_t>(state)]; }

protected:
    float m_walkThreshold = 0.05f;  // +0x1e4 the speed fraction above which it walks
    float m_runThreshold = 0.3f;    // +0x1e8 ... above which it runs
    float m_unknown1ec = 0.6f;      // +0x1ec (no reader found)
    std::uint32_t m_unknown1f0 = 0; // +0x1f0 (not set by the constructor; no reader found)
    std::int32_t m_animState = 0;   // +0x1f4 0 stand, 1 walk, 3 run
    // +0x1f8: each animation's speed (stand, walk, walk fast, run).
    std::array<float, 4> m_animRates{1.0f, 1.0f, 1.0f, 1.0f};
};

// The entity as an MAElemental: null when it is none.
MAElemental* asElemental(engine::MoeEntity* entity);
const MAElemental* asElemental(const engine::MoeEntity* entity);

} // namespace ma::game
