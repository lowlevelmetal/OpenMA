#include "game/ai/MAAIGroup.h"

#include "engine/bootstrap/Registry.h"
#include "game/ai/G13Pending.h"
#include "game/ai/MAEvent.h"
#include "game/mech/MAMover.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

namespace {

// The event's first MABehavior child (MoeEntity::FindChildOfClass).
MoeEntity* firstBehavior(const MAEvent& event) {
    return event.findChildOfClass(classId("MABehavior")); // MA 0x0006d6f0
}

} // namespace

// MA 0x00126980 (the constructor)
MAAIGroup::MAAIGroup() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00126af0 MAAIGroup::Create
std::unique_ptr<MoeEntity> MAAIGroup::create() {
    return std::make_unique<MAAIGroup>();
}

// MA 0x001269c0 MAAIGroup::ScalarDeletingDtor, MA 0x001267e0
MAAIGroup::~MAAIGroup() = default;

// MA 0x0013ca90 (named MAEntityShared_IsValidParent_13ca90)
bool MAAIGroup::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return MoeEntity::isValidParent(parent); // MA 0x00070d30 (true)
}

// MA 0x00126820
const char* MAAIGroup::typeName() const {
    return "AI Orders";
}

// MA 0x00126a40 MAAIGroup::Update
void MAAIGroup::update(std::uint32_t dtMs) {
    MoeEntity* found = findChildOfClass(classId("MAEvent")); // MA 0x0006d6f0
    while (found != nullptr && !static_cast<MAEvent*>(found)->triggered())
        found = found->findNextSiblingOfClass(classId("MAEvent")); // MA 0x0006d760
    if (found != nullptr) {
        auto* event = static_cast<MAEvent*>(found);
        event->setTriggered(false);
        if (m_activeEvent == nullptr) {
            m_activeEvent = event;
            m_changed = true;
            if (MoeEntity* behavior = firstBehavior(*event))
                m_behavior = behavior;
        } else if (m_activeEvent->priority() <= event->priority()) {
            setActiveEvent(event); // MA 0x001268a0
        }
    }
    MAEntity::update(dtMs); // MA 0x00103310
}

// MA 0x001269e0 (named maybe_MAAIGroup::Activate)
bool MAAIGroup::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    selectInitialEvent(); // MA 0x00126910
    if (MAMover* mover = asMover(parent())) {
        if (MAAIBrain* brain = mover->brain()) // slot 42 (+0xa8)
            pendingG13::MAAIBrain_setAIGroup(brain, mover->findChildOfClass(classId("MAAIGroup")));
    }
    return true;
}

// MA 0x001268e0 MAAIGroup::CopyFrom
void MAAIGroup::copyFrom(const MoeEntity& src, bool keepIdentity) {
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x001267d0 MAAIGroup::GetClassInfo
const moe::ClassInfo* MAAIGroup::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAAIGroup");
    return info;
}

// MA 0x001268a0 (unnamed)
void MAAIGroup::setActiveEvent(MAEvent* event) {
    if (event == m_activeEvent)
        return;
    m_activeEvent = event;
    m_changed = true;
    if (MoeEntity* behavior = firstBehavior(*event))
        m_behavior = behavior;
}

// MA 0x00126910 (unnamed)
void MAAIGroup::selectInitialEvent() {
    MoeEntity* found = findChildOfClass(classId("MAEvent")); // MA 0x0006d6f0
    while (found != nullptr && static_cast<MAEvent*>(found)->triggerId() != 0)
        found = found->findNextSiblingOfClass(classId("MAEvent")); // MA 0x0006d760
    if (found == nullptr)
        return;
    auto* event = static_cast<MAEvent*>(found);
    event->setTriggered(false);
    if (event == m_activeEvent)
        return;
    m_activeEvent = event;
    m_changed = true;
    if (MoeEntity* behavior = firstBehavior(*event))
        m_behavior = behavior;
}

} // namespace ma::game
