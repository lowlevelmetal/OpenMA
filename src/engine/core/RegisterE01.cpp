// Unit E01's registration (named in E01.regunit): the factories of its two
// RuntimeClass classes.
#include "engine/bootstrap/Registry.h"
#include "engine/core/DBNode.h"
#include "engine/core/SerializeObj.h"

namespace ma::engine {

void registerE01(Registry& registry) {
    // MA 0x00234440 StaticInit_Register_DBNode: RuntimeClass::Register of the
    // descriptor 0x33dac4 (factory MA 0x0002c890), id to 0x00367420.
    registry.setFactory(DBNode::staticClassId(), &DBNode::create);
    // MA 0x00234460 StaticInit_Register_SerializeObj: the descriptor 0x33dadc
    // (factory MA 0x0002d740), id to 0x003674e8.
    registry.setFactory(SerializeObj::staticClassId(), &SerializeObj::create);
}

} // namespace ma::engine
