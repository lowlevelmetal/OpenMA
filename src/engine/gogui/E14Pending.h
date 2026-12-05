#pragma once

// Unit E14's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".

#include "core/Vector.h"
#include "core/X87.h"

namespace ma::engine::pending {

// --- E03: the renderer's math helpers ----------------------------------------------------
// MA 0x00037c20 (unnamed, unit E03): the length of a vector,
// Math::SqrtClamped(float((x*x + y*y) + z*z)), unrounded. 0 while pending,
// which makes every candidate of the d-pad search (GoGuiForm::
// findComponentInDirection) as near as the first one met.
X87 vector3Length(const Vec3& v);

} // namespace ma::engine::pending
