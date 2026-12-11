#pragma once

// Unit G15's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads of other units' objects' fields go through stubs too, cited with the
// owning class's constructor and the offset.

#include "core/Math.h"

#include <cstdint>
#include <vector>

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MACamera;

namespace g15_pending {

// --- G05: MAMech (MA 0x000f3cd0 MAMech::MAMech, 0xa18 bytes) -----------------------------------
// MA 0x000f09f0 MAMech::GetTorsoTwist: the torso body's yaw (+0x2b0), 0
// without a torso node. Neutral: 0.
X87 MAMech_torsoTwist(engine::MoeEntity* mech);
// MAMech +0x4b0: the torso's scene node. Neutral: none.
engine::SceneNode* MAMech_torsoNode(engine::MoeEntity* mech);
// MAMech +0x4bc: the mech type (MAMech::AddMechTypeChoices). Neutral: 0.
std::int32_t MAMech_mechType(engine::MoeEntity* mech);

// --- G13: MAWaypointGroup (MA 0x00177230 MAWaypointGroup::MAWaypointGroup, 0xac bytes) ---------
// +0xa4: the current waypoint. Neutral: none.
engine::MoeEntity* MAWaypointGroup_current(engine::MoeEntity* group);
// MA 0x00177110 (unnamed): the next waypoint by the group's mode. Neutral:
// false (no waypoint).
bool MAWaypointGroup_advance(engine::MoeEntity* group);
// MA 0x00177200 (unnamed): back to the first waypoint, forwards. Neutral: false.
bool MAWaypointGroup_restart(engine::MoeEntity* group);
// MA 0x00177550 (unnamed): every waypoint's position appended to `points`.
// Neutral: false (nothing appended).
bool MAWaypointGroup_collectPoints(engine::MoeEntity* group, std::vector<Vec3>& points);

// --- G17: the terrain --------------------------------------------------------------------------------
// MA 0x000de970 MATerrain::GetHeightXZ(x, z): the terrain's height there, 0
// without a terrain. Neutral: 0.
X87 MATerrain_heightXZ(float x, float z);

// --- G18: MAEnvironment ------------------------------------------------------------------------
// MA 0x000d6280 (unnamed): the environment's effect node placed for the view
// of `camera` (called from MACamera::OnViewBegin).
void MAEnvironment_viewBegin(engine::MoeEntity* environment, MACamera* camera);

// --- G19: the skies ------------------------------------------------------------------------------
// MA 0x0012dd90 (unnamed): MASky's node updated for the view (its slot 29).
void MASky_viewBegin(engine::MoeEntity* sky);
// MA 0x0011ade0 (unnamed): MASky2's node updated for the view (its slot 29).
void MASky2_viewBegin(engine::MoeEntity* sky);

// --- G20: MABuilding (MA 0x00117e80 MABuilding::MABuilding, 0x268 bytes) -----------------------
// +0x244 and +0x250: two scene nodes of the building that the third-person
// camera hides while the building blocks the view. Neutral: none.
engine::SceneNode* MABuilding_node244(engine::MoeEntity* building);
engine::SceneNode* MABuilding_node250(engine::MoeEntity* building);

} // namespace g15_pending
} // namespace ma::game
