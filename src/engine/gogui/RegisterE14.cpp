// Unit E14's registration (named in E14.regunit): the factories of its three
// RuntimeClass classes.
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiRootComponent.h"

namespace ma::engine {

void registerE14(Registry& registry) {
    // MA 0x002345c0 StaticInit_Register_GoGuiDispatch: RuntimeClass::Register
    // of the descriptor 0x346538 (factory MA 0x000692d0), id to 0x003684ec.
    registry.setFactory(GoGuiDispatch::staticClassId(), &GoGuiDispatch::create);
    // MA 0x002345e0 StaticInit_Register_GoGuiComponent: the descriptor
    // 0x346550 (factory MA 0x00069cf0), id to 0x003684f8.
    registry.setFactory(GoGuiComponent::staticClassId(), &GoGuiComponent::create);
    // MA 0x00234600 StaticInit_Register_GoGuiRootComponent: the descriptor
    // 0x346568 (factory MA 0x0006b110), id to 0x003685c4.
    registry.setFactory(GoGuiRootComponent::staticClassId(), &GoGuiRootComponent::create);
}

} // namespace ma::engine
