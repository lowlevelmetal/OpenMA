#pragma once

// The two D3DX matrix builders the camera calls (mgD3DCamera::Apply, MA
// 0x000390f0). D3DX is a replaced library; these reproduce the results of the
// code the XDK linked into the executable (MA 0x00276c5d
// D3DXMatrixPerspectiveFovLH, MA 0x00276cf1 D3DXMatrixOrthoLH), read from it
// instruction by instruction, since the camera's matrices must be bit-exact
// (core's Mat44::perspectiveFovLH follows the documentation instead).

#include "core/Matrix.h"

namespace ma::engine {

// MA 0x00276c5d D3DXMatrixPerspectiveFovLH: h = fovY * 0.5f rounded to
// float; FSINCOS(h) with both results stored as floats; yScale = cos / sin
// (unrounded); m00 = yScale / aspect, m11 = yScale; q = zf / (zf - zn)
// stored at m22 and kept unrounded for m32 = -(q * zn); m23 = 1, m33 = 0.
Mat44 d3dxMatrixPerspectiveFovLH(float fovY, float aspect, float zn, float zf);
// MA 0x00276cf1 D3DXMatrixOrthoLH: m00 = 2 / w, m11 = 2 / h; q = 1 / (zf -
// zn) stored at m22 and kept for m32 = -(q * zn); m33 = 1.
Mat44 d3dxMatrixOrthoLH(float w, float h, float zn, float zf);

} // namespace ma::engine
