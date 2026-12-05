#pragma once

// The engine's math library (MA 0x001f5560-0x001fb900, the region
// local/re/maps/boot.md section 11 and libs.md give), ported:
//
//   core/X87.h        the x87 model (X87 = double), ftol and the FISTP forms
//   core/Scalar.h     the scalar module Math::* (MA 0x001f5870-0x001f5dc0)
//   core/Vector.h     Vec2, Vec3, Vec4
//   core/Matrix.h     Mat33, Mat44, Quat
//   core/Transform.h  the lazily built rotation
//   core/Geometry.h   oriented boxes, rays, planes, distances
//
// Conventions are those of Direct3D 8 and D3DX: 32-bit floats, row vectors
// (p' = p * M), row-major 4x4 with the translation in row 3, left-handed
// with +X right, +Y up, +Z forward, depth 0..1. The parity record is
// docs/parity/core.md.

#include "core/Geometry.h"
#include "core/Matrix.h"
#include "core/Scalar.h"
#include "core/Transform.h"
#include "core/Vector.h"
#include "core/X87.h"
