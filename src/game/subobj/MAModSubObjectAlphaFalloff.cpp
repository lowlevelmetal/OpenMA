#include "game/subobj/MAModSubObjectAlphaFalloff.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/VertexData.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/gui/ComponentColor.h"
#include "game/subobj/ModifierShaders.h"
#include "game/world/World.h"
#include "game/world/environment/MAEnvironment.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using engine::VertexShaderRef;
using moe::Variant;

namespace {

// The colour bytes B, G, R, A as the D3DCOLOR the shader's setter takes.
std::uint32_t packColor(const std::array<std::uint8_t, 4>& bgra) {
    return static_cast<std::uint32_t>(bgra[0]) | (static_cast<std::uint32_t>(bgra[1]) << 8) |
           (static_cast<std::uint32_t>(bgra[2]) << 16) | (static_cast<std::uint32_t>(bgra[3]) << 24);
}

std::uint8_t clampByte(std::int32_t v) {
    if (v > 0xff)
        return 0xff;
    if (v < 0)
        return 0;
    return static_cast<std::uint8_t>(v);
}

} // namespace

// MA 0x001561d0 MAModSubObjectAlphaFalloff::MAModSubObjectAlphaFalloff
MAModSubObjectAlphaFalloff::MAModSubObjectAlphaFalloff() = default;

// MA 0x00156750 MAModSubObjectAlphaFalloff::Create
std::unique_ptr<MoeEntity> MAModSubObjectAlphaFalloff::create() {
    return std::make_unique<MAModSubObjectAlphaFalloff>();
}

// MA 0x00156280 (scalar deleting), MA 0x00155e40 (the destructor), the
// listener's MA 0x001561c0
MAModSubObjectAlphaFalloff::~MAModSubObjectAlphaFalloff() {
    if (m_shader)
        m_shader->release(); // slot 3 (+0x0c)
}

// MA 0x00155fd0 (unnamed)
const char* MAModSubObjectAlphaFalloff::typeName() const {
    return "MAModSubObjectAlphaFalloff";
}

// MA 0x001562a0 MAModSubObjectAlphaFalloff::Reset. The shader comes from unit
// G23 (pending: none yet). OpenMA: the shader held before is released (the
// original overwrites it and leaks a reference on every Reset after the
// first; the meshes keep their own references).
bool MAModSubObjectAlphaFalloff::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    VertexShaderRef* previous = m_shader;
    m_shader = new ModifierShaderA();
    if (m_shader)
        m_shader->addRef(); // slot 2 (+0x08)
    if (previous)
        previous->release();
    m_origScalingFactor = m_maxScalingFactor;
    m_resetPending = true;
    return true;
}

// MA 0x00156800 MAModSubObjectAlphaFalloff::OnRemove
void MAModSubObjectAlphaFalloff::onRemove() {
    if (m_bound) {
        node(); // slot 29 (the answer dropped)
        m_bound = false;
    }
    MAModSubObject::onRemove(); // MA 0x001226b0
}

// MA 0x00155ed0 (unnamed). OpenMA: the fields are taken from an alpha
// falloff only (the original asks, ignores the answer and reads src's fields
// whatever src is); the shader is taken only when the other has one (the
// original takes a reference to it unchecked), and the one held is released
// (the original leaks it).
void MAModSubObjectAlphaFalloff::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectAlphaFalloff"))) {
        const auto& m = static_cast<const MAModSubObjectAlphaFalloff&>(src);
        m_origScalingFactor = m.m_origScalingFactor;
        m_maxScalingFactor = m.m_maxScalingFactor;
        m_minScalingFactor = m.m_minScalingFactor;
        m_currentScalingFactor = m.m_currentScalingFactor;
        m_scalingDelta = m.m_scalingDelta;
        m_scaleDeltaSign = m.m_scaleDeltaSign;
        m_pingPong = m.m_pingPong;
        m_loop = m.m_loop;
        m_specularPower = m.m_specularPower;
        if (m_shader && m.m_shader) {
            VertexShaderRef* previous = m_shader;
            m_shader = m.m_shader;
            m_shader->addRef(); // slot 2 (+0x08)
            previous->release();
        }
        m_coneAxis = m.m_coneAxis;
        m_posDPPower = m.m_posDPPower;
        m_posDPFactor = m.m_posDPFactor;
        m_negDPPower = m.m_negDPPower;
        m_negDPFactor = m.m_negDPFactor;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x00155e30 MAModSubObjectAlphaFalloff::GetClassInfo
const moe::ClassInfo* MAModSubObjectAlphaFalloff::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectAlphaFalloff");
    return info;
}

// MA 0x00155fe0 (unnamed)
const char* MAModSubObjectAlphaFalloff::targetLabel() const {
    return "AlphaFalloff (VS) - Node";
}

// MA 0x00155ec0 (unnamed)
const char* MAModSubObjectAlphaFalloff::helpText() const {
    return "Drops alpha based on specular power formula";
}

// MA 0x00156a10 MAModSubObjectAlphaFalloff::Update. OpenMA: without a shader
// (unit G23's ModifierShaderA, pending) nothing is bound or set; the
// original always has one after Reset.
bool MAModSubObjectAlphaFalloff::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) { // MA 0x00122590
        if (m_bound) {
            node(); // slot 29 (the answer dropped)
            m_bound = false;
        }
        return true;
    }
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    if (!m_bound) {
        if (m_shader)
            bindShaderToMeshes(bound, m_shader);
        m_bound = true;
    }
    const std::uint32_t now = engine::gameTimer().gameTimeMs(); // 0x364608
    if (m_resetPending) {
        m_resetPending = false;
        if (m_shader)
            bindShaderToMeshes(bound, m_shader);
        m_currentScalingFactor = m_origScalingFactor;
        m_changeTime = m_changeScalingStartTime + now;
    }
    if (m_changeTime <= now) {
        // MA 0x0015e750 MAModSubObject::StepClamp; at an end a ping-pong
        // flips the sign (times -1.0f, 0x2e8dc4), else a loop restarts.
        if (stepClamp(m_currentScalingFactor, m_scalingDelta, m_scaleDeltaSign, m_minScalingFactor,
                      m_maxScalingFactor)) {
            if (m_pingPong)
                m_scaleDeltaSign = static_cast<float>(X87(m_scaleDeltaSign) * X87(-1.0f));
            else if (m_loop)
                m_currentScalingFactor = m_origScalingFactor;
        }
    }
    if (!m_shader)
        return true;
    (void)static_cast<ModifierShaderA*>(m_shader)->setC5x(m_currentScalingFactor); // MA 0x001946d0
    (void)static_cast<ModifierShaderA*>(m_shader)->setC5y(m_specularPower);        // MA 0x001946e0
    static_cast<ModifierShaderA*>(m_shader)->setColor(packColor(m_color));         // MA 0x00213080
    switch (m_coneAxis) {
    case kConeNone:
        static_cast<ModifierShaderA*>(m_shader)->setLit(false); // +0x38
        break;
    case kConeX:
        static_cast<ModifierShaderA*>(m_shader)->setLit(true);
        (void)static_cast<ModifierShaderA*>(m_shader)->setLightDirection(
            Vec3{1.0f, 0.0f, 0.0f}); // MA 0x001946f0
        break;
    case kConeY:
        static_cast<ModifierShaderA*>(m_shader)->setLit(true);
        (void)static_cast<ModifierShaderA*>(m_shader)->setLightDirection(Vec3{0.0f, 1.0f, 0.0f});
        break;
    case kConeZ:
        static_cast<ModifierShaderA*>(m_shader)->setLit(true);
        (void)static_cast<ModifierShaderA*>(m_shader)->setLightDirection(Vec3{0.0f, 0.0f, 1.0f});
        break;
    default:
        break;
    }
    (void)static_cast<ModifierShaderA*>(m_shader)->setFront(m_posDPPower, m_posDPFactor); // MA 0x00194710
    (void)static_cast<ModifierShaderA*>(m_shader)->setBack(m_negDPPower, m_negDPFactor);  // MA 0x00194730
    return true;
}

// MA 0x00156c70 MAModSubObjectAlphaFalloff::SaveProperties
bool MAModSubObjectAlphaFalloff::saveProperties(moe::PropertyBag& bag) {
    bag.set("Specular Power", Variant::makeFloat(m_specularPower));
    bag.set("OrigScalingFactor", Variant::makeFloat(m_origScalingFactor));
    bag.set("CurrentScalingFactor", Variant::makeFloat(m_currentScalingFactor));
    bag.set("MaxScalingFactor", Variant::makeFloat(m_maxScalingFactor));
    bag.set("MinScalingFactor", Variant::makeFloat(m_minScalingFactor));
    bag.set("ScalingDelta", Variant::makeFloat(m_scalingDelta));
    bag.set("CurrentScaleDeltaSign", Variant::makeFloat(m_scaleDeltaSign));
    bag.set("ScalingPingPong", Variant::makeInt32(m_pingPong ? 1 : 0));
    bag.set("ScalingLoop", Variant::makeInt32(m_loop ? 1 : 0));
    bag.set("ChangeScalingStartTime", Variant::makeUInt32(m_changeScalingStartTime));
    bag.set("ConeAxis", Variant::makeInt32(m_coneAxis));
    bag.set("PosDPPower", Variant::makeFloat(m_posDPPower));
    bag.set("PosDPFactor", Variant::makeFloat(m_posDPFactor));
    bag.set("NegDPPower", Variant::makeFloat(m_negDPPower));
    bag.set("NegDPFactor", Variant::makeFloat(m_negDPFactor));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x001575b0 MAModSubObjectAlphaFalloff::LoadProperties. ScalingFactor
// (an older key) and MaxScalingFactor both load the maximum, and
// CurrentScalingFactor defaults to the maximum, as in the original.
bool MAModSubObjectAlphaFalloff::loadProperties(const moe::PropertyBag& bag) {
    m_specularPower = bag.get("Specular Power", Variant::makeFloat(m_specularPower)).asFloat();
    m_maxScalingFactor = bag.get("ScalingFactor", Variant::makeFloat(m_maxScalingFactor)).asFloat();
    m_maxScalingFactor = bag.get("MaxScalingFactor", Variant::makeFloat(m_maxScalingFactor)).asFloat();
    m_minScalingFactor = bag.get("MinScalingFactor", Variant::makeFloat(m_minScalingFactor)).asFloat();
    m_origScalingFactor = bag.get("OrigScalingFactor", Variant::makeFloat(m_origScalingFactor)).asFloat();
    m_currentScalingFactor =
        bag.get("CurrentScalingFactor", Variant::makeFloat(m_maxScalingFactor)).asFloat();
    m_scalingDelta = bag.get("ScalingDelta", Variant::makeFloat(m_scalingDelta)).asFloat();
    m_scaleDeltaSign = bag.get("CurrentScaleDeltaSign", Variant::makeFloat(m_scaleDeltaSign)).asFloat();
    m_pingPong = bag.get("ScalingPingPong", Variant::makeInt32(m_pingPong ? 1 : 0)).asInt32() != 0;
    m_loop = bag.get("ScalingLoop", Variant::makeInt32(m_loop ? 1 : 0)).asInt32() != 0;
    m_changeScalingStartTime =
        bag.get("ChangeScalingStartTime", Variant::makeUInt32(m_changeScalingStartTime)).asUInt32();
    m_coneAxis = bag.get("ConeAxis", Variant::makeInt32(m_coneAxis)).asInt32();
    m_posDPPower = bag.get("PosDPPower", Variant::makeFloat(m_posDPPower)).asFloat();
    m_posDPFactor = bag.get("PosDPFactor", Variant::makeFloat(m_posDPFactor)).asFloat();
    m_negDPPower = bag.get("NegDPPower", Variant::makeFloat(m_negDPPower)).asFloat();
    m_negDPFactor = bag.get("NegDPFactor", Variant::makeFloat(m_negDPFactor)).asFloat();
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

// MA 0x00156830 MAModSubObjectAlphaFalloff::BindShaderToMeshes. OpenMA: a
// null mesh (a failed copy), a missing vertex group or material are passed
// over.
void MAModSubObjectAlphaFalloff::bindShaderToMeshes(SceneNode* node, VertexShaderRef* shader) {
    if (!node)
        return;
    // The global light colour as A8R8G8B8 (bytes B, G, R, A), from the
    // World's scene (MA 0x000cb000, 0x0002fba0, MA 0x0004b780). OpenMA:
    // without a scene manager the colour stays 0.
    std::uint32_t global = 0;
    if (engine::SceneMgr* scene = World::get().sceneMgr())
        scene->getGlobalLightColor(&global);
    // The directional colour's B, G, R bytes: white in the editor, else the
    // environment's (MA 0x000d4ef0 to A8R8G8B8), else the global colour's.
    std::array<std::uint8_t, 3> directional{};
    if (MoeEntityLibrary::editorMode()) { // 0x368630
        directional = {0xff, 0xff, 0xff};
    } else if (MAEnvironment* environment = MAEnvironment::get()) {
        const std::array<float, 4> d = environment->directionalColor();
        const std::uint32_t argb = ColorF{{d[0], d[1], d[2], d[3]}}.toPacked();
        directional = {static_cast<std::uint8_t>(argb), static_cast<std::uint8_t>(argb >> 8),
                       static_cast<std::uint8_t>(argb >> 16)};
    } else {
        directional = {static_cast<std::uint8_t>(global), static_cast<std::uint8_t>(global >> 8),
                       static_cast<std::uint8_t>(global >> 16)};
    }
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
            // Material slot 9 (+0x24): the diffuse colour.
            std::array<std::uint8_t, 4> diffuse{};
            material->diffuse(diffuse.data());
            const auto channel = [&](int c) {
                const auto k = static_cast<std::size_t>(c);
                const std::int32_t g = static_cast<std::int32_t>((global >> (8 * c)) & 0xff);
                return clampByte(static_cast<std::int32_t>(diffuse[k]) +
                                 ((g >> 1) + (directional[k] >> 1) - 0x80));
            };
            m_color[2] = channel(2);
            m_color[1] = channel(1);
            m_color[0] = channel(0);
            material->release(); // slot 14 (+0x38)
        }
        mesh->release(); // slot 29
    }
}

} // namespace ma::game
