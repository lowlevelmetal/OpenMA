#include "game/world/roads/TransformVariant.h"

#include <bit>

namespace ma::game {

// MA 0x0011d640 (unnamed)
moe::Variant variantFromTransform(const Transform& rotation) {
    Transform copy = rotation; // MA 0x0011d5f0, the copy
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    copy.getEuler(&yaw, &pitch, &roll); // the stored angles in the Euler form
    moe::VariantRotation r;
    r.tag = (rotation.flags() & Transform::kEuler) ? rotation.flags() : moe::VariantRotation::kEulerTag;
    r.words = {std::bit_cast<std::uint32_t>(yaw), std::bit_cast<std::uint32_t>(pitch),
               std::bit_cast<std::uint32_t>(roll)};
    return moe::Variant::makeRotation(r);
}

// MA 0x0011eff0 (unnamed)
Transform variantAsTransform(const moe::Variant& value) {
    Transform t;
    if (value.type() != moe::VariantType::Rotation) {
        t.setIdentityEuler(); // OpenMA: the original recurses without end
        return t;
    }
    const moe::VariantRotation& r = value.rotation();
    if (r.tag & Transform::kIdentity)
        t.setIdentityEuler();
    else
        t.setEuler(r.value(0), r.value(1), r.value(2));
    return t;
}

} // namespace ma::game
