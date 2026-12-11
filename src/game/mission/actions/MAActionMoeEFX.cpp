#include "game/mission/actions/MAActionMoeEFX.h"

#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/entity/MACorporal.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/MAAction.h"
#include "game/mission/triggers/MATriggerPoint.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0016a2b0 (unnamed; the constructor)
MAActionMoeEFX::MAActionMoeEFX() {
    markAsSubclass();
}

// MA 0x0016a4b0 MAActionMoeEFX::Create
std::unique_ptr<MoeEntity> MAActionMoeEFX::create() {
    return std::make_unique<MAActionMoeEFX>();
}

// MA 0x0016a2e0 (scalar deleting), MA 0x0016a1d0 (the destructor)
MAActionMoeEFX::~MAActionMoeEFX() = default;

// MA 0x0016a230
const char* MAActionMoeEFX::typeName() const {
    return "Action Moe EFX";
}

// MA 0x0016a300 (named maybe_MAActionMoeEFX::OnRemove; slot 11, PreActivate)
bool MAActionMoeEFX::preActivate() {
    bool ok = true;
    (void)World::get().sceneMgr(); // MA 0x000cb000, MA 0x0002fba0
    if (m_effectId != 0) {
        MoeEntity* effect =
            World::get().spawnTemplate(m_library, m_effectId, true, true, false); // MA 0x000cb450
        if (effect != nullptr && effect->isKindOf(action_ids::MAEffect())) {
            ok = m_library->preActivateTree(*effect); // MA 0x0006be30
            m_library->destroyEntityTree(*effect);    // MA 0x0006c840
        } else {
            ok = false;
        }
    }
    return MAAction::preActivate() && ok; // MA 0x001433e0
}

// MA 0x0016a1f0 MAActionMoeEFX::CopyFrom. OpenMA: from an MAActionMoeEFX
// only (the original reads src's +0x74 unchecked).
void MAActionMoeEFX::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(engine::classId("MAActionMoeEFX")))
        m_effectId = static_cast<const MAActionMoeEFX&>(src).m_effectId;
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016a1c0 MAActionMoeEFX::GetClassInfo
const moe::ClassInfo* MAActionMoeEFX::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionMoeEFX");
    return info;
}

// MA 0x0016a410 MAActionMoeEFX::Execute
void MAActionMoeEFX::perform(MoeEntity* source) {
    if (m_effectId == 0 || source == nullptr || !source->isKindOf(action_ids::MATriggerPoint()))
        return;
    MoeEntity* effect = World::get().spawnTemplate(m_library, m_effectId, true, true, true); // MA 0x000cb450
    if (effect == nullptr)
        return;
    // MA 0x00071640 (the library's root, +0x08), MA 0x0006bdc0
    // MoeEntityLibrary::FindFirstOfClass, MA 0x00070bc0 MoeTreeNode::AttachTo.
    // OpenMA: without a root or a terrain entity (a stand-in until MATerrain
    // is ported) the effect stays unattached; the original would crash.
    MoeEntity* root = m_library->root();
    MoeEntity* terrain =
        root != nullptr ? m_library->findFirstOfClass(*root, action_ids::MATerrain()) : nullptr;
    if (terrain != nullptr)
        effect->attachTo(terrain, true);
    // MA 0x000e5e30 MACorporal::GetPhysicsBody. OpenMA: a stand-in effect, or
    // a corporal without a body, has none (the original writes through it).
    MACorporal* corporal = asCorporal(effect);
    if (corporal == nullptr)
        return;
    if (engine::MoePhysicsBody* body = corporal->physicsBody())
        body->state().position = static_cast<MATriggerPoint*>(source)->point(); // +0x48 = trigger +0x90
    corporal->setCorporalFlags(corporal->corporalFlags() & ~corporal_flag::StaticModel);
}

// MA 0x0016a580 MAActionMoeEFX::SaveProperties
bool MAActionMoeEFX::saveProperties(moe::PropertyBag& bag) {
    bag.set("Moe Effect ID", Variant::makeUInt32(m_effectId));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016a660 MAActionMoeEFX::LoadProperties
bool MAActionMoeEFX::loadProperties(const moe::PropertyBag& bag) {
    m_effectId = bag.get("Moe Effect ID", Variant::makeUInt32(m_effectId)).asUInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
