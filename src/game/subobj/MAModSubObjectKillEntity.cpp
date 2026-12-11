#include "game/subobj/MAModSubObjectKillEntity.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

// MA 0x0015b3f0 MAModSubObjectKillEntity::MAModSubObjectKillEntity
MAModSubObjectKillEntity::MAModSubObjectKillEntity() = default;

// MA 0x0015b5b0 MAModSubObjectKillEntity::Create
std::unique_ptr<MoeEntity> MAModSubObjectKillEntity::create() {
    return std::make_unique<MAModSubObjectKillEntity>();
}

// MA 0x0015b6a0 MAModSubObjectKillEntity::`scalar deleting dtor', MA
// 0x0015b430 MAModSubObjectKillEntity::~MAModSubObjectKillEntity (the
// listener's MA 0x0015b5a0)
MAModSubObjectKillEntity::~MAModSubObjectKillEntity() = default;

// MA 0x0015b460 MAModSubObjectKillEntity::Reset
bool MAModSubObjectKillEntity::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_firstFrame = true;
    return true;
}

// MA 0x0015b560 MAModSubObjectKillEntity::CopyFrom. OpenMA: the flag is taken
// from a MAModSubObjectKillEntity only (the original asks, ignores the answer
// and reads src's field whatever src is).
void MAModSubObjectKillEntity::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectKillEntity")))
        m_killBranchOnly = static_cast<const MAModSubObjectKillEntity&>(src).m_killBranchOnly;
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x0015b3e0 MAModSubObjectKillEntity::GetClassInfo
const moe::ClassInfo* MAModSubObjectKillEntity::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectKillEntity");
    return info;
}

// MA 0x0015b4e0 (unnamed)
const char* MAModSubObjectKillEntity::targetLabel() const {
    return "Kill - Entity";
}

// MA 0x0015b790 MAModSubObjectKillEntity::Update. With KillBranchOnly the
// original reads the World's scene manager (World::Get, MA 0x0002fba0) before
// the node goes, and drops it. OpenMA: a modifier without a parent or a
// target deletes nothing (the original calls through the null pointer; a
// modifier of a loaded tree always has both).
bool MAModSubObjectKillEntity::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    if (m_firstFrame) {
        m_firstFrame = false;
        if (MoeEntityLibrary::editorMode())
            showTreeRecursive(findRootNode(bound), true);
    }
    if (MoeEntityLibrary::editorMode()) {
        if (m_killBranchOnly)
            bound->setVisible(false, 1); // MA 0x0004c180
        return true;
    }
    if (m_killBranchOnly) {
        if (MoeEntity* branch = parent())
            branch->setPendingDelete(true); // MA 0x0006d6a0
        bound->destroyTree();               // slot 4 (+0x10)
        return true;
    }
    if (MoeEntity* victim = target()) // MA 0x002139d0
        victim->setPendingDelete(true);
    return true;
}

// MA 0x0015b850 MAModSubObjectKillEntity::SaveProperties
bool MAModSubObjectKillEntity::saveProperties(moe::PropertyBag& bag) {
    bag.set("Delay", Variant::makeUInt32(m_startTime)); // the schedule's StartTime (+0x74)
    bag.set("KillBranchOnly", Variant::makeInt32(m_killBranchOnly ? 1 : 0));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x0015b9d0 MAModSubObjectKillEntity::LoadProperties. The answer is the
// parent's (nothing reads it).
bool MAModSubObjectKillEntity::loadProperties(const moe::PropertyBag& bag) {
    m_delay = bag.get("Delay", Variant::makeUInt32(m_delay)).asUInt32();
    m_killBranchOnly = bag.get("KillBranchOnly", Variant::makeInt32(m_killBranchOnly ? 1 : 0)).asInt32() != 0;
    const bool loaded = MAModSubObject::loadProperties(bag); // MA 0x00122fe0
    if (m_delay != 0) {
        m_startTime = m_delay;
        m_timingFlags |= kUseStartTime;
    }
    return loaded;
}

// MA 0x0015b4f0 MAModSubObjectKillEntity::ShowTreeRecursive
void MAModSubObjectKillEntity::showTreeRecursive(SceneNode* node, bool show) {
    if (!node)
        return;
    node->setVisible(show, 1); // MA 0x0004c180
    engine::ChildIterator it{};
    node->childBegin(it, engine::kActiveChildren); // slot 17
    while (SceneNode* child = node->childNext(it, engine::kActiveChildren))
        showTreeRecursive(child, show);
}

// MA 0x0015b750 MAModSubObjectKillEntity::FindRootNode
SceneNode* MAModSubObjectKillEntity::findRootNode(SceneNode* node) {
    node->setVisible(false, 1); // MA 0x0004c180
    while (SceneNode* up = node->parent()) {
        node = up;
        node->setVisible(false, 1);
    }
    return node;
}

} // namespace ma::game
