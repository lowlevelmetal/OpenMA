// Unit G02's registration (named in G02.regunit). The unit's classes (Game,
// MAGame, MAEntityLibrary, MAGameState) are not in the class registries; its
// static initialisers are the blob shadows' two vectors (MA 0x00235240
// StaticInit_Object_387c08 and MA 0x00235260 StaticInit_Object_387c14, slots
// 139 and 140).
#include "engine/bootstrap/Registry.h"
#include "game/world/BlobShadow.h"

namespace ma::game {

void registerG02(engine::Registry& registry) {
    registry.addStaticInitialiser(139, 0x00235240, "blob shadow query scratch",
                                  &BlobShadow::constructQueryScratch);
    registry.addStaticInitialiser(140, 0x00235260, "blob shadow records", &BlobShadow::constructRecords);
}

} // namespace ma::game
