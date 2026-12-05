#pragma once

// Curve sampling as the Granny runtime in MechAssault does it
// (granny_bspline and the curve step of the controlled-animation sampler).
// A curve is a B-spline of degree 0..3 with one control per knot; the value
// at time t comes from the 2 * degree knots and degree + 1 controls around
// the first knot not before t. Near the ends of the curve the window is
// filled either by repeating the end knot and control (clamping) or, when
// the animation loops on, from the curve's previous or next loop shifted by
// its length (its last knot), the next loop's first knot standing in for
// this curve's last.
//
// The retail files use degree 2 for animated positions and orientations and
// constant (one-knot) curves otherwise; those paths are ported operation by
// operation from the runtime's assembly. The evaluators for the other
// degrees follow the runtime's code too but have no retail data to check
// them against (docs/parity/model.md lists which were read from the
// assembly).

#include "model/FileInfo.h"

#include <span>

namespace ma::model {

// MA 0x74490 Granny::granny_bspline::fn_74490: binary search for the knot of
// t among increasing knots: the smallest i >= 1 with t <= knots[i] for t up
// to the last knot (1 when there are fewer than two knots); knots.size() or
// more when t is past the last knot.
int findKnot(std::span<const float> knots, float t);

// Whether the runtime can evaluate a curve of this degree and dimension
// with more than one knot (the table at 0x348878 behind MA 0x743e0). It has
// entries for dimensions 1, 3, 4 and 9 of every degree 0..3; OpenMA ports
// dimension 1 for degree 0 only, as the scalar-track evaluators of higher
// degree are unreachable from anything the game calls (and those of degree
// 1 and 2, MA 0x73a50 and 0x73c40, step through the controls with the
// stride of dimension 3 in this build).
bool curveSupported(int degree, int dimension);

// MA 0x75100 Granny::granny_bspline::fn_75100: the value of a curve of
// `dimension` floats at t. `loopsBefore` / `loopsAfter` say that the
// animation has a loop iteration before / after the current one (MA
// 0x74c70), so the window continues into it instead of clamping. A curve of
// one knot is its first control (whatever its degree); one without knots,
// or one curveSupported() refuses, leaves `out` unchanged and returns false
// (MA 0x743e0 logs and does nothing for those).
bool sampleCurve(const Curve& curve, int dimension, bool loopsBefore, bool loopsAfter, float t,
                 std::span<float> out);

} // namespace ma::model
