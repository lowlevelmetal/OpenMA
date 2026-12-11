#include "game/subobj/MAModMechHeatSink.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/render/VertexData.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneNode.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/subobj/ModifierShaders.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using engine::VertexShaderRef;
using moe::Variant;

namespace {

// The colour bytes B, G, R, A as the D3DCOLOR the shader's setter takes.
std::uint32_t packColor(const std::array<std::uint8_t, 4>& bgra) {
    return static_cast<std::uint32_t>(bgra[0]) | (static_cast<std::uint32_t>(bgra[1]) << 8) |
           (static_cast<std::uint32_t>(bgra[2]) << 16) | (static_cast<std::uint32_t>(bgra[3]) << 24);
}

} // namespace

// MA 0x00154680 MAModMechHeatSink::MAModMechHeatSink
MAModMechHeatSink::MAModMechHeatSink() = default;

// MA 0x00154aa0 MAModMechHeatSink::Create
std::unique_ptr<MoeEntity> MAModMechHeatSink::create() {
    return std::make_unique<MAModMechHeatSink>();
}

// MA 0x00154740 (scalar deleting), MA 0x001543d0 (the destructor), the
// listener's MA 0x00154670
MAModMechHeatSink::~MAModMechHeatSink() {
    if (m_shader)
        m_shader->release(); // slot 3 (+0x0c)
}

// MA 0x00154560 (unnamed)
const char* MAModMechHeatSink::typeName() const {
    return "MAModMechHeatSink";
}

// MA 0x00154760 MAModMechHeatSink::Reset. The shader comes from unit G23
// (pending: none yet). OpenMA: the shader held before is released (the
// original overwrites it and leaks a reference on every Reset after the
// first; the meshes keep their own references).
bool MAModMechHeatSink::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    VertexShaderRef* previous = m_shader;
    m_shader = new ModifierShaderA();
    if (m_shader)
        m_shader->addRef(); // slot 2 (+0x08)
    if (previous)
        previous->release();
    m_resetPending = true;
    return true;
}

// MA 0x00154b50 MAModMechHeatSink::OnRemove
void MAModMechHeatSink::onRemove() {
    if (m_bound) {
        node(); // slot 29 (the answer dropped)
        m_bound = false;
    }
    MAModSubObject::onRemove(); // MA 0x001226b0
}

// MA 0x00154460 (unnamed). OpenMA: the fields are taken from a heat sink only
// (the original asks, ignores the answer and reads src's fields whatever src
// is); the shader is taken only when the other has one (the original takes a
// reference to it unchecked), and the one held is released (the original
// leaks it).
void MAModMechHeatSink::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModMechHeatSink"))) {
        const auto& m = static_cast<const MAModMechHeatSink&>(src);
        m_maxScalingFactor = m.m_maxScalingFactor;
        m_pulseSign = m.m_pulseSign;
        m_testHeatPercent = m.m_testHeatPercent;
        m_pulse = m.m_pulse;
        m_heatScalingDelta = m.m_heatScalingDelta;
        m_heatScalingRate = m.m_heatScalingRate;
        m_heatScale = m.m_heatScale;
        m_minHeatColor[2] = m.m_minHeatColor[2];
        m_minHeatColor[1] = m.m_minHeatColor[1];
        m_minHeatColor[0] = m.m_minHeatColor[0];
        m_maxHeatColor[2] = m.m_maxHeatColor[2];
        m_maxHeatColor[1] = m.m_maxHeatColor[1];
        m_maxHeatColor[0] = m.m_maxHeatColor[0];
        m_specularPower = m.m_specularPower;
        if (m_shader && m.m_shader) {
            VertexShaderRef* previous = m_shader;
            m_shader = m.m_shader;
            m_shader->addRef(); // slot 2 (+0x08)
            previous->release();
        }
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x001543c0 MAModMechHeatSink::GetClassInfo
const moe::ClassInfo* MAModMechHeatSink::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModMechHeatSink");
    return info;
}

// MA 0x00154570 (unnamed)
const char* MAModMechHeatSink::targetLabel() const {
    return "'Mech Heatsink (VS) - Node";
}

// MA 0x00154450 (unnamed)
const char* MAModMechHeatSink::helpText() const {
    return "Provides alpha-blending falloff with based on heat level to make a 'heat glow' for 'Mech heat "
           "sinks.";
}

// MA 0x00154c50 MAModMechHeatSink::Update. OpenMA: without a shader (unit
// G23's ModifierShaderA, pending) nothing is bound or set; the original
// always has one after Reset.
bool MAModMechHeatSink::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) { // MA 0x00122590
        if (m_bound) {
            node(); // slot 29 (the answer dropped)
            m_bound = false;
        }
        return true;
    }
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return false;
    if (m_resetPending) {
        m_resetPending = false;
        if (m_shader)
            bindShaderToMeshes(bound, m_shader);
        m_pulseSign = 1.0f;
        m_pulse = 0.0f;
    }
    // The heat fraction: a 'Mech's heat over its effective maximum (x87,
    // unrounded), none while its null-signature defense is on; Test Heat
    // Percent for any other target.
    X87 fraction = X87(m_testHeatPercent);
    MoeEntity* t = target();                   // MA 0x002139d0
    if (t && t->isKindOf(classId("MAMech"))) { // MA 0x0006d630, 0x387e8c
        const MAMover* mover = asMover(t);     // MAMech : MAMover
        if (mover && (mover->moverFlags() & mover_flag::DefenseOn) != 0 &&
            mover->defenseType() == defense_type::NullSignature)
            fraction = X87(0.0f); // 0x2e83ac
        else
            fraction =
                X87(static_cast<const MAMech&>(*t).heat()) / X87(static_cast<const MAMech&>(*t).heatMax());
    }
    m_heatScale = static_cast<float>(fraction * X87(m_maxScalingFactor));
    // Each channel: the minimum plus the low byte of _ftol((max - min) *
    // fraction), the difference a signed integer loaded by FILD; R, G, B.
    for (const int c : {2, 1, 0}) {
        const auto i = static_cast<std::size_t>(c);
        const std::int32_t span = static_cast<std::int32_t>(m_maxHeatColor[i]) - m_minHeatColor[i];
        m_color[i] =
            static_cast<std::uint8_t>(ftol(X87(span) * fraction) + m_minHeatColor[i]); // MA 0x001d0a50
    }
    // MA 0x0015e750 MAModSubObject::StepClamp between -HeatScalingDelta (as a
    // float argument) and 0; at an end the sign flips (times -1.0f, 0x2e8dc4).
    if (stepClamp(m_pulse, m_heatScalingRate, m_pulseSign, -m_heatScalingDelta, 0.0f))
        m_pulseSign = static_cast<float>(X87(m_pulseSign) * X87(-1.0f));
    if (!m_bound) {
        if (m_shader) {
            bindShaderToMeshes(bound, m_shader);
            static_cast<ModifierShaderA*>(m_shader)->setLit(false);              // +0x38
            (void)static_cast<ModifierShaderA*>(m_shader)->setFront(2.0f, 1.0f); // MA 0x00194710
            (void)static_cast<ModifierShaderA*>(m_shader)->setBack(2.0f, 0.5f);  // MA 0x00194730
        }
        m_bound = true;
    }
    if (m_shader) {
        (void)static_cast<ModifierShaderA*>(m_shader)->setC5x(
            static_cast<float>(X87(m_pulse) + X87(m_heatScale)));               // MA 0x001946d0
        (void)static_cast<ModifierShaderA*>(m_shader)->setC5y(m_specularPower); // MA 0x001946e0
        static_cast<ModifierShaderA*>(m_shader)->setColor(packColor(m_color));  // MA 0x00213080
    }
    return true;
}

// MA 0x00154eb0 MAModMechHeatSink::SaveProperties
bool MAModMechHeatSink::saveProperties(moe::PropertyBag& bag) {
    bag.set("Specular Power", Variant::makeFloat(m_specularPower));
    bag.set("MaxScalingFactor", Variant::makeFloat(m_maxScalingFactor));
    bag.set("MinimumHeatColorRed", Variant::makeUInt8(m_minHeatColor[2]));
    bag.set("MinimumHeatColorGreen", Variant::makeUInt8(m_minHeatColor[1]));
    bag.set("MinimumHeatColorBlue", Variant::makeUInt8(m_minHeatColor[0]));
    bag.set("MaximumHeatColorRed", Variant::makeUInt8(m_maxHeatColor[2]));
    bag.set("MaximumHeatColorGreen", Variant::makeUInt8(m_maxHeatColor[1]));
    bag.set("MaximumHeatColorBlue", Variant::makeUInt8(m_maxHeatColor[0]));
    bag.set("HeatScalingDelta", Variant::makeFloat(m_heatScalingDelta));
    bag.set("HeatCurrentScaleDeltaSign", Variant::makeFloat(m_pulseSign));
    bag.set("HeatScalingRate", Variant::makeFloat(m_heatScalingRate));
    bag.set("Test Heat Percent", Variant::makeFloat(m_testHeatPercent));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00155620 MAModMechHeatSink::LoadProperties
bool MAModMechHeatSink::loadProperties(const moe::PropertyBag& bag) {
    m_specularPower = bag.get("Specular Power", Variant::makeFloat(m_specularPower)).asFloat();
    m_maxScalingFactor = bag.get("MaxScalingFactor", Variant::makeFloat(m_maxScalingFactor)).asFloat();
    m_minHeatColor[2] = bag.get("MinimumHeatColorRed", Variant::makeUInt8(m_minHeatColor[2])).asUInt8();
    m_minHeatColor[1] = bag.get("MinimumHeatColorGreen", Variant::makeUInt8(m_minHeatColor[1])).asUInt8();
    m_minHeatColor[0] = bag.get("MinimumHeatColorBlue", Variant::makeUInt8(m_minHeatColor[0])).asUInt8();
    m_maxHeatColor[2] = bag.get("MaximumHeatColorRed", Variant::makeUInt8(m_maxHeatColor[2])).asUInt8();
    m_maxHeatColor[1] = bag.get("MaximumHeatColorGreen", Variant::makeUInt8(m_maxHeatColor[1])).asUInt8();
    m_maxHeatColor[0] = bag.get("MaximumHeatColorBlue", Variant::makeUInt8(m_maxHeatColor[0])).asUInt8();
    m_heatScalingDelta = bag.get("HeatScalingDelta", Variant::makeFloat(m_heatScalingDelta)).asFloat();
    m_pulseSign = bag.get("HeatCurrentScaleDeltaSign", Variant::makeFloat(m_pulseSign)).asFloat();
    m_heatScalingRate = bag.get("HeatScalingRate", Variant::makeFloat(m_heatScalingRate)).asFloat();
    m_testHeatPercent = bag.get("Test Heat Percent", Variant::makeFloat(m_testHeatPercent)).asFloat();
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

// MA 0x00154b80 MAModMechHeatSink::BindShaderToMeshes. OpenMA: a null mesh
// (a failed copy), a missing vertex group or material are passed over.
void MAModMechHeatSink::bindShaderToMeshes(SceneNode* node, VertexShaderRef* shader) {
    if (node->type() != engine::SceneNodeType::Object3D) // +0x1c == 3
        return;
    auto* object = static_cast<engine::Object3D*>(node);
    for (std::int32_t i = 0; i < static_cast<std::int32_t>(object->meshes().size()); ++i) { // +0x168
        engine::mgMesh* mesh = object->mesh(static_cast<std::uint32_t>(i));                 // MA 0x00054310
        if (mesh == nullptr)
            continue;
        engine::VertexGroup* part = nullptr;
        mesh->vertexData(&part);       // slot 8
        mesh->setVertexShader(shader); // slot 7
        if (part != nullptr)
            part->release(); // slot 9
        engine::mgMaterialBase* material = nullptr;
        mesh->material(&material); // slot 10
        if (material != nullptr) {
            // Material slot 9 (+0x24): the diffuse colour, all four bytes.
            std::array<std::uint8_t, 4> diffuse{};
            material->diffuse(diffuse.data());
            m_color[2] = diffuse[2];
            m_color[1] = diffuse[1];
            m_color[0] = diffuse[0];
            m_color[3] = diffuse[3];
            material->release(); // slot 14 (+0x38)
        }
        mesh->release(); // slot 29
    }
}

} // namespace ma::game
