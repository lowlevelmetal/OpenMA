#pragma once

// Unit G19's calls into code that is not ported yet (port plan 4.7): one stub
// per target, named after it, each citing the target's address so that
// searching for "MA_PENDING(0x<address>" finds it when the owner lands.
//
// What the neutral values leave working: without MAEnvironment (G18) the
// clouds keep their constructor's still wind (speed 0), so they do not drift;
// without MACamera (G15) a cloud's reference point when the player has no
// vehicle is the origin.

#include "core/Math.h"

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game::g19_pending {

// --- G18: the weather ------------------------------------------------------------------
// MA 0x000d4eb0 MAEnvironment::GetWind(direction, speed): the environment's
// wind into both. Neutral: both left unchanged.
void MAEnvironment_GetWind(engine::MoeEntity* environment, Vec3* direction, float* speed);

// --- G15: the cameras ------------------------------------------------------------------
// MACamera +0xa0, the camera entity's position (constructor MA 0x001409f0;
// local/re/maps/camera.md 2). Neutral: the origin.
Vec3 MACamera_Position(const engine::MoeEntity* camera);

} // namespace ma::game::g19_pending
