#include "game/mission/actions/MAActionCamera.h"

#include "engine/moe/MoeEntityReference.h"
#include "game/camera/MACamera.h"
#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/G29Pending.h"
#include "game/mission/actions/MAAction.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0016a8d0 MAActionCamera::MAActionCamera
MAActionCamera::MAActionCamera() {
    markAsSubclass();
}

// MA 0x0016a970 MAActionCamera::Create
std::unique_ptr<MoeEntity> MAActionCamera::create() {
    return std::make_unique<MAActionCamera>();
}

// MA 0x0016aa50 (scalar deleting), MA 0x0016a910 MAActionCamera::~MAActionCamera
MAActionCamera::~MAActionCamera() = default;

// MA 0x0016a780 MAActionCamera::GetTypeName
const char* MAActionCamera::typeName() const {
    return "Action - Activate Camera";
}

// MA 0x0016aa70 MAActionCamera::Activate
bool MAActionCamera::activate() {
    if (!MAAction::activate()) // MA 0x00070d10
        return false;
    for (MoeEntity* c = child(); c != nullptr; c = c->sibling()) {
        if (c->isExactly(action_ids::MoeEntityReference()))
            m_cameras.push_back(static_cast<const engine::MoeEntityReference*>(c)->referenceUid());
    }
    return true;
}

// MA 0x0016a750 MAActionCamera::CopyFrom
void MAActionCamera::copyFrom(const MoeEntity& src, bool keepIdentity) {
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016a740 MAActionCamera::GetClassInfo
const moe::ClassInfo* MAActionCamera::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionCamera");
    return info;
}

// MA 0x0016a870 MAActionCamera::Execute
void MAActionCamera::perform(MoeEntity* /*source*/) {
    if (m_cameras.empty())
        return;
    MoeEntity* camera = findInLibrary(m_cameras.front());
    if (camera == nullptr || !camera->isKindOf(action_ids::MACamera()))
        return;
    static_cast<MACamera*>(camera)->startSequenceDelayed(m_delay, 0, &m_cameras, 0); // slot 27, MA 0x0013fff0
}

// MA 0x0016aaf0 MAActionCamera::SaveProperties
bool MAActionCamera::saveProperties(moe::PropertyBag& bag) {
    bag.set("Delay", Variant::makeFloat(m_delay));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016abd0 MAActionCamera::LoadProperties: the x87 answer of
// Variant::AsFloat stored as a float.
bool MAActionCamera::loadProperties(const moe::PropertyBag& bag) {
    m_delay = bag.get("Delay", Variant::makeFloat(m_delay)).asFloat();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
