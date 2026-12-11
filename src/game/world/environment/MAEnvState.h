#pragma once

// MAEnvState, a timed environment transition (MoeClassInfo 0x0034cbe0, 0x16c
// bytes, primary vtable 0x00306218 with 24 slots, property interface
// 0x0030620c at +0x20, message receiver 0x00306204 at +0x24; unit G18,
// local/re/maps/world.md 7). A child of exactly an MAEnvironment: after
// TimeToTransition seconds it moves the environment's fog, sky fog, ambient
// and directional colours, precipitation and lightning intensity towards its
// own values, each channel at the rate |target - current| / duration
// computed when it is activated, until every channel has arrived. No shipped
// level, template or MTB contains one.
//
// The rates are all zero when SkyFogChangeDuration is 0: every channel tests
// that duration instead of its own (the original's slip, kept). Only the
// red, green and blue of a colour move; its alpha stays.
//
// Slots it keeps: 0 MoeEntity's, 2 MA 0x00133f70 (MAEntity's Validate,
// ported with MAEntity), 3 MA 0x0012db10 (E15's "true" copy), 5, 6, 12, 15
// MoeEntity's, 8, 13, 19, 22 the no-ops, 10 MA 0x00124670 (a no-op), 11 the
// "true" stub, 21 MAEntity's "true", 23 MAEntity's TakeDamage; the receiver's
// slot 0 MA 0x00120500 (unit G13: MoeEntity's HandleMessage). Slots 16-18
// (MA 0x00133f90 DeclareAttributes, 0x00134b40 SetAttribute, 0x00134fd0
// GetAttribute) are the editor's and not ported.

#include "game/entity/MAEntity.h"
#include "game/world/environment/MAEnvironment.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAEnvState : public MAEntity {
public:
    // MA 0x00134390 MAEnvState::MAEnvState
    MAEnvState();
    // MA 0x00135410 MAEnvState::Create (0x16c bytes from the "Moe\MoeEntity"
    // heap in the original)
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00306218 --------------------------------------------
    // slot 1 (+0x04) MA 0x00134520 (scalar deleting), MA 0x00133f50 (the body:
    // the vtables, then MAEntity's).
    ~MAEnvState() override;
    // slot 4 (+0x10) MA 0x00134260: "Environment Transition".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00135970 MAEnvState::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x001354c0 MAEnvState::Activate: MAEntity's; then,
    // under an MAEnvironment (exactly), the six channels' rates. False
    // otherwise.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00134270 MAEnvState::CopyFrom
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00133f40 MAEnvState::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x0030620c) -------------------------
    // slot 0 MA 0x00135a60 MAEnvState::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x001368d0 MAEnvState::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual ------------------------------------------------------------
    // MA 0x00135380 MAEnvState::Approach(current, target, rate): done (true)
    // when *current already equals target; otherwise *current moves by
    // rate * frameDt (the frame step as a float) towards target without
    // passing it, and the answer is false (so a channel reports done on the
    // frame after it arrives; with rate 0 it never does).
    static bool approach(float* current, float target, float rate);

    // MA 0x00134740 ComputeFogRates, 0x001348e0 ComputeSkyFogRates, 0x00134540
    // ComputeAmbientRates, 0x00134640 ComputeDirectionalRates, 0x00134a80
    // ComputePrecipRate, 0x00134ae0 ComputeLightningRate: |target - current|
    // (rounded to a float) / the channel's duration, 0 when
    // SkyFogChangeDuration is 0.
    void computeFogRates();
    void computeSkyFogRates();
    void computeAmbientRates();
    void computeDirectionalRates();
    void computePrecipRate();
    void computeLightningRate();
    // MA 0x00135510 StepFog, 0x00135640 StepSkyFog, 0x00135770 StepAmbient,
    // 0x00135810 StepDirectional, 0x001358b0 StepPrecip, 0x00135910
    // StepLightning: the environment's values read, each moved by Approach,
    // written back (the switches copied as they are); true when every one
    // reported done.
    bool stepFog();
    bool stepSkyFog();
    bool stepAmbient();
    bool stepDirectional();
    bool stepPrecip();
    bool stepLightning();

    // --- fields -----------------------------------------------------------------
    float timeToTransition() const { return m_timeToTransition; }
    float startTime() const { return m_startTime; }
    bool active() const { return m_active; }
    bool firstPass() const { return m_firstPass; }
    EnvColour ambient() const { return m_ambient; }
    const float* ambientRates() const { return m_ambientRate; }
    float ambientDuration() const { return m_ambientDuration; }
    EnvColour directional() const { return m_directional; }
    const float* directionalRates() const { return m_directionalRate; }
    float directionalDuration() const { return m_directionalDuration; }
    bool fogOn() const { return m_fogOn; }
    float fogDuration() const { return m_fogDuration; }
    EnvColour fogColour() const { return m_fogColour; }
    const float* fogColourRates() const { return m_fogColourRate; }
    float fogStart() const { return m_fogStart; }
    float fogStartRate() const { return m_fogStartRate; }
    float fogEnd() const { return m_fogEnd; }
    float fogEndRate() const { return m_fogEndRate; }
    bool skyFogOn() const { return m_skyFogOn; }
    float skyFogDuration() const { return m_skyFogDuration; }
    EnvColour skyFogColour() const { return m_skyFogColour; }
    const float* skyFogColourRates() const { return m_skyFogColourRate; }
    float skyFogStart() const { return m_skyFogStart; }
    float skyFogStartRate() const { return m_skyFogStartRate; }
    float skyFogEnd() const { return m_skyFogEnd; }
    float skyFogEndRate() const { return m_skyFogEndRate; }
    bool precipEnable() const { return m_precipEnable; }
    float precipDuration() const { return m_precipDuration; }
    float precipIntensity() const { return m_precipIntensity; }
    float precipRate() const { return m_precipRate; }
    bool lightningEnable() const { return m_lightningEnable; }
    float lightningDuration() const { return m_lightningDuration; }
    float lightningIntensity() const { return m_lightningIntensity; }
    float lightningRate() const { return m_lightningRate; }

protected:
    // The parent, which Activate requires to be an MAEnvironment. OpenMA: null
    // when it is not one (the original reads it as one regardless).
    MAEnvironment* environment() const;
    // The rate of one channel: 0 when SkyFogChangeDuration is 0, else
    // |target - current| / duration.
    float rateOf(float target, float current, float duration) const;

    float m_timeToTransition = 0.0f;     // +0x98 TimeToTransition (seconds)
    float m_startTime = 0.0f;            // +0x9c (game time, seconds; 0 until the first update)
    bool m_active = true;                // +0xa0
    bool m_firstPass = true;             // +0xa1
    EnvColour m_ambient{};               // +0xa4 AmbientColor
    float m_ambientRate[3] = {};         // +0xb4 (red, green, blue)
    float m_ambientDuration = 10.0f;     // +0xc0 AmbientChangeDuration
    EnvColour m_directional{};           // +0xc4 DirectionalColor
    float m_directionalRate[3] = {};     // +0xd4
    float m_directionalDuration = 10.0f; // +0xe0 DirectionalChangeDuration
    bool m_fogOn = false;                // +0xe4 FogOn
    float m_fogDuration = 10.0f;         // +0xe8 FogChangeDuration
    EnvColour m_fogColour{};             // +0xec FogColor
    float m_fogColourRate[3] = {};       // +0xfc
    float m_fogStart = -10.0f;           // +0x108 FogStart
    float m_fogStartRate = 10.0f;        // +0x10c
    float m_fogEnd = 50.0f;              // +0x110 FogEnd
    float m_fogEndRate = 10.0f;          // +0x114
    bool m_skyFogOn = true;              // +0x118 SkyFogOn
    float m_skyFogDuration = 50.0f;      // +0x11c SkyFogChangeDuration
    EnvColour m_skyFogColour{};          // +0x120 SkyFogColor
    float m_skyFogColourRate[3] = {};    // +0x130
    float m_skyFogStart = -100.0f;       // +0x13c SkyFogStart
    float m_skyFogStartRate = 5.0f;      // +0x140
    float m_skyFogEnd = 250.0f;          // +0x144 SkyFogEnd
    float m_skyFogEndRate = 5.0f;        // +0x148
    bool m_precipEnable = true;          // +0x14c PrecipEnable
    float m_precipDuration = 15.0f;      // +0x150 PrecipChangeDuration
    float m_precipIntensity = 0.0f;      // +0x154 PrecipIntensity
    float m_precipRate = 0.0f;           // +0x158
    bool m_lightningEnable = false;      // +0x15c LightningEnable
    float m_lightningDuration = 10.0f;   // +0x160 LightningChangeDuration
    float m_lightningIntensity = 0.0f;   // +0x164 LightningIntensity
    float m_lightningRate = 0.0f;        // +0x168
};

} // namespace ma::game
