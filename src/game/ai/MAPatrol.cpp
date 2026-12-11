#include "game/ai/MAPatrol.h"

#include "engine/bootstrap/Registry.h"

namespace ma::game {

using engine::MoeEntity;

// MA 0x00125d90 (the constructor)
MAPatrol::MAPatrol() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00125de0 MAPatrol::Create
std::unique_ptr<MoeEntity> MAPatrol::create() {
    return std::make_unique<MAPatrol>();
}

// MA 0x00125dc0 MAPatrol::ScalarDeletingDtor, MA 0x00125d30
MAPatrol::~MAPatrol() = default;

// MA 0x00125d50
const char* MAPatrol::typeName() const {
    return "AI Behavior - Patrol";
}

// MA 0x00125d60 MAPatrol::CopyFrom
void MAPatrol::copyFrom(const MoeEntity& src, bool keepIdentity) {
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00125d20 MAPatrol::GetClassInfo
const moe::ClassInfo* MAPatrol::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAPatrol");
    return info;
}

} // namespace ma::game
