#include "game/ai/MATurretAIBrain.h"

#include "engine/moe/MoeEntity.h"
#include "game/ai/AIClassIds.h"
#include "game/ai/AIStates.h"
#include "game/ai/states/MATurretStates.h"
#include "game/units/MATurret.h"

namespace ma::game {

using engine::MoeEntity;
namespace ids = ai_class_ids;

// MA 0x00190650 MATurretAIBrain::MATurretAIBrain
MATurretAIBrain::MATurretAIBrain() {
    addState(*this, std::make_unique<MATurretPatrolState>(), 0);
    addState(*this, std::make_unique<MATurretAttackState>(), 0);
}

// MA 0x001907c0 (scalar deleting), MA 0x00190610
MATurretAIBrain::~MATurretAIBrain() = default;

// MA 0x001907e0 (unnamed; OpenMA: Attach). The spotlight's states come
// from MoeAIState's own allocator (MA 0x001891c0) in the original.
bool MATurretAIBrain::attach(MoeEntity* owner) {
    if (!MAAIBrain::attach(owner)) // MA 0x00189fa0
        return false;
    m_scheduleMode = 1;
    if (owner != nullptr && owner->isKindOf(ids::MATurret()) &&
        static_cast<const MATurret*>(owner)->spotlight()) { // +0x888
        clearSubStates();                                   // MA 0x0021ba30
        addState(*this, std::make_unique<MATurretSpotlightState>(), 0);
        addState(*this, std::make_unique<MATurretSpotlightPatrolState>(), 0);
    }
    return true;
}

// MA 0x00190e80
void MATurretAIBrain::refresh() {
    refreshTarget();
}

// MA 0x00190620 (unnamed; OpenMA: AimState)
std::int32_t MATurretAIBrain::aimState() {
    if (m_locked)
        return 3;
    if (m_aiming)
        return 2;
    return m_engaged ? 1 : 0;
}

} // namespace ma::game
