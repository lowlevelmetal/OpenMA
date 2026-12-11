#include "game/structures/IterationLists.h"

namespace ma::game {

using engine::MoeEntity;

// --- MANoIteration -------------------------------------------------------------------------------

// MA 0x00116c70 MANoIteration::MANoIteration
MANoIteration::MANoIteration() {
    m_updateChildren = false;
}

// MA 0x00116cc0 MANoIteration::Create
std::unique_ptr<MoeEntity> MANoIteration::create() {
    return std::make_unique<MANoIteration>();
}

// MA 0x00116ca0 (scalar deleting), MA 0x00116c40 MANoIteration::~MANoIteration
MANoIteration::~MANoIteration() = default;

// MA 0x00116c60
const char* MANoIteration::typeName() const {
    return "No Iteration List";
}

// MA 0x00116c30 MANoIteration::GetClassInfo
const moe::ClassInfo* MANoIteration::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MANoIteration");
    return info;
}

// --- MAModifierHolder ----------------------------------------------------------------------------

// MA 0x00116da0 MAModifierHolder::MAModifierHolder
MAModifierHolder::MAModifierHolder() = default;

// MA 0x00116e10 MAModifierHolder::Create
std::unique_ptr<MoeEntity> MAModifierHolder::create() {
    return std::make_unique<MAModifierHolder>();
}

// MA 0x00116ee0 (scalar deleting), MA 0x00116dc0 (the destructor)
MAModifierHolder::~MAModifierHolder() = default;

// MA 0x00116de0
const char* MAModifierHolder::typeName() const {
    return "MAModifierHolder";
}

// MA 0x00116d90 MAModifierHolder::GetClassInfo
const moe::ClassInfo* MAModifierHolder::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModifierHolder");
    return info;
}

// --- MASeldomIterate -----------------------------------------------------------------------------

// MA 0x00116f10 MASeldomIterate::MASeldomIterate
MASeldomIterate::MASeldomIterate() = default;

// MA 0x00116f60 MASeldomIterate::Create
std::unique_ptr<MoeEntity> MASeldomIterate::create() {
    return std::make_unique<MASeldomIterate>();
}

// MA 0x00117030 (scalar deleting), MA 0x00116f30 (the destructor)
MASeldomIterate::~MASeldomIterate() = default;

// MA 0x00116f50
const char* MASeldomIterate::typeName() const {
    return "Seldom Iterate List";
}

// MA 0x00116f00 MASeldomIterate::GetClassInfo
const moe::ClassInfo* MASeldomIterate::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASeldomIterate");
    return info;
}

} // namespace ma::game
