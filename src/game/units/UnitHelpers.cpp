#include "game/units/UnitHelpers.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeMsg.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/SceneNode.h"
#include "game/mech/MAMover.h"
#include "game/subobj/MAModSubObject.h"
#include "game/subobj/MAModSubObjectState.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

MoeEntity* unitSenderEntity(const engine::MoeMsg& msg) {
    engine::MoeMsgReceiver* sender = msg.sender(); // MA 0x00071660 (the folded "+0xc" getter)
    return sender != nullptr ? static_cast<MoeEntity*>(sender) : nullptr;
}

engine::AnimNode* unitAnimNode(engine::SceneNode* node) {
    if (node == nullptr || node->type() != engine::SceneNodeType::AnimNode)
        return nullptr;
    return static_cast<engine::AnimNode*>(node);
}

// MA 0x00137f50
bool unitIsValidParentOnCorporal(MAMover& self, MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    if (parent->isKindOf(classId("MACorporal"))) // 0x00387df4
        return true;
    return self.MAMover::isValidParent(parent); // MA 0x00105740
}

// MA 0x00137910
bool unitIsValidParent(MAMover& self, MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    return self.MAMover::isValidParent(parent); // MA 0x00105740
}

// MA 0x00137980
bool unitSyncModelToBody(MACorporal& self, std::uint32_t dtMs) {
    (void)self.MACorporal::syncModelToBody(dtMs); // MA 0x000e8ac0
    return true;
}

// MA 0x00138150, MA 0x00139980. The original tests the entity for null after
// asking its class.
bool unitFindTrackNodes(MoeEntity& entity, engine::SceneNode*& turretNode, engine::SceneNode*& barrelNode) {
    if (!entity.isKindOf(classId("MAModSubObjectState"))) // 0x00389044
        return true;
    auto& state = static_cast<MAModSubObject&>(entity); // MAModSubObjectState : MAModSubObject
    const std::uint32_t flags = static_cast<const MAModSubObjectState*>(&entity)->subObjState();
    if ((flags & 1u) != 0)
        turretNode = state.node(); // slot 29 (+0x74)
    if ((flags & 2u) != 0)
        barrelNode = state.node();
    return true;
}

} // namespace ma::game
