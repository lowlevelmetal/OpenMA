#include "game/subobj/MAModModelReplace.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x001657b0 MAModModelReplace::MAModModelReplace
MAModModelReplace::MAModModelReplace() = default;

// MA 0x00165880 MAModModelReplace::Create
std::unique_ptr<MoeEntity> MAModModelReplace::create() {
    return std::make_unique<MAModModelReplace>();
}

// MA 0x00165930 (scalar deleting), MA 0x00165810 (the destructor)
MAModModelReplace::~MAModModelReplace() = default;

// MA 0x00165950 MAModModelReplace::ResolveTemplate
bool MAModModelReplace::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (!m_modelName.empty())
        return true;
    error = "Model replacement does not specify a model";
    return false;
}

// MA 0x00165ad0 (unnamed). OpenMA: the name is taken from a MAModModelReplace
// only (the original asks, ignores the answer and reads src's +0x94 whatever
// src is).
void MAModModelReplace::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModModelReplace")) && &src != this)
        m_modelName = static_cast<const MAModModelReplace&>(src).m_modelName;
    MoeEntityModifier::copyFrom(src, keepIdentity); // MA 0x00213a10
}

// MA 0x00165700 MAModModelReplace::GetClassInfo
const moe::ClassInfo* MAModModelReplace::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModModelReplace");
    return info;
}

// MA 0x00165a10 (named MAModModelReplace::GetDescription): the static string
// 0x3890a4.
const char* MAModModelReplace::targetLabel() const {
    static std::string label;
    label = "Model Replacement: ";
    label += m_modelName;
    return label.c_str();
}

// MA 0x00011690
bool MAModModelReplace::isActiveNow() {
    return true;
}

// MA 0x00165b30 MAModModelReplace::SaveProperties. The name's Variant is made
// by MA 0x0002c950 (a string Variant of an STL string).
bool MAModModelReplace::saveProperties(moe::PropertyBag& bag) {
    bag.set("ModelReplaceName", Variant::makeString(m_modelName));
    return MoeEntityModifier::saveProperties(bag); // MA 0x00213d20
}

// MA 0x00165be0 MAModModelReplace::LoadProperties: the string up to its first
// NUL.
bool MAModModelReplace::loadProperties(const moe::PropertyBag& bag) {
    const std::string name = bag.get("ModelReplaceName", Variant::makeString(m_modelName)).asString();
    m_modelName = name.substr(0, name.find('\0'));
    return MoeEntityModifier::loadProperties(bag); // MA 0x00213f30
}

} // namespace ma::game
