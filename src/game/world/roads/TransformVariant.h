#pragma once

// The type-14 Variant as a rotation (unit G13): MARoad's RoadRotation and
// MASubObjRespondRotate's TranslateRotation (unit G22) keep a Transform in
// a property bag.
//
// The original's type-14 Variant holds a whole Transform at +0x20 (the form
// flags, the parameters and, when not dirty, the cached matrix). The port's
// moe::Variant keeps the form flags and three words (moe::VariantRotation),
// which is all the data files store (an Euler form, tag 0x201) and all an
// Euler-form Transform needs: the matrix follows from the angles.

#include "core/Transform.h"
#include "moe/Variant.h"

namespace ma::game {

// MA 0x0011d640 (unnamed; OpenMA: Variant::FromTransform): a type-14 Variant
// holding the rotation. An Euler-form rotation keeps its flags and angles.
// OpenMA: another form (matrix, direction and up, axis and angle,
// quaternion) is stored as the Euler angles of its matrix, tag 0x201; the
// original keeps the form itself.
moe::Variant variantFromTransform(const Transform& rotation);

// MA 0x0011eff0 (unnamed; OpenMA: Variant::AsTransform): the rotation of a
// type-14 Variant: the identity form when its tag says so, the Euler angles
// otherwise. Any other type is converted to type 14 first, which always
// yields None, and the original then recurses without end; the port answers
// the identity Euler form.
Transform variantAsTransform(const moe::Variant& value);

} // namespace ma::game
