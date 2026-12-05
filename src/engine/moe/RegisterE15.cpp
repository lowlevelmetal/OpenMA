// Unit E15's registration (named in E15.regunit): the factories of the Moe
// runtime's classes and the static initialiser of the message queue. The
// class registrations themselves (MA 0x00234640 StaticInit_Register_MoeEntity,
// 0x00234660 _MoeGroupSet, 0x00234680 _MoeEntitySet, 0x00237d00
// _MoeEntityModifier, 0x00237d20 _MoeEntitySubModifier, 0x00237d40
// _MoeEntityReference: EntityType::RegisterThunk(info), then the class id
// global) are the registry's, in their slots (43-45, 371-373).
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/moe/MoeEntitySet.h"
#include "engine/moe/MoeMsg.h"

namespace ma::engine {

void registerE15(Registry& registry) {
    registry.setFactory(classId("MoeEntity"), &MoeEntity::create);
    registry.setFactory(classId("MoeGroupSet"), &MoeGroupSet::create);
    registry.setFactory(classId("MoeEntitySet"), &MoeEntitySet::create);
    registry.setFactory(classId("MoeEntityModifier"), &MoeEntityModifier::create);
    registry.setFactory(classId("MoeEntitySubModifier"), &MoeEntitySubModifier::create);
    registry.setFactory(classId("MoeEntityReference"), &MoeEntityReference::create);
    // MA 0x00234620 StaticInit_Object_3685e0 (slot 42): the message queue.
    registry.addStaticInitialiser(42, 0x00234620, "MoeMsgQueue", &MoeMsgQueue::constructGlobal);
}

} // namespace ma::engine
