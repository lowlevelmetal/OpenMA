// Unit E16's registration (named in E16.regunit): the factories of the two
// Moe classes it ports. Their registrations themselves (MA 0x00237d60
// StaticInit_Register_MoeSubObject, 0x00237d80
// StaticInit_Register_MoeDamageRange: EntityType::RegisterThunk(info), then
// the class id globals 0x00525494 and 0x005254a0) are the registry's, in
// their slots (374, 375). MoePhysicsBody and the motion state are plain
// engine classes in no registry; the unit has no static initialiser.
#include "engine/bootstrap/Registry.h"
#include "engine/physics/MoeDamageRange.h"
#include "engine/physics/MoeSubObject.h"

namespace ma::engine {

void registerE16(Registry& registry) {
    registry.setFactory(classId("MoeSubObject"), &MoeSubObject::create);
    registry.setFactory(classId("MoeDamageRange"), &MoeDamageRange::create);
}

} // namespace ma::engine
