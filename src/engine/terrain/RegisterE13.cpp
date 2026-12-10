// Unit E13's registration (named in E13.regunit). The terrain's classes are
// neither RuntimeClass nor MoeClassInfo classes: there is no factory to
// attach (MATerrain, unit G17, makes the terrain and its scene node). The
// unit has four static initialiser slots (35-38), each constructing objects
// whose constructors are empty (the shared null constructor, MA 0x00022860):
// 0x00368414 and 0x00368444 (0x30 bytes, four Vec3s each, MA 0x00061180),
// 0x00368474 and 0x00368490 (0x1c bytes each, a plane). Nothing in the
// executable but those stubs refers to them (xrefs), so the port keeps no
// objects; the initialisers are registered in their slots and do nothing,
// as the original's do.
#include "engine/bootstrap/Registry.h"

namespace ma::engine {

namespace {

// MA 0x00234560 StaticInit_Object_368414 and MA 0x00234570
// StaticInit_Object_368444: MA 0x00061180 (named TerrainStatic::ctor), four
// empty Vec3 constructors.
void constructTerrainStatic() {}

// MA 0x00234580 StaticInit_Object_368474 and MA 0x002345a0
// StaticInit_Object_368490: two empty constructors each.
void constructTerrainPlane() {}

} // namespace

void registerE13(Registry& registry) {
    registry.addStaticInitialiser(35, 0x00234560, "terrain static (0x368414)", &constructTerrainStatic);
    registry.addStaticInitialiser(36, 0x00234570, "terrain static (0x368444)", &constructTerrainStatic);
    registry.addStaticInitialiser(37, 0x00234580, "terrain plane (0x368474)", &constructTerrainPlane);
    registry.addStaticInitialiser(38, 0x002345a0, "terrain plane (0x368490)", &constructTerrainPlane);
}

} // namespace ma::engine
