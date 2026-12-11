#pragma once

// MAModSubObjectScale (MoeClassInfo 0x0034d258, 0x144 bytes, vtables
// 0x0030bbf0, 0x0030bbe8 at +0x20, 0x0030bbe0 at +0x24, the node listener
// 0x0030bbd8 at +0xc4; local/re/maps/subobj.md 5.7): scales the bound node
// over time. Each frame of its time window each axis steps by ScaleDelta per
// second (StepClamp) up to MaxScale and down to MinScale's x (all three axes
// use MinScale.x as their minimum, as the original does); once all three are
// at a bound the signs turn (PingPong) or the scale restarts from the node's
// original scale (Loop). With UseRandomModifier a random amount is added per
// axis. Growing fireballs, shrinking debris, pulsing lights.

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectScale : public MAModSubObject {
public:
    // MA 0x0015e1b0 MAModSubObjectScale::MAModSubObjectScale:
    // MAModSubObject's; the scale, MaxScale, MinScale and the signs 1.0 per
    // axis, no speed or random amount, the original scale to capture, no
    // flags, no delay. (The original scale itself is left as it is: 0 here.)
    MAModSubObjectScale();
    // MA 0x0015e7a0 MAModSubObjectScale::Create (0x144 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0015e280 (scalar deleting), MA 0x0015de10 (the
    // destructor); the listener's slot 0 MA 0x0015e1a0.
    ~MAModSubObjectScale() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4: MA 0x00122450, "MAModSubObject" (inherited).
    // slot 9 (+0x24) MA 0x0015de50 MAModSubObjectScale::Reset: the parent's;
    // then a restart pending. True.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x0015e0b0 MAModSubObjectScale::CopyFrom: without
    // keepIdentity the bounds, speeds, signs, random amounts and flags; then
    // the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0015de00 MAModSubObjectScale::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0015e0a0 (unnamed): "Scale - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x0015de40 (unnamed): "Scales the sub object over
    // time".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x0015e850 MAModSubObjectScale::Update: inside the
    // time window, with a bound node: the node's scale is captured the first
    // time; a pending restart gives the node (and the scale) the original;
    // each axis steps (StepClamp, minimum MinScale.x); all three at a bound:
    // the signs turn (PingPong) or the scale restarts (Loop); the node gets
    // the scale (+ RandFloat(RandomModifier) per axis). True.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x0015ea60 MAModSubObjectScale::SaveProperties
    // (MinScale, MaxScale, ScaleDelta, vec3; Delay from the schedule's
    // StartTime, uint32; PingPong, Loop, int32; CurSign, RandomModifier,
    // vec3; UseRandomModifier, int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0015f020 MAModSubObjectScale::LoadProperties: the
    // same keys (Delay into +0x128), the parent's, and then a non-zero Delay
    // becomes StartTime with TimingFlags bit 0.
    bool loadProperties(const moe::PropertyBag& bag) override;

    const Vec3& scale() const { return m_scale; }
    const Vec3& maxScale() const { return m_maxScale; }
    const Vec3& minScale() const { return m_minScale; }
    const Vec3& scaleDelta() const { return m_scaleDelta; }
    const Vec3& originalScale() const { return m_originalScale; }
    const Vec3& randomModifier() const { return m_randomModifier; }
    std::uint32_t delay() const { return m_delay; }
    bool captureOriginal() const { return m_captureOriginal; }
    bool pingPong() const { return m_pingPong; }
    bool loop() const { return m_loop; }
    bool useRandom() const { return m_useRandom; }
    bool resetPending() const { return m_resetPending; }
    const Vec3& curSign() const { return m_curSign; }

protected:
    Vec3 m_scale{1.0f, 1.0f, 1.0f};    // +0xe0
    Vec3 m_maxScale{1.0f, 1.0f, 1.0f}; // +0xec (key MaxScale)
    Vec3 m_minScale{1.0f, 1.0f, 1.0f}; // +0xf8 (key MinScale; only x is used)
    Vec3 m_scaleDelta{};               // +0x104 (key ScaleDelta, per second)
    Vec3 m_originalScale{};            // +0x110 (not set by the constructor)
    Vec3 m_randomModifier{};           // +0x11c (key RandomModifier)
    std::uint32_t m_delay = 0;         // +0x128 (key Delay; moved into StartTime at load)
    std::uint32_t m_unknown12c = 0;    // +0x12c (not set by the constructor; no reader found)
    bool m_captureOriginal = true;     // +0x130
    bool m_pingPong = false;           // +0x131 (key PingPong)
    bool m_loop = false;               // +0x132 (key Loop)
    bool m_useRandom = false;          // +0x133 (key UseRandomModifier)
    bool m_resetPending = false;       // +0x134
    Vec3 m_curSign{1.0f, 1.0f, 1.0f};  // +0x138 (key CurSign)
};

} // namespace ma::game
