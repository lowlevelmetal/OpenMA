#include "game/mission/triggers/MATriggerGameTime.h"

#include "engine/bootstrap/Registry.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x001717e0 (unnamed; the constructor)
MATriggerGameTime::MATriggerGameTime() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x001718c0 MATriggerGameTime::Create
std::unique_ptr<MoeEntity> MATriggerGameTime::create() {
    return std::make_unique<MATriggerGameTime>();
}

// MA 0x00171810 (scalar deleting), MA 0x001716b0 (the destructor)
MATriggerGameTime::~MATriggerGameTime() = default;

// MA 0x00171710 (unnamed)
const char* MATriggerGameTime::typeName() const {
    return "Trigger GameTime Left (multplayer)";
}

// MA 0x00171780 MATriggerGameTime::Update (assembly checked: IMUL by 100,
// CDQ/IDIV by the limit read a second time, a signed compare)
void MATriggerGameTime::update(std::uint32_t dtMs) {
    MATrigger::update(dtMs); // MA 0x00127c00 (nothing)
    if (isIdle())            // MA 0x00175950
        return;
    World& world = World::get();          // MA 0x000cb000
    if (world.netTimeLimitSeconds() == 0) // MA 0x000c7290
        return;
    const std::int32_t left = world.netSlot15(); // MA 0x000c72a0
    const auto scaled = static_cast<std::int32_t>(static_cast<std::uint32_t>(left) * 100u);
    const std::int32_t limit = world.netTimeLimitSeconds(); // MA 0x000c7290
    // OpenMA: the one quotient x86 traps on (INT32_MIN / -1) is computed in
    // 64 bits and wraps.
    const auto percent = static_cast<std::int32_t>(static_cast<std::int64_t>(scaled) / limit);
    if (percent < m_percentLeft)
        fire(false); // MA 0x00175c10
}

// MA 0x001716d0 MATriggerGameTime::CopyFrom. OpenMA: from this class only
// (the original ignores the answer of its IsKindOf).
void MATriggerGameTime::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MATriggerGameTime")))
        m_percentLeft = static_cast<const MATriggerGameTime&>(src).m_percentLeft;
    MATrigger::copyFrom(src, keepIdentity); // MA 0x001758e0
}

// MA 0x001716a0 MATriggerGameTime::GetClassInfo
const moe::ClassInfo* MATriggerGameTime::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MATriggerGameTime");
    return info;
}

// MA 0x001719a0 MATriggerGameTime::SaveProperties
bool MATriggerGameTime::saveProperties(moe::PropertyBag& bag) {
    bag.set("m_nPercentLeft", Variant::makeInt32(m_percentLeft));
    return MATrigger::saveProperties(bag); // MA 0x00175ff0
}

// MA 0x00171a80 MATriggerGameTime::LoadProperties
bool MATriggerGameTime::loadProperties(const moe::PropertyBag& bag) {
    m_percentLeft = bag.get("m_nPercentLeft", Variant::makeInt32(m_percentLeft)).asInt32();
    return MATrigger::loadProperties(bag); // MA 0x00176340
}

} // namespace ma::game
