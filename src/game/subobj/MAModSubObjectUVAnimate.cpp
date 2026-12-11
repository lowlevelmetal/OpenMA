#include "game/subobj/MAModSubObjectUVAnimate.h"

#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "game/subobj/ModifierShaders.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00146930 MAModSubObjectUVAnimate::MAModSubObjectUVAnimate
MAModSubObjectUVAnimate::MAModSubObjectUVAnimate() = default;

// MA 0x00146bf0 MAModSubObjectUVAnimate::Create
std::unique_ptr<MoeEntity> MAModSubObjectUVAnimate::create() {
    return std::make_unique<MAModSubObjectUVAnimate>();
}

// MA 0x00146990 (scalar deleting), MA 0x00146750 (the destructor), the
// listener's MA 0x00146920
MAModSubObjectUVAnimate::~MAModSubObjectUVAnimate() {
    if (m_shader)
        m_shader->release(); // slot 3 (+0x0c)
}

// MA 0x00146860 (unnamed)
const char* MAModSubObjectUVAnimate::typeName() const {
    return "MAModSubObjectUVAnimate";
}

// MA 0x001469b0 (unnamed). OpenMA: a shader held already is released first
// (the original drops the reference); the answer after the parent's is true
// (inferred, as MAModSubObjectShield::Start).
bool MAModSubObjectUVAnimate::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (m_shader)
        m_shader->release();
    m_shader = new UVAnimateShader(static_cast<std::int32_t>(m_shaderType)); // the vertex-shader heap
    m_shader->addRef();                                                       // slot 2 (+0x08)
    m_rebindPending = true;
    return true;
}

// MA 0x001467e0 (unnamed). OpenMA: the shader is taken from a
// MAModSubObjectUVAnimate only and only when it has one (the original reads
// src's +0xe4 unchecked), and the one held is released.
void MAModSubObjectUVAnimate::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectUVAnimate"))) {
        const auto& m = static_cast<const MAModSubObjectUVAnimate&>(src);
        if (!keepIdentity && m_shader && m.m_shader && m.m_shader != m_shader) {
            m.m_shader->addRef(); // slot 2 (+0x08)
            m_shader->release();
            m_shader = m.m_shader;
        }
        m_uSpeed = m.m_uSpeed;
        m_vSpeed = m.m_vSpeed;
        m_unlit = m.m_unlit;
        m_shaderType = m.m_shaderType;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00146740 MAModSubObjectUVAnimate::GetClassInfo
const moe::ClassInfo* MAModSubObjectUVAnimate::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectUVAnimate");
    return info;
}

// MA 0x00146870 (unnamed)
const char* MAModSubObjectUVAnimate::targetLabel() const {
    return "UV Animate (VS) - Node";
}

// MA 0x001467d0 (unnamed)
const char* MAModSubObjectUVAnimate::helpText() const {
    return "Animates an object's material's UVs";
}

// MA 0x00146ca0 MAModSubObjectUVAnimate::Update. OpenMA: without a shader
// (no Reset yet) nothing is driven (the original writes through it).
bool MAModSubObjectUVAnimate::isActiveNow() {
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
    }
    if (m_shader == nullptr)
        return true;
    // The colour's four bytes as one dword (blue first).
    m_shader->setColor(static_cast<std::uint32_t>(m_colour[0]) | (static_cast<std::uint32_t>(m_colour[1]) << 8) |
                       (static_cast<std::uint32_t>(m_colour[2]) << 16) |
                       (static_cast<std::uint32_t>(m_colour[3]) << 24)); // MA 0x001944b0
    m_shader->setSpeeds(m_uSpeed, m_vSpeed);                              // +0x20, +0x28
    return true;
}

// MA 0x00146d60 MAModSubObjectUVAnimate::SaveProperties
bool MAModSubObjectUVAnimate::saveProperties(moe::PropertyBag& bag) {
    bag.set("Uspeed", Variant::makeFloat(m_uSpeed));
    bag.set("Vspeed", Variant::makeFloat(m_vSpeed));
    bag.set("Unlit", Variant::makeUInt32(m_unlit ? 1u : 0u));
    bag.set("ShaderType", Variant::makeUInt32(m_shaderType));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x00147010 MAModSubObjectUVAnimate::LoadProperties
bool MAModSubObjectUVAnimate::loadProperties(const moe::PropertyBag& bag) {
    m_uSpeed = bag.get("Uspeed", Variant::makeFloat(m_uSpeed)).asFloat();
    m_vSpeed = bag.get("Vspeed", Variant::makeFloat(m_vSpeed)).asFloat();
    m_unlit = bag.get("Unlit", Variant::makeUInt32(m_unlit ? 1u : 0u)).asBool(); // MA 0x000ace10
    m_shaderType = bag.get("ShaderType", Variant::makeUInt32(m_shaderType)).asUInt32();
    return MAModSubObject::loadProperties(bag);
}

} // namespace ma::game
