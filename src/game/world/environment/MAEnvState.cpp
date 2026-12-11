#include "game/world/environment/MAEnvState.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "game/gui/ComponentColor.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

// MA 0x0034ffd0, MA 0x0034ffe0: opaque black and opaque mid grey (alpha,
// red, green, blue), the constructor's colours.
constexpr EnvColour kBlack{1.0f, 0.0f, 0.0f, 0.0f};
constexpr EnvColour kGrey{1.0f, 0.5f, 0.5f, 0.5f};

// The packing of the property code: ftol(channel * 255) per channel, alpha in
// the top byte (the AmbientColor and SkyFogColor code ors the alpha into
// the red, the others the red into the alpha: the same value).
std::uint32_t pack(const EnvColour& c) {
    return ColorF{{c[0], c[1], c[2], c[3]}}.toPacked(); // MA 0x000d4ef0's arithmetic, inline
}

// MA 0x0008c8c0 ColorF::FromPackedRGBA
EnvColour unpack(std::uint32_t packed) {
    const ColorF c = ColorF::fromPacked(packed);
    return {c.v[0], c.v[1], c.v[2], c.v[3]};
}

} // namespace

// --- lifetime ----------------------------------------------------------------------------

// MA 0x00134390 MAEnvState::MAEnvState. The rates the constructor does not
// write (+0xb4 .. +0xbc, +0xd4 .. +0xdc, +0xfc .. +0x104, +0x130 .. +0x138)
// are 0 here; Activate computes them before any use.
MAEnvState::MAEnvState() {
    m_flags |= engine::moe_flag::Group | engine::moe_flag::SetLike; // 0x28
    m_ambient = kBlack;
    m_fogColour = kGrey;
    m_skyFogColour = kGrey;
    m_directional = kBlack;
}

// MA 0x00135410 MAEnvState::Create
std::unique_ptr<MoeEntity> MAEnvState::create() {
    return std::make_unique<MAEnvState>();
}

// MA 0x00133f50, MA 0x00134520 (scalar deleting)
MAEnvState::~MAEnvState() = default;

// MA 0x00133f40 MAEnvState::GetClassInfo
const moe::ClassInfo* MAEnvState::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAEnvState");
    return info;
}

// MA 0x00134260
const char* MAEnvState::typeName() const {
    return "Environment Transition";
}

MAEnvironment* MAEnvState::environment() const {
    return m_parent != nullptr && m_parent->isKindOf(classId("MAEnvironment"))
               ? static_cast<MAEnvironment*>(m_parent)
               : nullptr;
}

// --- the slots ----------------------------------------------------------------------------

// MA 0x00135970 MAEnvState::Update: while active, the start time is fixed on
// the first update (game time + TimeToTransition); once the game time is past
// it, the first pass removes and activates this entity again (slots 10 and 9:
// the rates are computed from the environment as it is then), and every
// frame the six channels step (all of them, in the order fog, ambient,
// directional, precipitation, lightning, sky fog); when all are done the
// transition ends. Then MAEntity's.
void MAEnvState::update(std::uint32_t dtMs) {
    if (m_active) {
        const double gameTime = engine::gameTimer().gameTime(); // 0x00364610
        if (m_startTime == 0.0f)
            m_startTime = static_cast<float>(gameTime + m_timeToTransition);
        // OpenMA: without an environment above it (the original reads its
        // parent as one regardless) nothing steps.
        if (gameTime > m_startTime && environment() != nullptr) {
            if (m_firstPass) {
                onRemove(); // slot 10
                activate(); // slot 9
                m_firstPass = false;
            }
            const bool fog = stepFog();
            const bool ambient = stepAmbient();
            const bool directional = stepDirectional();
            const bool precip = stepPrecip();
            const bool lightning = stepLightning();
            const bool sky = stepSkyFog();
            if (fog && ambient && directional && precip && lightning && sky)
                m_active = false;
        }
    }
    MAEntity::update(dtMs); // MA 0x00103310
}

// MA 0x001354c0 MAEnvState::Activate
bool MAEnvState::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    // OpenMA: no parent is none (the original reads through it).
    if (m_parent == nullptr || !m_parent->isExactly(classId("MAEnvironment")))
        return false;
    computeFogRates();
    computeSkyFogRates();
    computeAmbientRates();
    computeDirectionalRates();
    computePrecipRate();
    computeLightningRate();
    return true;
}

// MA 0x00134270 MAEnvState::CopyFrom: the ambient colour, TimeToTransition,
// the fog and sky fog switches and ranges, the durations, the precipitation's
// and lightning's switches and intensities, whatever keepIdentity says; then
// MAEntity's. The fog, sky fog and directional colours are not copied.
void MAEnvState::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks IsKindOf(MAEnvState) of the source and ignores the
    // answer. OpenMA: the fields are copied only from an MAEnvState.
    if (src.isKindOf(classId("MAEnvState"))) {
        const auto& s = static_cast<const MAEnvState&>(src);
        m_ambient = s.m_ambient;
        m_timeToTransition = s.m_timeToTransition;
        m_fogOn = s.m_fogOn;
        m_fogStart = s.m_fogStart;
        m_fogEnd = s.m_fogEnd;
        m_skyFogOn = s.m_skyFogOn;
        m_skyFogStart = s.m_skyFogStart;
        m_skyFogEnd = s.m_skyFogEnd;
        m_ambientDuration = s.m_ambientDuration;
        m_directionalDuration = s.m_directionalDuration;
        m_fogDuration = s.m_fogDuration;
        m_skyFogDuration = s.m_skyFogDuration;
        m_precipEnable = s.m_precipEnable;
        m_precipDuration = s.m_precipDuration;
        m_precipIntensity = s.m_precipIntensity;
        m_lightningEnable = s.m_lightningEnable;
        m_lightningDuration = s.m_lightningDuration;
        m_lightningIntensity = s.m_lightningIntensity;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// --- rates ----------------------------------------------------------------------------------

float MAEnvState::rateOf(float target, float current, float duration) const {
    if (m_skyFogDuration == 0.0f) // every channel tests the sky fog's duration
        return 0.0f;
    const float difference =
        static_cast<float>(static_cast<X87>(target) - current);  // the argument of Math::Abs
    return static_cast<float>(math::abs(difference) / duration); // MA 0x001f5870
}

// MA 0x00134540 MAEnvState::ComputeAmbientRates
void MAEnvState::computeAmbientRates() {
    const EnvColour current = environment()->ambientColor(); // MA 0x000d4dd0
    for (int i = 0; i < 3; ++i)
        m_ambientRate[i] = rateOf(m_ambient[i + 1], current[i + 1], m_ambientDuration);
}

// MA 0x00134640 MAEnvState::ComputeDirectionalRates
void MAEnvState::computeDirectionalRates() {
    const EnvColour current = environment()->directionalColor(); // MA 0x000d4e00
    for (int i = 0; i < 3; ++i)
        m_directionalRate[i] = rateOf(m_directional[i + 1], current[i + 1], m_directionalDuration);
}

// MA 0x00134740 MAEnvState::ComputeFogRates
void MAEnvState::computeFogRates() {
    bool on = false;
    EnvColour colour{};
    float start = 0.0f;
    float end = 0.0f;
    environment()->getFog(&on, &colour, &start, &end); // MA 0x000d4d10
    for (int i = 0; i < 3; ++i)
        m_fogColourRate[i] = rateOf(m_fogColour[i + 1], colour[i + 1], m_fogDuration);
    m_fogStartRate = rateOf(m_fogStart, start, m_fogDuration);
    m_fogEndRate = rateOf(m_fogEnd, end, m_fogDuration);
}

// MA 0x001348e0 MAEnvState::ComputeSkyFogRates. Without a sky the original's
// locals stay unset (OpenMA: zero).
void MAEnvState::computeSkyFogRates() {
    bool on = false;
    EnvColour colour{};
    float start = 0.0f;
    float end = 0.0f;
    environment()->getSkyFog(&on, &colour, &start, &end); // MA 0x000d4db0
    for (int i = 0; i < 3; ++i)
        m_skyFogColourRate[i] = rateOf(m_skyFogColour[i + 1], colour[i + 1], m_skyFogDuration);
    m_skyFogStartRate = rateOf(m_skyFogStart, start, m_skyFogDuration);
    m_skyFogEndRate = rateOf(m_skyFogEnd, end, m_skyFogDuration);
}

// MA 0x00134a80 MAEnvState::ComputePrecipRate
void MAEnvState::computePrecipRate() {
    const float current = environment()->precipIntensity(); // MA 0x000d4e50
    m_precipRate = rateOf(m_precipIntensity, current, m_precipDuration);
}

// MA 0x00134ae0 MAEnvState::ComputeLightningRate
void MAEnvState::computeLightningRate() {
    const float current = environment()->lightningIntensity(); // MA 0x000d4ea0
    m_lightningRate = rateOf(m_lightningIntensity, current, m_lightningDuration);
}

// --- steps ----------------------------------------------------------------------------------

// MA 0x00135380 MAEnvState::Approach
bool MAEnvState::approach(float* current, float target, float rate) {
    const float dt = static_cast<float>(engine::gameTimer().frameDt()); // 0x00364600
    if (*current == target)
        return true;
    if (*current < target) {
        const X87 moved = static_cast<X87>(dt) * rate + *current;
        *current = target < moved ? target : static_cast<float>(moved);
    } else if (*current > target) {
        const X87 moved = *current - static_cast<X87>(dt) * rate;
        *current = target > moved ? target : static_cast<float>(moved);
    }
    // Unordered (a NaN): nothing moves.
    return false;
}

// MA 0x00135510 MAEnvState::StepFog
bool MAEnvState::stepFog() {
    MAEnvironment* env = environment();
    bool on = false;
    EnvColour colour{};
    float start = 0.0f;
    float end = 0.0f;
    env->getFog(&on, &colour, &start, &end); // MA 0x000d4d10
    on = m_fogOn;
    const bool r = approach(&colour[1], m_fogColour[1], m_fogColourRate[0]);
    const bool g = approach(&colour[2], m_fogColour[2], m_fogColourRate[1]);
    const bool b = approach(&colour[3], m_fogColour[3], m_fogColourRate[2]);
    const bool s = approach(&start, m_fogStart, m_fogStartRate);
    const bool e = approach(&end, m_fogEnd, m_fogEndRate);
    env->setFog(on, colour, start, end); // MA 0x000d4cc0
    return r && g && b && s && e;
}

// MA 0x00135640 MAEnvState::StepSkyFog. Without a sky the original's locals
// stay unset (OpenMA: zero) and the setter does nothing.
bool MAEnvState::stepSkyFog() {
    MAEnvironment* env = environment();
    bool on = false;
    EnvColour colour{};
    float start = 0.0f;
    float end = 0.0f;
    env->getSkyFog(&on, &colour, &start, &end); // MA 0x000d4db0
    on = m_skyFogOn;
    const bool r = approach(&colour[1], m_skyFogColour[1], m_skyFogColourRate[0]);
    const bool g = approach(&colour[2], m_skyFogColour[2], m_skyFogColourRate[1]);
    const bool b = approach(&colour[3], m_skyFogColour[3], m_skyFogColourRate[2]);
    const bool s = approach(&start, m_skyFogStart, m_skyFogStartRate);
    const bool e = approach(&end, m_skyFogEnd, m_skyFogEndRate);
    env->setSkyFog(on, colour, start, end); // MA 0x000d4d60
    return r && g && b && s && e;
}

// MA 0x00135770 MAEnvState::StepAmbient
bool MAEnvState::stepAmbient() {
    MAEnvironment* env = environment();
    EnvColour colour = env->ambientColor(); // MA 0x000d4dd0
    const bool r = approach(&colour[1], m_ambient[1], m_ambientRate[0]);
    const bool g = approach(&colour[2], m_ambient[2], m_ambientRate[1]);
    const bool b = approach(&colour[3], m_ambient[3], m_ambientRate[2]);
    env->setAmbientColor(colour); // MA 0x000d5c40
    return r && g && b;
}

// MA 0x00135810 MAEnvState::StepDirectional
bool MAEnvState::stepDirectional() {
    MAEnvironment* env = environment();
    EnvColour colour = env->directionalColor(); // MA 0x000d4e00
    const bool r = approach(&colour[1], m_directional[1], m_directionalRate[0]);
    const bool g = approach(&colour[2], m_directional[2], m_directionalRate[1]);
    const bool b = approach(&colour[3], m_directional[3], m_directionalRate[2]);
    env->setDirectionalColor(colour); // MA 0x000d5cf0
    return r && g && b;
}

// MA 0x001358b0 MAEnvState::StepPrecip
bool MAEnvState::stepPrecip() {
    MAEnvironment* env = environment();
    env->setPrecipEnabled(m_precipEnable); // MA 0x000d4e60
    float intensity = env->precipIntensity();
    const bool done = approach(&intensity, m_precipIntensity, m_precipRate);
    env->setPrecipIntensity(intensity); // MA 0x000d4e30
    return done;
}

// MA 0x00135910 MAEnvState::StepLightning
bool MAEnvState::stepLightning() {
    MAEnvironment* env = environment();
    env->setLightningEnabled(m_lightningEnable); // MA 0x000d4e80
    float intensity = env->lightningIntensity();
    const bool done = approach(&intensity, m_lightningIntensity, m_lightningRate);
    env->setLightningIntensity(intensity); // MA 0x000d4e90
    return done;
}

// --- properties ---------------------------------------------------------------------------

// MA 0x00135a60 MAEnvState::SaveProperties
bool MAEnvState::saveProperties(moe::PropertyBag& bag) {
    bag.set("TimeToTransition", Variant::makeFloat(m_timeToTransition));
    bag.set("AmbientColor", Variant::makeUInt32(pack(m_ambient)));
    bag.set("FogColor", Variant::makeUInt32(pack(m_fogColour)));
    bag.set("FogOn", Variant::makeInt32(m_fogOn ? 1 : 0));
    bag.set("FogStart", Variant::makeFloat(m_fogStart));
    bag.set("FogEnd", Variant::makeFloat(m_fogEnd));
    bag.set("SkyFogColor", Variant::makeUInt32(pack(m_skyFogColour)));
    bag.set("SkyFogOn", Variant::makeInt32(m_skyFogOn ? 1 : 0));
    bag.set("SkyFogStart", Variant::makeFloat(m_skyFogStart));
    bag.set("SkyFogEnd", Variant::makeFloat(m_skyFogEnd));
    bag.set("AmbientChangeDuration", Variant::makeFloat(m_ambientDuration));
    bag.set("DirectionalChangeDuration", Variant::makeFloat(m_directionalDuration));
    bag.set("FogChangeDuration", Variant::makeFloat(m_fogDuration));
    bag.set("SkyFogChangeDuration", Variant::makeFloat(m_skyFogDuration));
    bag.set("PrecipEnable", Variant::makeInt32(m_precipEnable ? 1 : 0));
    bag.set("LightningEnable", Variant::makeInt32(m_lightningEnable ? 1 : 0));
    bag.set("PrecipChangeDuration", Variant::makeFloat(m_precipDuration));
    bag.set("LightningChangeDuration", Variant::makeFloat(m_lightningDuration));
    bag.set("PrecipIntensity", Variant::makeFloat(m_precipIntensity));
    bag.set("LightningIntensity", Variant::makeFloat(m_lightningIntensity));
    bag.set("DirectionalColor", Variant::makeUInt32(pack(m_directional)));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x001368d0 MAEnvState::LoadProperties: each key with the current value
// as its default; colours as packed integers.
bool MAEnvState::loadProperties(const moe::PropertyBag& bag) {
    m_timeToTransition = bag.get("TimeToTransition", Variant::makeFloat(m_timeToTransition)).asFloat();
    m_ambient = unpack(bag.get("AmbientColor", Variant::makeUInt32(pack(m_ambient))).asUInt32());
    m_fogStart = bag.get("FogStart", Variant::makeFloat(m_fogStart)).asFloat();
    m_fogEnd = bag.get("FogEnd", Variant::makeFloat(m_fogEnd)).asFloat();
    m_fogColour = unpack(bag.get("FogColor", Variant::makeUInt32(pack(m_fogColour))).asUInt32());
    m_fogOn = bag.get("FogOn", Variant::makeInt32(m_fogOn ? 1 : 0)).asInt32() != 0;
    m_skyFogColour = unpack(bag.get("SkyFogColor", Variant::makeUInt32(pack(m_skyFogColour))).asUInt32());
    m_skyFogOn = bag.get("SkyFogOn", Variant::makeInt32(m_skyFogOn ? 1 : 0)).asInt32() != 0;
    m_skyFogStart = bag.get("SkyFogStart", Variant::makeFloat(m_skyFogStart)).asFloat();
    m_skyFogEnd = bag.get("SkyFogEnd", Variant::makeFloat(m_skyFogEnd)).asFloat();
    m_ambientDuration = bag.get("AmbientChangeDuration", Variant::makeFloat(m_ambientDuration)).asFloat();
    m_directionalDuration =
        bag.get("DirectionalChangeDuration", Variant::makeFloat(m_directionalDuration)).asFloat();
    m_fogDuration = bag.get("FogChangeDuration", Variant::makeFloat(m_fogDuration)).asFloat();
    m_skyFogDuration = bag.get("SkyFogChangeDuration", Variant::makeFloat(m_skyFogDuration)).asFloat();
    m_precipEnable = bag.get("PrecipEnable", Variant::makeInt32(m_precipEnable ? 1 : 0)).asInt32() != 0;
    m_lightningEnable =
        bag.get("LightningEnable", Variant::makeInt32(m_lightningEnable ? 1 : 0)).asInt32() != 0;
    m_precipDuration = bag.get("PrecipChangeDuration", Variant::makeFloat(m_precipDuration)).asFloat();
    m_lightningDuration =
        bag.get("LightningChangeDuration", Variant::makeFloat(m_lightningDuration)).asFloat();
    m_precipIntensity = bag.get("PrecipIntensity", Variant::makeFloat(m_precipIntensity)).asFloat();
    m_lightningIntensity = bag.get("LightningIntensity", Variant::makeFloat(m_lightningIntensity)).asFloat();
    m_directional = unpack(bag.get("DirectionalColor", Variant::makeUInt32(pack(m_directional))).asUInt32());
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

} // namespace ma::game
