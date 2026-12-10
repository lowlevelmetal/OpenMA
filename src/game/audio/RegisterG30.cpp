// Unit G30's registration (named in G30.regunit): the factories of the seven
// Chatter classes, the sound database's objects. The class registrations
// themselves (MA 0x002355d0 StaticInit_Register_ChatterObj, 0x00236530
// _ChatterObjWav, 0x00236550 _ChatterObject3DMixEvent, 0x00236570
// _ChatterObject3DEvent, 0x00236590 _ChatterObject2DEvent, 0x002365b0
// _ChatterObjectMusicEvent, 0x002365d0 _ChatterObjEvent: RuntimeClass::
// Register of the descriptor, then the class id global) are the registry's,
// in their slots (167, 290-295).
#include "engine/bootstrap/Registry.h"
#include "game/audio/ChatterObj.h"
#include "game/audio/ChatterObjEvent.h"
#include "game/audio/ChatterObjWav.h"

namespace ma::game {

void registerG30(engine::Registry& registry) {
    registry.setFactory(ChatterObj::staticClassId(), &ChatterObj::create);
    registry.setFactory(ChatterObjWav::staticClassId(), &ChatterObjWav::create);
    registry.setFactory(ChatterObject3DMixEvent::staticClassId(), &ChatterObject3DMixEvent::create);
    registry.setFactory(ChatterObject3DEvent::staticClassId(), &ChatterObject3DEvent::create);
    registry.setFactory(ChatterObject2DEvent::staticClassId(), &ChatterObject2DEvent::create);
    registry.setFactory(ChatterObjectMusicEvent::staticClassId(), &ChatterObjectMusicEvent::create);
    registry.setFactory(ChatterObjEvent::staticClassId(), &ChatterObjEvent::create);
}

} // namespace ma::game
