#pragma once

// MAModSubObjectEffect (MoeClassInfo 0x0034c81c, 0x130 bytes, vtables
// 0x003036e0, 0x003036d4 at +0x20, 0x003036cc at +0x24, the node listener
// 0x003036c4 at +0xc4; local/re/maps/subobj.md 5.5, fx.md 12.3): plays a .cfx
// particle effect (smoke, fire, sparks, rain mist) attached to the bound
// node, optionally only while it rains, and optionally on and off for random
// alive and dead times. The modifier deletes itself when its effect has
// finished. The most common modifier of the shipped .mtb files.

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MAModSubObjectEffect : public MAModSubObject {
public:
    // The state bits (+0x12c).
    static constexpr std::uint32_t kStarted = 0x1;
    static constexpr std::uint32_t kStartPending = 0x2;
    static constexpr std::uint32_t kDead = 0x4;
    static constexpr std::uint32_t kAlive = 0x8;
    static constexpr std::uint32_t kRainStarted = 0x10;
    static constexpr std::uint32_t kLooping = 0x20;
    // The free physical memory below which an effect is not started.
    static constexpr std::int32_t kMinFreeMemory = 0x64000;
    // The precipitation intensity above which RainOnly effects play (0x003036c0).
    static constexpr float kRainThreshold = 0.15f;

    // MA 0x00120f40 MAModSubObjectEffect::MAModSubObjectEffect:
    // MAModSubObject's; no effect, no file, offset 0, the byte +0x104 1,
    // every other field 0.
    MAModSubObjectEffect();
    // MA 0x001210a0 MAModSubObjectEffect::Create (0x130 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00121150 MAModSubObjectEffect::`scalar deleting dtor', MA
    // 0x00121030 MAModSubObjectEffect::~MAModSubObjectEffect; the listener's
    // slot 0 MA 0x00121010.
    ~MAModSubObjectEffect() override;
    // slot 2 (+0x08) MA 0x00121170 MAModSubObjectEffect::ResolveTemplate:
    // the parent's answer (MA 0x00170970), then a named effect file must
    // exist ("Effect file '%s' does not exist").
    bool validate(void* context, std::string& error) override;
    // slot 3: MA 0x00120790 (true). +0x24 slot 0: MA 0x00120940 (the
    // message's type read, nothing done).
    // slot 4 (+0x10) MA 0x00120780 (unnamed): "MAModSubObjectEffect".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00120710 MAModSubObjectEffect::Reset: the
    // parent's; then the state cleared, the node bound (slot 29), a start
    // pending, and looping when any alive or dead time is set.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00120b70 MAModSubObjectEffect::OnRemove: an
    // enabled modifier's effect is marked stopped (in the editor, with Kill,
    // when it never started, or while the level unloads) and destroyed; then
    // the parent's.
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x00149520 MAModSubObject::PrecacheEffect.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x00121470 MAModSubObjectEffect::CopyFrom: the file,
    // offset, the StartTime copy, RainOnly, Kill and the alive/dead times
    // (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00120700 MAModSubObjectEffect::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00120960 (named MAModSubObjectEffect::GetTypeName):
    // "EFX - Node".
    const char* targetLabel() const override;
    // slot 23 (+0x5c) MA 0x00120e70 MAModSubObjectEffect::Update: inside the
    // time window, a pending start creates and attaches the effect (not
    // while less than 0x64000 bytes of memory are free: false), a RainOnly
    // effect waits for the rain and follows its intensity, the start and
    // the on/off loop run, and outside the editor a finished effect deletes
    // the modifier. True otherwise.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x00121530 MAModSubObjectEffect::SaveProperties
    // (EffectFile; Offset; StartTime from +0x108 and Delay from the
    // schedule's StartTime, uint32; RainOnly and Kill, int32; the four
    // times, uint32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00121b50 MAModSubObjectEffect::LoadProperties: the
    // same keys (Delay into +0xf4), the parent's, and then a non-zero Delay
    // becomes the schedule's StartTime with TimingFlags bit 0.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00120970 MAModSubObjectEffect::CheckRain: once the rain started
    // for this effect, true; else when precipitation is enabled, its
    // intensity above 0.15 and the rain effect on, the remembered emission
    // rate is restored, the rain marked started, and true.
    bool checkRain();
    // MA 0x001209d0 MAModSubObjectEffect::EnsureEffect: without an effect
    // and with a file, the World's resource cache instantiates it (false
    // when it cannot) and it is named after the file. True.
    bool ensureEffect();
    // MA 0x00120a20 MAModSubObjectEffect::AttachEffect: the effect is placed
    // at the offset, drifts at (2, 0, 0), its emission rate is remembered,
    // and it becomes a child of the bound node; without a node it is marked
    // stopped and destroyed.
    void attachEffect();
    // MA 0x00120ae0 MAModSubObjectEffect::StartEffect: started and alive; the
    // next toggle a random alive time from now (now without a maximum); the
    // effect starts at the offset.
    void startEffect();
    // MA 0x00120d40 MAModSubObjectEffect::UpdateLoop: past the next toggle,
    // an alive effect dies (emission 0, the next toggle a random dead time
    // from now, or now) and a dead one gets a start pending (the emission
    // restored).
    void updateLoop();
    // MA 0x00120e10 MAModSubObjectEffect::ApplyRainIntensity: the first
    // emitter of the effect's sequencer takes the intensity as its alpha
    // override, and the effect node remembers it.
    void applyRainIntensity();

    engine::SceneNode* effect() const { return m_effect; }
    const std::string& effectFile() const { return m_effectFile; }
    void setEffectFile(const std::string& file) { m_effectFile = file; }
    bool rainOnly() const { return m_rainOnly; }
    std::uint32_t delay() const { return m_delay; }
    const Vec3& offset() const { return m_offset; }
    std::uint32_t startTimeKey() const { return m_startTimeKey; }
    bool kill() const { return m_kill; }
    float emissionRate() const { return m_emissionRate; }
    std::uint32_t aliveTimeMin() const { return m_aliveTimeMin; }
    std::uint32_t aliveTimeMax() const { return m_aliveTimeMax; }
    std::uint32_t deadTimeMin() const { return m_deadTimeMin; }
    std::uint32_t deadTimeMax() const { return m_deadTimeMax; }
    std::uint32_t nextToggle() const { return m_nextToggle; }
    std::uint32_t state() const { return m_state; }

protected:
    engine::SceneNode* m_effect = nullptr; // +0xe0 (an mgFX::SceneNode)
    std::string m_effectFile;              // +0xe4
    bool m_unknownF0 = false;              // +0xf0 (0; no reader found)
    bool m_rainOnly = false;               // +0xf1
    std::uint32_t m_delay = 0;             // +0xf4 (moved into StartTime at load)
    Vec3 m_offset{};                       // +0xf8
    bool m_unknown104 = true;              // +0x104 (1; no reader found)
    std::uint32_t m_startTimeKey = 0;      // +0x108 (the StartTime key, saved and copied, not scheduled by)
    std::uint32_t m_unknown10c = 0;        // +0x10c (0; no reader found)
    bool m_kill = false;                   // +0x110 (key Kill)
    float m_emissionRate = 0.0f;           // +0x114
    std::uint32_t m_aliveTimeMin = 0;      // +0x118
    std::uint32_t m_aliveTimeMax = 0;      // +0x11c
    std::uint32_t m_deadTimeMin = 0;       // +0x120
    std::uint32_t m_deadTimeMax = 0;       // +0x124
    std::uint32_t m_nextToggle = 0;        // +0x128
    std::uint32_t m_state = 0;             // +0x12c (not set by the constructor; Reset clears it)
};

} // namespace ma::game
