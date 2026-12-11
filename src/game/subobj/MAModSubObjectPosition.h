#pragma once

// MAModSubObjectPosition (MoeClassInfo 0x0034d180, 0x11c bytes, vtables
// 0x0030b178, 0x0030b170 at +0x20, 0x0030b168 at +0x24, the node listener
// 0x0030b160 at +0xc4; local/re/maps/subobj.md 5.7): moves the bound node to
// its original local position plus an offset and a random amount per axis,
// once after each activation or, with Loop, every frame. It has no time
// window. (Three instances in the shipped trees, none in Mission01.)

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectPosition : public MAModSubObject {
public:
    // MA 0x0015a400 MAModSubObjectPosition::MAModSubObjectPosition:
    // MAModSubObject's; offset and random ranges 0, no loop, the original
    // position to capture, not played, no delay. (The original position
    // itself is left as it is: 0 here.)
    MAModSubObjectPosition();
    // MA 0x0015a920 MAModSubObjectPosition::Create (0x11c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0015a490 (scalar deleting), MA 0x0015a140 (the
    // destructor); the listener's slot 0 MA 0x0015a3f0.
    ~MAModSubObjectPosition() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4: MA 0x00122450, "MAModSubObject" (inherited).
    // slot 9 (+0x24) MA 0x0015a170 MAModSubObjectPosition::Reset: the
    // parent's; then not played. True.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x0015a330 (unnamed): the offset, the original
    // position, both random ranges, Loop and Played (whatever keepIdentity
    // says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0015a130 MAModSubObjectPosition::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0015a320 (unnamed): "Position Offset - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50, the default help text (inherited).
    // slot 23 (+0x5c) MA 0x0015a7f0 MAModSubObjectPosition::Update: with a
    // bound node, its local position is captured the first time; then, when
    // not played yet or with Loop, played, and the node goes to offset +
    // original + RandFloatRange(RandMax, RandMin) per axis (the game's
    // MT19937). True. (No time window.)
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x0015a9d0 MAModSubObjectPosition::SaveProperties
    // (Position, OriginalPosition, RandMin, RandMax, vec3; Loop, Played,
    // int32; Delay from the schedule's StartTime, uint32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0015ae60 MAModSubObjectPosition::LoadProperties:
    // the same keys (Delay into +0x114), the parent's, and then a non-zero
    // Delay becomes StartTime with TimingFlags bit 0.
    bool loadProperties(const moe::PropertyBag& bag) override;

    const Vec3& offset() const { return m_offset; }
    const Vec3& originalPosition() const { return m_originalPosition; }
    const Vec3& randMax() const { return m_randMax; }
    const Vec3& randMin() const { return m_randMin; }
    bool loop() const { return m_loop; }
    bool captureOriginal() const { return m_captureOriginal; }
    bool played() const { return m_played; }
    std::uint32_t delay() const { return m_delay; }

protected:
    Vec3 m_offset{};                // +0xe0 (key Position)
    Vec3 m_originalPosition{};      // +0xec (key OriginalPosition; not set by the constructor)
    Vec3 m_randMax{};               // +0xf8 (key RandMax)
    Vec3 m_randMin{};               // +0x104 (key RandMin)
    bool m_loop = false;            // +0x110 (key Loop)
    bool m_captureOriginal = true;  // +0x111
    bool m_played = false;          // +0x112 (key Played)
    std::uint32_t m_delay = 0;      // +0x114 (key Delay; moved into StartTime at load)
    std::uint32_t m_unknown118 = 0; // +0x118 (0; no reader found)
};

} // namespace ma::game
