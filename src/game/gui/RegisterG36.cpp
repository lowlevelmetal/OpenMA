// Unit G36's registration (named in G36.regunit): the factories of its nine
// RuntimeClass component classes. The class registrations themselves (the
// StaticInit_Register_* stubs: RuntimeClass::Register of the descriptor, then
// the class id global) are the registry's, in their slots.
#include "engine/bootstrap/Registry.h"
#include "game/gui/MAComponent3D.h"
#include "game/gui/MAComponentFrameRateGraph.h"
#include "game/gui/MAComponentMsnImage.h"
#include "game/gui/MAComponentMsnMovie.h"
#include "game/gui/MAComponentMsnSound.h"
#include "game/gui/MAComponentRHUD.h"
#include "game/gui/MAComponentSound.h"
#include "game/gui/MAComponentSpriteStat.h"
#include "game/gui/MAComponentStatSwipe.h"

namespace ma::game {

void registerG36(engine::Registry& registry) {
    // MA 0x00234e80 StaticInit_Register_MAComponentMsnSound (descriptor 0x34ba10, id 0x00384574)
    registry.setFactory(MAComponentMsnSound::staticClassId(), &MAComponentMsnSound::create);
    // MA 0x00234ea0 StaticInit_Register_MAComponentMsnMovie (0x34ba28, 0x0038457c)
    registry.setFactory(MAComponentMsnMovie::staticClassId(), &MAComponentMsnMovie::create);
    // MA 0x00234ec0 StaticInit_Register_MAComponentMsnImage (0x34ba40, 0x00384584)
    registry.setFactory(MAComponentMsnImage::staticClassId(), &MAComponentMsnImage::create);
    // MA 0x00234ee0 StaticInit_Register_MAComponentStatSwipe (0x34ba58, 0x0038458c)
    registry.setFactory(MAComponentStatSwipe::staticClassId(), &MAComponentStatSwipe::create);
    // MA 0x00234f00 StaticInit_Register_MAComponentSpriteStat (0x34ba70, 0x00384594)
    registry.setFactory(MAComponentSpriteStat::staticClassId(), &MAComponentSpriteStat::create);
    // MA 0x00234f40 StaticInit_Register_MAComponentRHUD (0x34baa0, 0x003845a4)
    registry.setFactory(MAComponentRHUD::staticClassId(), &MAComponentRHUD::create);
    // MA 0x00234f60 StaticInit_Register_MAComponent3D (0x34bab8, 0x003845ac)
    registry.setFactory(MAComponent3D::staticClassId(), &MAComponent3D::create);
    // MA 0x00234f80 StaticInit_Register_MAComponentFrameRateGraph (0x34bad0, 0x003845b4)
    registry.setFactory(MAComponentFrameRateGraph::staticClassId(), &MAComponentFrameRateGraph::create);
    // MA 0x002350a0 StaticInit_Register_MAComponentSound (0x34bb94, 0x00384910)
    registry.setFactory(MAComponentSound::staticClassId(), &MAComponentSound::create);
}

} // namespace ma::game
