#include "game/subobj/MAModSubObjectMoeEFX.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "game/entity/MACorporal.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

namespace {

// The target's body heading (MA 0x000e5e30 MACorporal::GetPhysicsBody, +0x74).
// OpenMA: a target that is no corporal, or has no body, has heading 0 (the
// original reads through the body unchecked).
float targetHeading(MoeEntity* target) {
    const MACorporal* corporal = asCorporal(target);
    const engine::MoePhysicsBody* body = corporal != nullptr ? corporal->physicsBody() : nullptr;
    return body != nullptr ? body->state().heading : 0.0f;
}

} // namespace

// MA 0x0014ae50 MAModSubObjectMoeEFX::MAModSubObjectMoeEFX
MAModSubObjectMoeEFX::MAModSubObjectMoeEFX() = default;

// MA 0x0014b6e0 MAModSubObjectMoeEFX::Create
std::unique_ptr<MoeEntity> MAModSubObjectMoeEFX::create() {
    return std::make_unique<MAModSubObjectMoeEFX>();
}

// MA 0x0014af00 (scalar deleting), MA 0x0014aa50 (the destructor), the
// listener's MA 0x0014ae40
MAModSubObjectMoeEFX::~MAModSubObjectMoeEFX() = default;

// MA 0x0014bd80 (named maybe_MAModSubObjectMoeEFX::ResolveTemplate)
bool MAModSubObjectMoeEFX::validate(void* context, std::string& error) {
    if (!MAModSubObject::validate(context, error)) // MA 0x00170970
        return false;
    MoeEntityLibrary* templates = library() != nullptr ? library()->templateLibrary() : nullptr; // +0x20
    if (templates != nullptr && m_effectId != 0 && templates->findByUid(m_effectId, true) == nullptr) {
        // Formatted into the debug text buffer (MA 0x00200d70) and copied;
        // the format's %d prints the UID signed.
        error = std::format("{} effect template ({}) is missing", targetLabel(),
                            static_cast<std::int32_t>(m_effectId));
        return false;
    }
    return true;
}

// MA 0x0014ad00 MAModSubObjectMoeEFX::Tick
void MAModSubObjectMoeEFX::update(std::uint32_t dtMs) {
    m_lastDtMs = dtMs;
    MAModSubObject::update(dtMs); // MA 0x00122570
}

// MA 0x0014aaa0 MAModSubObjectMoeEFX::Reset
bool MAModSubObjectMoeEFX::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_spawnedUid = 0;
    m_spawnPending = true;
    return true;
}

// MA 0x0014b060 MAModSubObjectMoeEFX::OnRemove
void MAModSubObjectMoeEFX::onRemove() {
    if (m_spawnedUid != 0 && library() != nullptr) {
        if (MoeEntity* spawned = library()->findByUid(m_spawnedUid, true)) { // MA 0x0006bf50
            if (!MoeEntityLibrary::editorMode() && spawned->isExactly(classId("MARubble"))) {
                const MACorporal* rubble = asCorporal(spawned);
                if (SceneNode* model = rubble != nullptr ? rubble->sceneNode() : nullptr) { // +0xa8
                    asCorporal(spawned)->setFlag19(false);                                  // MA 0x000c6c90
                    model->setOwner(nullptr);                                               // MA 0x0004c160
                }
            }
            spawned->setPendingDelete(true); // MA 0x0006d6a0
            m_spawnedUid = 0;
        }
    }
    MAModSubObject::onRemove(); // MA 0x001226b0
}

// MA 0x0014b600 MAModSubObjectMoeEFX::Preload
bool MAModSubObjectMoeEFX::preActivate() {
    bool ok = true;
    if (library() != nullptr && m_effectId != 0) {
        World& world = World::get();
        MoeEntity* spawned = world.spawnTemplate(library(), m_effectId, true, true, false); // MA 0x000cb450
        if (spawned == nullptr) {
            world.reportError(this, std::format("{}: Template ID {} does not exist in the global database",
                                                targetLabel(), static_cast<std::int32_t>(m_effectId))
                                        .c_str()); // MA 0x000c71b0
            ok = false;
        } else {
            ok = library()->preActivateTree(*spawned); // MA 0x0006be30
            if (!ok) {
                // The spawn's description (MA 0x0006d9a0), template (MA
                // 0x0006d530, printed signed by %d) and type name (slot 4).
                world.reportError(this, std::format("{}: Failed to precache {}({}) {}", targetLabel(),
                                                    spawned->description(),
                                                    static_cast<std::int32_t>(spawned->templateId()),
                                                    spawned->typeName())
                                            .c_str());
            }
            library()->destroyEntityTree(*spawned); // MA 0x0006c840
        }
    }
    const bool parent = true; // MA 0x00011690, the parent's PreActivate
    return parent && ok;
}

// MA 0x0014ad50 MAModSubObjectMoeEFX::CopyFrom. OpenMA: the fields are taken
// from a MAModSubObjectMoeEFX only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjectMoeEFX::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectMoeEFX"))) {
        const auto& m = static_cast<const MAModSubObjectMoeEFX&>(src);
        m_effectId = m.m_effectId;
        m_scale = m.m_scale;
        m_maxScale = m.m_maxScale;
        m_minScale = m.m_minScale;
        m_scaleDelta = m.m_scaleDelta;
        m_spawnedUid = m.m_spawnedUid;
        m_offsetDelta = m.m_offsetDelta;
        m_orientation = m.m_orientation;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x0014aa40 MAModSubObjectMoeEFX::GetClassInfo
const moe::ClassInfo* MAModSubObjectMoeEFX::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectMoeEFX");
    return info;
}

// MA 0x0014ad20 (unnamed)
const char* MAModSubObjectMoeEFX::targetLabel() const {
    return "Entity Effect";
}

// MA 0x0014aa80 (unnamed)
const char* MAModSubObjectMoeEFX::helpText() const {
    return "Attaches an Entity Effect to the sub object";
}

// MA 0x0014b790 MAModSubObjectMoeEFX::Update
bool MAModSubObjectMoeEFX::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    if (m_spawnPending) {
        m_spawnPending = false;
        m_captureScale = true;
        if (!MoeEntityLibrary::editorMode()) {
            if (SceneNode* bound = node())                                            // slot 29
                spawnEffectEntity(m_effectId, bound->worldPosition(), 0, 0.0f, 0.0f); // MA 0x0004c900
        } else if (library() != nullptr && m_effectId != 0) {
            MoeEntity* spawned =
                World::get().spawnTemplate(library(), m_effectId, true, false, false); // MA 0x000cb450
            if (spawned == nullptr)
                return false;
            MACorporal* corporal = asCorporal(spawned);
            if (corporal != nullptr)
                corporal->loadMtb(false, true); // MA 0x000e9b20
            // MA 0x0006d920 MoeTreeNode::TraversePreOrderThis with MA 0x0014aa90
            // (slot 9 on each, true).
            engine::traversePreOrder(*spawned, [](MoeEntity& e) {
                e.activate();
                return true;
            });
            if (corporal != nullptr)
                corporal->setFlag12(false); // MA 0x000cec00
            m_spawnedUid = spawned->uid();
            placeEffectEntity();
        }
    }
    if (m_spawnedUid == 0 || library() == nullptr)
        return true;
    MoeEntity* spawned = library()->findByUid(m_spawnedUid, true); // MA 0x0006bf50
    if (spawned == nullptr)
        return true;
    // The original asks whether the spawn is an MACorporal (MA 0x0006d630)
    // and reads its model (+0xa8) whatever the answer.
    MACorporal* corporal = asCorporal(spawned);
    SceneNode* model = corporal != nullptr ? corporal->sceneNode() : nullptr;
    if (model == nullptr)
        return true;
    if (m_captureScale) {
        m_captureScale = false;
        m_scale = model->scale(); // MA 0x0004c240
    }
    // MA 0x0015e750 MAModSubObject::StepClamp: every axis bounded below by
    // MinScale.x (the original's).
    stepClamp(m_scale.x, m_scaleDelta.x, 1.0f, m_minScale.x, m_maxScale.x);
    stepClamp(m_scale.y, m_scaleDelta.y, 1.0f, m_minScale.x, m_maxScale.y);
    stepClamp(m_scale.z, m_scaleDelta.z, 1.0f, m_minScale.x, m_maxScale.z);
    model->setScale(m_scale); // slot 14 (+0x38)
    // MA 0x000e5e30 MACorporal::GetPhysicsBody. OpenMA: a corporal without a
    // body takes no heading (the original writes through it).
    if (engine::MoePhysicsBody* body = corporal->physicsBody())
        body->state().heading = m_orientation; // +0x74
    if (MoeEntityLibrary::editorMode()) {
        // MA 0x0006d920 with MA 0x0014ad30 MAModSubObjectMoeEFX::TickCallback
        // (slot 7 on each with the remembered step, true).
        const std::uint32_t dtMs = m_lastDtMs;
        engine::traversePreOrder(*spawned, [dtMs](MoeEntity& e) {
            e.update(dtMs);
            return true;
        });
    }
    return true;
}

// MA 0x0014b990 MAModSubObjectMoeEFX::SaveProperties
bool MAModSubObjectMoeEFX::saveProperties(moe::PropertyBag& bag) {
    bag.set("MAEffectID", Variant::makeUInt32(m_effectId));
    bag.set("MinScale", Variant::makeVec3(m_minScale));
    bag.set("MaxScale", Variant::makeVec3(m_maxScale));
    bag.set("ScaleDelta", Variant::makeVec3(m_scaleDelta));
    bag.set("OffsetDelta", Variant::makeVec3(m_offsetDelta));
    bag.set("Orientation", Variant::makeFloat(m_orientation));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x0014be40 MAModSubObjectMoeEFX::LoadProperties
bool MAModSubObjectMoeEFX::loadProperties(const moe::PropertyBag& bag) {
    m_effectId = bag.get("MAEffectID", Variant::makeUInt32(m_effectId)).asUInt32();
    m_minScale = bag.get("MinScale", Variant::makeVec3(m_minScale)).asVec3();
    m_maxScale = bag.get("MaxScale", Variant::makeVec3(m_maxScale)).asVec3();
    m_scaleDelta = bag.get("ScaleDelta", Variant::makeVec3(m_scaleDelta)).asVec3();
    m_offsetDelta = bag.get("OffsetDelta", Variant::makeVec3(m_offsetDelta)).asVec3();
    m_orientation = bag.get("Orientation", Variant::makeFloat(m_orientation)).asFloat();
    return MAModSubObject::loadProperties(bag);
}

// MA 0x0014b4f0 MAModSubObjectMoeEFX::SpawnEffectEntity
void MAModSubObjectMoeEFX::spawnEffectEntity(std::uint32_t templateUid, const Vec3& position,
                                             std::int32_t unused, float pitch, float roll) {
    (void)unused;
    if (templateUid == 0)
        return;
    MoeEntity* spawned =
        World::get().spawnTemplate(library(), templateUid, true, true, true); // MA 0x000cb450
    if (spawned == nullptr)
        return;
    // MA 0x00070bc0 MoeTreeNode::AttachTo(the terrain entity 0x00387d34, at
    // the end). OpenMA: not while the terrain entity (unit G17) is pending.
    if (MoeEntity* terrain = MATerrain::instance())
        spawned->attachTo(terrain, true);
    MACorporal* corporal = asCorporal(spawned);
    engine::MoePhysicsBody* body = corporal != nullptr ? corporal->physicsBody() : nullptr; // MA 0x000e5e30
    const float heading = targetHeading(target());                                          // MA 0x002139d0
    m_offsetDelta = rotateY(m_offsetDelta, static_cast<float>(X87(heading) * X87(kDegToRad)));
    m_orientation = static_cast<float>(X87(heading) + X87(m_orientation));
    // OpenMA: a spawn that is no corporal, or has no body, is not placed (the
    // original writes through the body unchecked).
    if (body != nullptr) {
        engine::MoeMotionState& state = body->state(); // +0x48
        state.position.x = static_cast<float>(X87(position.x) + X87(m_offsetDelta.x));
        state.position.y = static_cast<float>(X87(m_offsetDelta.y) + X87(position.y));
        state.position.z = static_cast<float>(X87(m_offsetDelta.z) + X87(position.z));
        state.heading = heading; // +0x74
        state.pitch = pitch;     // +0x78
        state.roll = roll;       // +0x7c
    }
    if (corporal != nullptr)
        corporal->setCorporalFlags(corporal->corporalFlags() &
                                   ~corporal_flag::StaticModel); // +0x9c &= ~0x1000
    m_spawnedUid = spawned->uid();                               // +0x28
}

// MA 0x0014af20 MAModSubObjectMoeEFX::PlaceEffectEntity
void MAModSubObjectMoeEFX::placeEffectEntity() {
    if (m_spawnedUid == 0 || library() == nullptr)
        return;
    MoeEntity* spawned = library()->findByUid(m_spawnedUid, true); // MA 0x0006bf50
    if (spawned == nullptr)
        return;
    SceneNode* bound = node(); // slot 29
    if (bound == nullptr)
        return;
    MACorporal* corporal = asCorporal(spawned); // MA 0x0006d630 (asked, the answer ignored)
    SceneNode* model = corporal != nullptr ? corporal->sceneNode() : nullptr; // +0xa8
    if (model == nullptr)
        return;
    if (model->parent() == nullptr) {
        if (engine::SceneMgr* scene = World::get().sceneMgr()) // MA 0x0002fba0
            scene->addToScene(model, 1, true);                 // MA 0x0004b670
    }
    if (!MoeEntityLibrary::editorMode()) {
        const float heading = targetHeading(target()); // MA 0x002139d0, MA 0x000e5e30
        m_offsetDelta = rotateY(m_offsetDelta, static_cast<float>(X87(heading) * X87(kDegToRad)));
        m_orientation = static_cast<float>(X87(heading) + X87(m_orientation));
    }
    Vec3 at = bound->worldPosition(); // MA 0x0004c900
    model->setPosition(Vec3{static_cast<float>(X87(m_offsetDelta.x) + X87(at.x)),
                            static_cast<float>(X87(m_offsetDelta.y) + X87(at.y)),
                            static_cast<float>(X87(m_offsetDelta.z) + X87(at.z))}); // slot 12 (+0x30)
    at = bound->worldPosition();
    corporal->setPosition(Vec3{static_cast<float>(X87(at.x) + X87(m_offsetDelta.x)),
                               static_cast<float>(X87(m_offsetDelta.y) + X87(at.y)),
                               static_cast<float>(X87(m_offsetDelta.z) + X87(at.z))}); // MA 0x000e76b0
}

} // namespace ma::game
