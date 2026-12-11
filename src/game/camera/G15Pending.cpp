// Unit G15's pending stubs (game/camera/G15Pending.h).
#include "game/camera/G15Pending.h"

#include "core/Pending.h"

namespace ma::game::g15_pending {

using engine::MoeEntity;

// --- G05 -----------------------------------------------------------------------------------------

X87 MAMech_torsoTwist(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f09f0, "MAMech::GetTorsoTwist");
    return 0.0;
}

engine::SceneNode* MAMech_torsoNode(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0 (the torso node)");
    return nullptr;
}

std::int32_t MAMech_mechType(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (the mech type)");
    return 0;
}

// --- G13 -----------------------------------------------------------------------------------------

MoeEntity* MAWaypointGroup_current(MoeEntity* /*group*/) {
    MA_PENDING(0x00177230, "MAWaypointGroup +0xa4 (the current waypoint)");
    return nullptr;
}

bool MAWaypointGroup_advance(MoeEntity* /*group*/) {
    MA_PENDING(0x00177110, "MAWaypointGroup (the next waypoint)");
    return false;
}

bool MAWaypointGroup_restart(MoeEntity* /*group*/) {
    MA_PENDING(0x00177200, "MAWaypointGroup (the first waypoint)");
    return false;
}

bool MAWaypointGroup_collectPoints(MoeEntity* /*group*/, std::vector<Vec3>& /*points*/) {
    MA_PENDING(0x00177550, "MAWaypointGroup (the waypoints' positions)");
    return false;
}

// --- G17 -----------------------------------------------------------------------------------------

X87 MATerrain_heightXZ(float /*x*/, float /*z*/) {
    MA_PENDING(0x000de970, "MATerrain::GetHeightXZ");
    return 0.0;
}

// --- G18 -----------------------------------------------------------------------------------------

void MAEnvironment_viewBegin(MoeEntity* /*environment*/, MACamera* /*camera*/) {
    MA_PENDING(0x000d6280, "MAEnvironment (the view's effect node)");
}

// --- G19 -----------------------------------------------------------------------------------------

void MASky_viewBegin(MoeEntity* /*sky*/) {
    MA_PENDING(0x0012dd90, "MASky (the view's sky node)");
}

void MASky2_viewBegin(MoeEntity* /*sky*/) {
    MA_PENDING(0x0011ade0, "MASky2 (the view's sky node)");
}

// --- G20 -----------------------------------------------------------------------------------------

engine::SceneNode* MABuilding_node244(MoeEntity* /*building*/) {
    MA_PENDING(0x00117e80, "MABuilding +0x244 (a node hidden while blocking)");
    return nullptr;
}

engine::SceneNode* MABuilding_node250(MoeEntity* /*building*/) {
    MA_PENDING(0x00117e80, "MABuilding +0x250 (a node hidden while blocking)");
    return nullptr;
}

} // namespace ma::game::g15_pending
