// Unit G15's registration (named in G15.regunit): the factories of the
// cameras. The class registrations themselves (MA 0x00235380
// StaticInit_Register_MACameraSpiral, 0x002353a0 _MACameraFirst, 0x002353c0
// _MACameraThird, 0x00235af0 _MACameraPan, 0x00235b10 _MACameraFree,
// 0x00235b30 _MACamera: EntityType::RegisterThunk(info), then the class id
// global) are the registry's, in their slots (149, 150, 151, 208, 209, 210).
#include "engine/bootstrap/Registry.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraFirst.h"
#include "game/camera/MACameraFree.h"
#include "game/camera/MACameraPan.h"
#include "game/camera/MACameraSpiral.h"
#include "game/camera/MACameraThird.h"

namespace ma::game {

void registerG15(engine::Registry& registry) {
    using engine::classId;
    registry.setFactory(classId("MACameraSpiral"), &MACameraSpiral::create);
    registry.setFactory(classId("MACameraFirst"), &MACameraFirst::create);
    registry.setFactory(classId("MACameraThird"), &MACameraThird::create);
    registry.setFactory(classId("MACameraPan"), &MACameraPan::create);
    registry.setFactory(classId("MACameraFree"), &MACameraFree::create);
    registry.setFactory(classId("MACamera"), &MACamera::create);
}

} // namespace ma::game
