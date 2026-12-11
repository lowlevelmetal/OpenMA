#include "game/subobj/MAModSubObjectShield.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "game/fx/MAEffectShield.h"
#include "game/subobj/ModifierShaders.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

namespace {

// The modifier's target as the MAEffectShield it is in the data (unit G21).
// OpenMA: null for a target of another class (the original reads +0x238 and
// +0x23c of whatever the target is).
MAEffectShield* shieldOf(MoeEntity* target) {
    return target != nullptr && target->isKindOf(classId("MAEffectShield"))
               ? static_cast<MAEffectShield*>(target)
               : nullptr;
}

// value - step, not below 0 (an ordered compare: a NaN stays).
float decay(float value, X87 step) {
    const X87 v = X87(value) - step;
    return 0.0 > v ? 0.0f : static_cast<float>(v);
}

} // namespace

// MA 0x00145b60 MAModSubObjectShield::MAModSubObjectShield
MAModSubObjectShield::MAModSubObjectShield() = default;

// MA 0x00145e50 MAModSubObjectShield::Create
std::unique_ptr<MoeEntity> MAModSubObjectShield::create() {
    return std::make_unique<MAModSubObjectShield>();
}

// MA 0x00145bd0 (scalar deleting), MA 0x00145a30 (the destructor), the
// listener's MA 0x00145b50
MAModSubObjectShield::~MAModSubObjectShield() {
    if (m_shader)
        m_shader->release(); // slot 3 (+0x0c)
}

// MA 0x00145b30 (unnamed)
const char* MAModSubObjectShield::typeName() const {
    return "MAModSubObjectShield";
}

// MA 0x00145bf0 MAModSubObjectShield::Start: true after the parent's (the 1
// it also stores as the rebind flag). OpenMA: a shader held already is
// released first (the original drops the reference).
bool MAModSubObjectShield::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (m_shader)
        m_shader->release();
    m_shader = new ShieldShader(); // the vertex-shader heap (0x367638)
    m_shader->addRef();            // slot 2 (+0x08)
    m_rebindPending = true;
    return true;
}

// MA 0x00145ac0 (unnamed). OpenMA: the shader is taken from a
// MAModSubObjectShield only and only when it has one (the original reads
// src's +0xe4 unchecked), and the one held is released.
void MAModSubObjectShield::copyFrom(const MoeEntity& src, bool keepIdentity) {
    const bool same = src.isKindOf(classId("MAModSubObjectShield"));
    if (same) {
        const auto& m = static_cast<const MAModSubObjectShield&>(src);
        if (!keepIdentity && m_shader && m.m_shader && m.m_shader != m_shader) {
            m.m_shader->addRef(); // slot 2 (+0x08)
            m_shader->release();
            m_shader = m.m_shader;
        }
        m_uSpeed = m.m_uSpeed;
        m_vSpeed = m.m_vSpeed;
        m_unlit = m.m_unlit;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00145a20 MAModSubObjectShield::GetClassInfo
const moe::ClassInfo* MAModSubObjectShield::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectShield");
    return info;
}

// MA 0x00145b40 (unnamed)
const char* MAModSubObjectShield::targetLabel() const {
    return "Shield Effect (VS) - Node";
}

// MA 0x00145ab0 (unnamed)
const char* MAModSubObjectShield::helpText() const {
    return "Distorts geometery UV's and color to create a cool shield effect.";
}

// MA 0x00146100 MAModSubObjectShield::Update. OpenMA: without a shader (no
// Reset yet) nothing is driven (the original writes through it).
bool MAModSubObjectShield::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    SceneNode* bound = node(); // slot 29
    if (bound == nullptr)
        return true;
    if (!m_bound) {
        bindVertexShaderToMeshes(bound, m_shader, m_colour, m_unlit); // MA 0x00145f00
        m_bound = true;
    }
    if (m_rebindPending) {
        m_rebindPending = false;
        if (m_shader)
            bindVertexShaderToMeshes(bound, m_shader, m_colour, m_unlit);
        m_currentUSpeed = m_uSpeed;
        m_currentVSpeed = m_vSpeed;
    }
    const X87 dt = engine::gameTimer().frameDt(); // the double at 0x00364600
    if (m_rippleAmplitude > 0.0f)
        m_rippleAmplitude = decay(m_rippleAmplitude, dt * X87(kRippleFade));
    if (m_shader == nullptr)
        return true;
    // The colour's four bytes as one dword (blue first).
    m_shader->setColor(static_cast<std::uint32_t>(m_colour[0]) |
                       (static_cast<std::uint32_t>(m_colour[1]) << 8) |
                       (static_cast<std::uint32_t>(m_colour[2]) << 16) |
                       (static_cast<std::uint32_t>(m_colour[3]) << 24)); // MA 0x00194030
    m_shader->setRipple(m_rippleFrequency, m_rippleAmplitude);           // MA 0x00193e80
    m_shader->setStrength(m_strength);                                   // +0x34
    if (m_currentUSpeed > m_uSpeed)
        m_currentUSpeed = decay(m_currentUSpeed, dt);
    if (m_currentVSpeed > m_uSpeed) // the original compares V with the U base too
        m_currentVSpeed = decay(m_currentVSpeed, dt);
    m_shader->setSpeeds(m_currentUSpeed, m_currentVSpeed); // +0x18, +0x20
    if (!MoeEntityLibrary::editorMode()) {
        if (MAEffectShield* shield = shieldOf(target())) // MA 0x002139d0
            m_strength = shield->strength();             // +0x238
    }
    return true;
}

// MA 0x001462e0 MAModSubObjectShield::SaveProperties
bool MAModSubObjectShield::saveProperties(moe::PropertyBag& bag) {
    bag.set("Uspeed", Variant::makeFloat(m_uSpeed));
    bag.set("Vspeed", Variant::makeFloat(m_vSpeed));
    bag.set("Unlit", Variant::makeUInt32(m_unlit ? 1u : 0u));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x00146500 MAModSubObjectShield::LoadProperties
bool MAModSubObjectShield::loadProperties(const moe::PropertyBag& bag) {
    m_uSpeed = bag.get("Uspeed", Variant::makeFloat(m_uSpeed)).asFloat();
    m_vSpeed = bag.get("Vspeed", Variant::makeFloat(m_vSpeed)).asFloat();
    m_unlit = bag.get("Unlit", Variant::makeUInt32(m_unlit ? 1u : 0u)).asBool(); // MA 0x000ace10
    return MAModSubObject::loadProperties(bag);
}

// MA 0x00145de0 (unnamed). OpenMA: without a shader no direction is kept.
void MAModSubObjectShield::onHit(const Vec3& direction) {
    if (m_shader)
        m_shader->setHitDirection(direction); // MA 0x00212e40
    m_currentUSpeed = kHitSpeed;
    m_currentVSpeed = kHitSpeed;
    if (MoeEntityLibrary::editorMode())
        return;
    if (MAEffectShield* shield = shieldOf(target())) {                     // MA 0x002139d0
        const X87 left = X87(shield->strength()) - X87(shield->hitCost()); // +0x238, +0x23c
        shield->setStrength(0.0 > left ? 0.0f : static_cast<float>(left));
    }
}

} // namespace ma::game
