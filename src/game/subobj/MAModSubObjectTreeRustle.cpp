#include "game/subobj/MAModSubObjectTreeRustle.h"

#include "engine/bootstrap/Registry.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneNode.h"
#include "game/subobj/G25Pending.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG25;
using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

namespace {

// Each mesh of the Object3D gets the shader (mesh slot 7, +0x1c). Object3D's
// GetMesh (MA 0x00054310) adds a reference to the mesh. OpenMA: it is
// released again (the original keeps it: memory only).
void setMeshShaders(engine::Object3D& object, engine::VertexShaderRef* shader) {
    const auto count = static_cast<std::int32_t>(object.meshes().size()); // (+0x16c - +0x168) / 4
    for (std::int32_t i = 0; i < count; ++i) {
        engine::mgMesh* mesh = object.mesh(static_cast<std::uint32_t>(i));
        if (mesh == nullptr) // OpenMA: a failed copy leaves a null mesh
            continue;
        mesh->setVertexShader(shader); // slot 7 (+0x1c)
        mesh->release();               // slot 29
    }
}

} // namespace

// MA 0x00158070 MAModSubObjectTreeRustle::MAModSubObjectTreeRustle
MAModSubObjectTreeRustle::MAModSubObjectTreeRustle() = default;

// MA 0x00158370 MAModSubObjectTreeRustle::Create
std::unique_ptr<MoeEntity> MAModSubObjectTreeRustle::create() {
    return std::make_unique<MAModSubObjectTreeRustle>();
}

// MA 0x00158420 (scalar deleting), MA 0x00158110 (the destructor), the
// listener's MA 0x00158360
MAModSubObjectTreeRustle::~MAModSubObjectTreeRustle() {
    if (m_shader)
        m_shader->release(); // slot 3 (+0x0c)
}

// MA 0x00158440 MAModSubObjectTreeRustle::Reset. OpenMA: the reference to a
// shader made by an earlier Reset is released (the original overwrites it:
// memory only; meshes that have it keep their own reference).
bool MAModSubObjectTreeRustle::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    engine::VertexShaderRef* previous = m_shader;
    m_shader = pending::TreeRustleShader_Create(); // MA 0x00194c80
    if (m_shader)                                  // OpenMA: none while unit G23 is pending
        m_shader->addRef();                        // slot 2 (+0x08)
    if (previous)
        previous->release();
    return true;
}

// MA 0x00158780 MAModSubObjectTreeRustle::OnRemove
void MAModSubObjectTreeRustle::onRemove() {
    if (m_meshesBound) {
        SceneNode* bound = node(); // slot 29
        if (!bound || bound->type() != engine::SceneNodeType::Object3D)
            return; // the parent's is skipped, as in the original
        setMeshShaders(*static_cast<engine::Object3D*>(bound), nullptr);
        m_meshesBound = false;
    }
    MAModSubObject::onRemove(); // MA 0x001226b0
}

// MA 0x001582d0 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjectTreeRustle only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjectTreeRustle::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectTreeRustle"))) {
        const auto& m = static_cast<const MAModSubObjectTreeRustle&>(src);
        m_rustleFrequency = m.m_rustleFrequency;
        m_rustleStiffness = m.m_rustleStiffness;
        m_rustleScale = m.m_rustleScale;
        m_rampDistance = m.m_rampDistance;
        m_minBrightness = m.m_minBrightness;
        m_maxBrightness = m.m_maxBrightness;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x00158060 MAModSubObjectTreeRustle::GetClassInfo
const moe::ClassInfo* MAModSubObjectTreeRustle::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectTreeRustle");
    return info;
}

// MA 0x001582c0 (unnamed)
const char* MAModSubObjectTreeRustle::targetLabel() const {
    return "Tree Rustle (VS) - Node";
}

// MA 0x00158100 (unnamed)
const char* MAModSubObjectTreeRustle::helpText() const {
    return "Simulates tree rustling on the sub object";
}

// MA 0x001587f0 MAModSubObjectTreeRustle::Update
bool MAModSubObjectTreeRustle::isActiveNow() {
    SceneNode* bound = node(); // slot 29
    if (!bound || bound->type() != engine::SceneNodeType::Object3D)
        return true;
    if (!m_meshesBound) {
        // OpenMA: without a shader (unit G23 pending) the meshes keep theirs.
        if (m_shader)
            setMeshShaders(*static_cast<engine::Object3D*>(bound), m_shader);
        m_meshesBound = true;
    }
    pending::TreeRustleShader_setOrigin(m_shader, bound->worldPosition()); // MA 0x00194e90, 0x0004c900
    pending::TreeRustleShader_setStiffness(m_shader, m_rustleStiffness);   // MA 0x00194e30
    pending::TreeRustleShader_setFrequency(m_shader, m_rustleFrequency);   // MA 0x00194e50
    pending::TreeRustleShader_setScale(m_shader, m_rustleScale.x, m_rustleScale.y,
                                       m_rustleScale.z);                   // MA 0x00194e70
    pending::TreeRustleShader_setRampDistance(m_shader, m_rampDistance);   // MA 0x00194ef0
    pending::TreeRustleShader_setMinBrightness(m_shader, m_minBrightness); // MA 0x00194ed0
    pending::TreeRustleShader_setMaxBrightness(m_shader, m_maxBrightness); // MA 0x00194eb0
    return true;
}

// MA 0x00158910 MAModSubObjectTreeRustle::SaveProperties
bool MAModSubObjectTreeRustle::saveProperties(moe::PropertyBag& bag) {
    bag.set("RustleFrequency", Variant::makeFloat(m_rustleFrequency));
    bag.set("RustleStiffness", Variant::makeFloat(m_rustleStiffness));
    bag.set("RustleScaleX", Variant::makeFloat(m_rustleScale.x));
    bag.set("RustleScaleY", Variant::makeFloat(m_rustleScale.y));
    bag.set("RustleScaleZ", Variant::makeFloat(m_rustleScale.z));
    bag.set("RampDistance", Variant::makeFloat(m_rampDistance));
    bag.set("MinBrightness", Variant::makeFloat(m_minBrightness));
    bag.set("MaxBrightness", Variant::makeFloat(m_maxBrightness));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00158e30 MAModSubObjectTreeRustle::LoadProperties
bool MAModSubObjectTreeRustle::loadProperties(const moe::PropertyBag& bag) {
    const auto get = [&bag](const char* key, float value) {
        return bag.get(key, Variant::makeFloat(value)).asFloat(); // stored from the x87 return
    };
    m_rustleFrequency = get("RustleFrequency", m_rustleFrequency);
    m_rustleStiffness = get("RustleStiffness", m_rustleStiffness);
    m_rustleScale.x = get("RustleScaleX", m_rustleScale.x);
    m_rustleScale.y = get("RustleScaleY", m_rustleScale.y);
    m_rustleScale.z = get("RustleScaleZ", m_rustleScale.z);
    m_rampDistance = get("RampDistance", m_rampDistance);
    m_minBrightness = get("MinBrightness", m_minBrightness);
    m_maxBrightness = get("MaxBrightness", m_maxBrightness);
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

} // namespace ma::game
