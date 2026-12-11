#include "game/subobj/MAModSubObjectShow.h"

#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x0014e440 MAModSubObjectShow::MAModSubObjectShow
MAModSubObjectShow::MAModSubObjectShow() = default;

// MA 0x0014e610 MAModSubObjectShow::Create
std::unique_ptr<MoeEntity> MAModSubObjectShow::create() {
    return std::make_unique<MAModSubObjectShow>();
}

// MA 0x0014e6f0 MAModSubObjectShow::`scalar deleting dtor', MA 0x0014e480
// (the destructor), the listener's MA 0x0014e600
MAModSubObjectShow::~MAModSubObjectShow() = default;

// MA 0x0014e4b0 MAModSubObjectShow::Reset
bool MAModSubObjectShow::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (SceneNode* bound = node())                        // slot 29
        bound->setVisible(!m_show, m_enableTree ? 1 : 0); // MA 0x0004c180
    return true;
}

// MA 0x0014e5b0 MAModSubObjectShow::CopyFrom. OpenMA: the fields are taken
// from a MAModSubObjectShow only (the original asks whether src is one,
// ignores the answer and reads its +0xe0 and +0xe1 whatever it is).
void MAModSubObjectShow::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectShow"))) {
        const auto& m = static_cast<const MAModSubObjectShow&>(src);
        m_show = m.m_show;
        m_enableTree = m.m_enableTree;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x0014e430 MAModSubObjectShow::GetClassInfo
const moe::ClassInfo* MAModSubObjectShow::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectShow");
    return info;
}

// MA 0x0014e560 (unnamed)
const char* MAModSubObjectShow::targetLabel() const {
    return "Show/Hide";
}

// MA 0x0014e570 MAModSubObjectShow::Update
bool MAModSubObjectShow::isActiveNow() {
    if (MAModSubObject::isActiveNow()) {                     // MA 0x00122590
        if (SceneNode* bound = node())                       // slot 29
            bound->setVisible(m_show, m_enableTree ? 1 : 0); // MA 0x0004c180
    }
    return true;
}

// MA 0x0014e7f0 MAModSubObjectShow::SaveProperties
bool MAModSubObjectShow::saveProperties(moe::PropertyBag& bag) {
    bag.set("Enable", Variant::makeInt32(m_show ? 1 : 0));
    bag.set("EnableTree", Variant::makeInt32(m_enableTree ? 1 : 0));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x0014e970 MAModSubObjectShow::LoadProperties
bool MAModSubObjectShow::loadProperties(const moe::PropertyBag& bag) {
    m_show = bag.get("Enable", Variant::makeInt32(m_show ? 1 : 0)).asInt32() != 0;
    m_enableTree = bag.get("EnableTree", Variant::makeInt32(m_enableTree ? 1 : 0)).asInt32() != 0;
    return MAModSubObject::loadProperties(bag);
}

} // namespace ma::game
