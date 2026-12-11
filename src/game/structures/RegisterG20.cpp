// Unit G20's registration (named in G20.regunit): the factories of the
// buildings and the structure helpers. The class registrations themselves
// (MA 0x002355f0 StaticInit_Register_MANoIteration, 0x00235610
// _MAModifierHolder, 0x00235630 _MASeldomIterate, 0x00235650 _MABuilding,
// 0x00235670 _MASpawner, 0x00235790 _MAWindow, 0x002358d0
// _MABuildingDestroyed: EntityType::RegisterThunk(info), then the class id
// global) are the registry's, in their slots (168-172, 181, 191).
#include "engine/bootstrap/Registry.h"
#include "game/structures/IterationLists.h"
#include "game/structures/MABuilding.h"
#include "game/structures/MABuildingDestroyed.h"
#include "game/structures/MASpawner.h"
#include "game/structures/MAWindow.h"

namespace ma::game {

void registerG20(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MANoIteration"), &MANoIteration::create);
    registry.setFactory(classId("MAModifierHolder"), &MAModifierHolder::create);
    registry.setFactory(classId("MASeldomIterate"), &MASeldomIterate::create);
    registry.setFactory(classId("MABuilding"), &MABuilding::create);
    registry.setFactory(classId("MASpawner"), &MASpawner::create);
    registry.setFactory(classId("MAWindow"), &MAWindow::create);
    registry.setFactory(classId("MABuildingDestroyed"), &MABuildingDestroyed::create);
}

} // namespace ma::game
