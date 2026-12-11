// Unit G19's registration (named in G19.regunit): the factories of the sky
// entities, the cloud, the precipitation and the placed lights. The class
// registrations themselves (MA 0x00235690 StaticInit_Register_MASky2,
// 0x002356b0 _MACloud, 0x002358b0 _MAPrecipitation, 0x00235930 _MASky,
// 0x002359b0 _MAPointLight, 0x002359d0 _MASpotLight, 0x00235a10
// _MADirectionalLight: EntityType::RegisterThunk(info), then the class id
// global) are the registry's, in their slots (173, 174, 190, 194, 198, 199,
// 201).
#include "engine/bootstrap/Registry.h"
#include "game/world/sky/MACloud.h"
#include "game/world/sky/MAPrecipitation.h"
#include "game/world/sky/MASky.h"
#include "game/world/sky/MASky2.h"
#include "game/world/sky/PlacedLights.h"

namespace ma::game {

void registerG19(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MASky2"), &MASky2::create);
    registry.setFactory(classId("MACloud"), &MACloud::create);
    registry.setFactory(classId("MAPrecipitation"), &MAPrecipitation::create);
    registry.setFactory(classId("MASky"), &MASky::create);
    registry.setFactory(classId("MAPointLight"), &MAPointLight::create);
    registry.setFactory(classId("MASpotLight"), &MASpotLight::create);
    registry.setFactory(classId("MADirectionalLight"), &MADirectionalLight::create);
}

} // namespace ma::game
