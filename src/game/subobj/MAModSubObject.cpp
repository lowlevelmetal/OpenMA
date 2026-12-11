#include "game/subobj/MAModSubObject.h"

#include "core/Math.h"
#include "core/Random.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/entity/MACorporal.h"
#include "game/gui/ComponentColor.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "game/mission/ResourceCache.h"
#include "game/subobj/MAModSubObjectEffect.h"
#include "game/world/World.h"
#include "game/world/environment/MAEnvironment.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"
#include "vfs/FileManager.h"

#include <algorithm>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

namespace {

// The target's fields the gate and the binding read (unit G04's MACorporal:
// +0x9c its flags, slot 26 the warning level, +0xa8 its model). OpenMA: a
// target that is no MACorporal (a stand-in of a class not ported yet) has no
// flags, no warning level and no model.
std::uint32_t targetFlags(MoeEntity& target) {
    const MACorporal* corporal = asCorporal(&target);
    return corporal != nullptr ? corporal->corporalFlags() : 0;
}

std::int32_t targetWarningLevel(MoeEntity& target) {
    MACorporal* corporal = asCorporal(&target);
    return corporal != nullptr ? corporal->slot26() : 0;
}

SceneNode* targetModel(MoeEntity& target) {
    const MACorporal* corporal = asCorporal(&target);
    return corporal != nullptr ? corporal->sceneNode() : nullptr;
}

} // namespace

// MA 0x001225f0 MAModSubObject::MAModSubObject
MAModSubObject::MAModSubObject() {
    m_flags |= engine::moe_flag::Flag100;
}

// MA 0x00122a60 MAModSubObject::Create
std::unique_ptr<MoeEntity> MAModSubObject::create() {
    return std::make_unique<MAModSubObject>();
}

// MA 0x00122b10 MAModSubObject::`scalar deleting dtor', MA 0x00122680
// MAModSubObject::~MAModSubObject (and the listener's MA 0x00122670).
// OpenMA: a listener still on its node leaves it (the original relies on
// OnRemove having run), so that the node never calls a destroyed modifier.
MAModSubObject::~MAModSubObject() {
    if (m_node && m_listening)
        m_node->detachObserver(&m_listener);
}

// MA 0x00122450 (unnamed)
const char* MAModSubObject::typeName() const {
    return "MAModSubObject";
}

// MA 0x00120950 MAModSubObject::Tick and MA 0x00122570 MoeEntitySubModifier::Tick.
// Slot 23's answer is dropped.
void MAModSubObject::update(std::uint32_t dtMs) {
    if (shouldRun())
        isActiveNow();
    MoeEntityModifier::update(dtMs); // MA 0x00127c00 (nothing)
}

// MA 0x00122440 MAModSubObject::Reset
bool MAModSubObject::activate() {
    return MoeEntitySubModifier::activate();
}

// MA 0x001226b0 MAModSubObject::OnRemove (its copy MA 0x001440e0
// MAModSubObject::OnRemoveShared is the slot of MASubObjRespondRotate,
// MASubObjRespondTranslate and most other subclasses)
void MAModSubObject::onRemove() {
    MoeEntitySubModifier::onRemove(); // MA 0x00124670 (nothing)
    if (m_node && m_listening) {
        m_node->detachObserver(&m_listener); // the node's Subject slot 2
        m_listening = false;
    }
}

// MA 0x001225a0 MAModSubObject::CopyFrom. OpenMA: the fields are taken from a
// MAModSubObject only (the original asks whether src is one, ignores the
// answer and reads its +0xc8.. whatever it is).
void MAModSubObject::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObject"))) {
        const auto& m = static_cast<const MAModSubObject&>(src);
        m_resourceType = m.m_resourceType;
        m_minHeating = m.m_minHeating;
        m_maxHeating = m.m_maxHeating;
    }
    MoeEntitySubModifier::copyFrom(src, keepIdentity);
}

// MA 0x00122430 MAModSubObject::GetClassInfo
const moe::ClassInfo* MAModSubObject::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObject");
    return info;
}

// MA 0x00122580 (unnamed)
const char* MAModSubObject::targetLabel() const {
    return "null - Node";
}

// MA 0x00122590 MAModSubObject::IsActiveNow
bool MAModSubObject::isActiveNow() {
    return MoeEntitySubModifier::isActiveNow();
}

// MA 0x00122bf0 MAModSubObject::ShouldRun
bool MAModSubObject::shouldRun() {
    if (!m_enabled)
        return false;
    MoeEntity* t = target();
    if (!t)
        return true;
    // MACorporal +0x9c bit 20: frozen (a building waiting for its collapse).
    if ((targetFlags(*t) & 0x100000) != 0)
        return false;
    // The distance cull, which a few classes are exempt from.
    if (!MoeEntityLibrary::editorMode() && !t->isExactly(classId("MASky2")) &&
        !isExactly(classId("MAModSubObjectKillEntity")) && !t->isExactly(classId("MABuildingDestroyed")) &&
        !t->isExactly(classId("MACorporalDestroyed")) && !isNearAnyCamera(*t, kCullRadius))
        return false;
    if (const std::int32_t level = m_warningLevel; level != 0)
        return targetWarningLevel(*t) == level;
    // MoeEntity flag 0x100: an entity without hit points.
    if (t->hasFlag(engine::moe_flag::Flag100))
        return true;
    if (!m_targetIsMech) {
        // MAEntity +0x8c. OpenMA: a stand-in of a class not ported yet is at
        // full health.
        const MAEntity* entity = asMAEntity(t);
        const std::int32_t health = entity != nullptr ? entity->hitPercent() : 100;
        return m_minDamagePercent <= health && health <= m_maxDamagePercent;
    }
    // A 'Mech: the resource, the heat, then the front torso's armour.
    const MAMech* mech = static_cast<const MAMech*>(t);
    if (m_resourceType != kResourceNone && !mech->resourceInUse(m_resourceType)) // MA 0x000ef020
        return false;
    const std::int32_t heat = mech->heatPercent(); // +0x59c
    // The upper bound of the heat is MaxDamagePercent, not MaxHeating (the
    // original's; the data relies on it).
    if (heat < m_minHeating || heat > m_maxDamagePercent)
        return false;
    // MA 0x00104e90 MechArmor::GetPercent(0) of the 'Mech's armour (+0x1e4).
    MechArmor* frontArmor = mech->armor();
    const std::int32_t armor = frontArmor != nullptr ? frontArmor->percent(0) : 0;
    // An effect modifier's effect (MAModSubObjectEffect +0xe0).
    const auto effectNode = [this]() -> SceneNode* {
        if (!isExactly(classId("MAModSubObjectEffect")))
            return nullptr;
        return static_cast<MAModSubObjectEffect*>(this)->effect();
    };
    if (m_minDamagePercent <= armor && armor <= m_maxDamagePercent) {
        // Entering the range starts the effect (event 200).
        if (!m_wasInRange) {
            if (SceneNode* fx = effectNode())
                engine::mgfx::SceneNode::from(fx)->triggerEvent(200); // MA 0x0020e330
        }
        m_wasInRange = true;
        return true;
    }
    if (m_wasInRange) {
        // Leaving it resets the modifier (slot 9) and stops the effect (201).
        m_wasInRange = false;
        activate();
        if (SceneNode* fx = effectNode())
            engine::mgfx::SceneNode::from(fx)->triggerEvent(201); // MA 0x0020e330
    }
    return false;
}

// MA 0x00122b30 MAModSubObject::GetNode
SceneNode* MAModSubObject::node() {
    if (MoeEntityLibrary::editorMode() && m_node)
        return m_node;
    if (m_bindPending) {
        m_bindPending = false;
        if (!bindNode(2)) {
            m_enabled = false;
            return nullptr;
        }
        MoeEntity* t = target();
        if (t->isExactly(classId("MAMech"))) {
            // MA 0x00104f30 MechArmor::LocationFromHitNode.
            MechArmor* mechArmor = static_cast<MAMech*>(t)->armor(); // +0x1e4
            m_armorLocation = mechArmor != nullptr ? mechArmor->locationFromHitNode(m_node) : -1;
            m_targetIsMech = true;
        }
        return m_node;
    }
    SceneNode* bound = m_node;
    if (bound && (bound->flags() & engine::node_flags::kActiveInSwitch) == 0) {
        unbindNode();
        bindNode(1);
    }
    return bound;
}

// MA 0x00122dd0 MAModSubObject::SaveProperties
bool MAModSubObject::saveProperties(moe::PropertyBag& bag) {
    bag.set("ResourceType", Variant::makeInt32(m_resourceType));
    bag.set("MinHeating", Variant::makeInt32(m_minHeating));
    bag.set("MaxHeating", Variant::makeInt32(m_maxHeating));
    return MoeEntitySubModifier::saveProperties(bag);
}

// MA 0x00122fe0 MAModSubObject::LoadProperties
bool MAModSubObject::loadProperties(const moe::PropertyBag& bag) {
    m_resourceType = bag.get("ResourceType", Variant::makeInt32(m_resourceType)).asInt32();
    m_minHeating = bag.get("MinHeating", Variant::makeInt32(m_minHeating)).asInt32();
    m_maxHeating = bag.get("MaxHeating", Variant::makeInt32(m_maxHeating)).asInt32();
    return MoeEntitySubModifier::loadProperties(bag);
}

// MA 0x00122840 MAModSubObject::BindNode. The descriptions the original reads
// for its error text (MA 0x0006d9a0, slot 4) have no effect and are left out.
bool MAModSubObject::bindNode(std::int32_t findMode) {
    MoeEntity* t = target();
    if (!t) {
        setPendingDelete(true);
        return false;
    }
    // The original asks whether the target is an MACorporal (0x387df4) and
    // ignores the answer.
    SceneNode* model = targetModel(*t);
    if (!model)
        return false;
    SceneNode* found = model->findByHash(m_nameHash, findMode); // slot 22
    if (!found)
        return false;
    found->attachObserver(&m_listener); // the node's Subject slot 1
    m_node = found;
    m_listening = true;
    return true;
}

// MA 0x00122930 MAModSubObject::UnbindNode
bool MAModSubObject::unbindNode() {
    if (m_node) {
        m_node->detachObserver(&m_listener);
        m_listening = false;
        m_node = nullptr;
    }
    return true;
}

// MA 0x00122970 MAModSubObject::NodeListener::OnEvent
bool MAModSubObject::NodeListener::notify(engine::Subject* subject, std::int32_t event) {
    (void)subject;
    if (event == static_cast<std::int32_t>(engine::SceneEvent::Destroyed)) {
        m_owner.m_listening = false; // +0xdc
        m_owner.m_enabled = false;   // +0x94
        m_owner.m_node = nullptr;    // +0xb4
    }
    return true;
}

// MA 0x00122990 MAModSubObject::IsNearAnyCamera
bool MAModSubObject::isNearAnyCamera(MoeEntity& entity, float radius) const {
    if (!entity.library())
        return false;
    SceneNode* model = targetModel(entity);
    if ((targetFlags(entity) & 0x100) != 0 || !model)
        return true;
    const Vec3 position = model->worldPosition();
    // MA 0x00011820 CameraManager::Get (made on first use; the original's
    // test of its answer never fails).
    for (const MACamera* camera : CameraManager::get().cameras()) {
        if (!camera->viewEnabled()) // +0xba
            continue;
        const Vec3 at = camera->position(); // +0xa0
        const X87 dx = X87(at.x) - X87(position.x);
        const X87 dy = X87(at.y) - X87(position.y);
        const X87 dz = X87(at.z) - X87(position.z);
        const X87 d2 = (dz * dz + dx * dx) + dy * dy;
        float reach = camera->farPlane(); // +0xb0
        if (radius > reach)
            reach = radius;
        const X87 r = reach;
        if (d2 < r * r)
            return true;
    }
    return false;
}

// MA 0x0015e750 MAModSubObject::StepClamp
bool MAModSubObject::stepClamp(float& value, float rate, float sign, float min, float max) {
    const X87 v = engine::gameTimer().frameDt() * X87(rate) * X87(sign) + X87(value);
    value = static_cast<float>(v);
    if (v > X87(max)) {
        value = max;
        return true;
    }
    if (v < X87(min)) {
        value = min;
        return true;
    }
    return false;
}

// MA 0x00149520 MAModSubObject::PrecacheEffect. The original first reads the
// World's +0x28 (MA 0x000c6eb0) and drops it.
bool MAModSubObject::precacheEffect(const std::string& effectFile) {
    bool ok = true;
    if (!effectFile.empty()) {
        if (!World::get().resourceCache()->preloadEffect(effectFile))
            ok = false;
    }
    const bool parent = true; // MA 0x00011690, the parent's PreActivate
    return parent && ok;
}

const char* MAModSubObject::respondLabel(std::string& label, const char* prefix, std::int32_t state) {
    label = prefix;
    if (state == kRespondNone)
        label += "None";
    else if (state == kRespondActivate)
        label += "Activate";
    else if (state == kRespondDeactivate)
        label += "Deactivate";
    return label.c_str();
}

bool MAModSubObject::effectFileExists(const std::string& file, std::string& error) {
    if (file.empty())
        return true;
    // MA 0x00026790 FileManager::Get: the World's default file manager
    // (OpenMA: set by the application; none skips the check).
    const vfs::FileManager* files = World::defaultFileManager();
    if (files && !files->exists(file)) { // MA 0x00024920 File::Exists
        // Formatted into the debug text buffer (MA 0x00200d70) and copied.
        error = "Effect file '" + file + "' does not exist";
        return false;
    }
    return true;
}

// MA 0x00145f00 (named MAModSubObject::BindVertexShaderToMeshes)
void MAModSubObject::bindVertexShaderToMeshes(SceneNode* node, engine::VertexShaderRef* shader,
                                              std::array<std::uint8_t, 4>& colour, bool materialColour) {
    if (!node)
        return;
    // The global light colour as A8R8G8B8 (bytes B, G, R, A).
    std::uint32_t global = 0;
    // OpenMA: the scene manager is the World's (+0x14); without one (the
    // World not ported yet) the colour stays 0.
    if (engine::SceneMgr* scene = World::get().sceneMgr())
        scene->getGlobalLightColor(&global);
    // The directional colour's B, G, R bytes. OpenMA: 0 without an
    // environment, where the original leaves them uninitialised.
    std::array<std::uint8_t, 3> directional{};
    if (!MoeEntityLibrary::editorMode()) {
        if (MAEnvironment* environment = MAEnvironment::get()) {                    // MA 0x000d4ee0
            const std::array<float, 4> d = environment->directionalColor();         // MA 0x000d4e00
            const std::uint32_t argb = ColorF{{d[0], d[1], d[2], d[3]}}.toPacked(); // MA 0x000d4ef0
            directional[2] = static_cast<std::uint8_t>(argb >> 16);
            directional[1] = static_cast<std::uint8_t>(argb >> 8);
            directional[0] = static_cast<std::uint8_t>(argb);
        }
    } else {
        directional = {0xff, 0xff, 0xff};
    }
    if (node->type() != engine::SceneNodeType::Object3D)
        return;
    const auto clampByte = [](std::int32_t v) -> std::uint8_t {
        if (v > 0xff)
            return 0xff;
        if (v < 0)
            return 0;
        return static_cast<std::uint8_t>(v);
    };
    auto* object = static_cast<engine::Object3D*>(node);
    for (std::int32_t i = 0; i < static_cast<std::int32_t>(object->meshes().size()); ++i) { // +0x168
        engine::mgMesh* mesh = object->mesh(static_cast<std::uint32_t>(i));                 // MA 0x00054310
        if (mesh == nullptr) // OpenMA: a failed copy leaves a null mesh
            continue;
        engine::VertexGroup* part = nullptr;
        mesh->vertexData(&part);       // slot 8
        mesh->setVertexShader(shader); // slot 7
        if (part != nullptr)           // OpenMA: the original releases it unchecked
            part->release();           // slot 9
        engine::mgMaterialBase* material = nullptr;
        mesh->material(&material); // slot 10
        // Material slot 9 (+0x24, MA 0x0003c840). OpenMA: the mesh may have no
        // material.
        std::array<std::uint8_t, 4> diffuse{0, 0, 0, 0xff};
        if (material != nullptr)
            material->diffuse(diffuse.data());
        if (materialColour) {
            colour = diffuse;
        } else {
            const auto channel = [&](int c) {
                const std::int32_t g = static_cast<std::int32_t>((global >> (8 * c)) & 0xff);
                return clampByte(static_cast<std::int32_t>(diffuse[static_cast<std::size_t>(c)]) + (g >> 1) +
                                 (directional[static_cast<std::size_t>(c)] >> 1) - 0x80);
            };
            colour[2] = channel(2);
            colour[1] = channel(1);
            colour[0] = channel(0);
        }
        if (material != nullptr) // OpenMA: the mesh may have no material
            material->release(); // slot 14 (+0x38)
        mesh->release();         // slot 29
    }
}

} // namespace ma::game
