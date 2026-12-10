#pragma once

// The render-state block of a material and the per-instance override a scene
// node or a draw carries (0x10 bytes; render map 7, MaterialRenderState): a
// mask of the fields it sets, the packed bits (shading 1:0, blend 4:2, bits
// 6:5, bit 7, the point-filter bit 8, two-sided bit 9, z-write bit 10, bits
// 12:11), an alpha (opacity, mask bit 0x40) and a scale (brightness, mask bit
// 0x80).
//
// Unit E03 ported the three functions of it that sit in the renderer's code
// (equality, SetBlend and SetAlpha); unit E05 the constructor, the defaults,
// SetScale, Merge and Apply (the global blend and raster rules).

#include <cstdint>

namespace ma::engine {

struct MaterialRenderState {
    // The mask bits.
    static constexpr std::uint32_t kShadingSet = 0x1;
    static constexpr std::uint32_t kBlendSet = 0x2;
    static constexpr std::uint32_t kBits5Set = 0x4;
    static constexpr std::uint32_t kBit7Set = 0x8;
    static constexpr std::uint32_t kFilterSet = 0x10;
    static constexpr std::uint32_t kTwoSidedSet = 0x20;
    static constexpr std::uint32_t kAlphaSet = 0x40;
    static constexpr std::uint32_t kScaleSet = 0x80;
    static constexpr std::uint32_t kZWriteSet = 0x100;
    static constexpr std::uint32_t kBits11Set = 0x100000;
    // The bits' fields.
    static constexpr std::uint32_t kShadingMask = 0x3; // 1 none, 2 flat, 3 gouraud
    static constexpr std::uint32_t kBlendMask =
        0x1c; // bits 4:2: 1 normal, 2 alpha, 3 additive, 4 subtractive
    static constexpr std::uint32_t kPointFilter = 0x100;
    static constexpr std::uint32_t kTwoSided = 0x200;
    static constexpr std::uint32_t kZWrite = 0x400;

    std::uint32_t mask = 0; // +0x0
    std::uint32_t bits = 0; // +0x4
    float alpha = 0;        // +0x8
    float scale = 0;        // +0xc

    std::uint32_t shading() const { return bits & kShadingMask; }
    std::uint32_t blend() const { return (bits & kBlendMask) >> 2; }

    // MA 0x0003d530 MaterialRenderState::MaterialRenderState: nothing set,
    // alpha 0.5, scale 1. (The struct's own initialisers are zero; ported
    // code calls this where the original constructs one.)
    void construct();
    // MA 0x0003d550: the defaults every material starts from: the mask gets
    // 0x117 (shading, blend, bits 6:5, filter, z write), the bits become
    // 0x427 (gouraud, normal blending, bit 5, z write), alpha 0.5, scale 1.
    // Returns true.
    bool setDefaults();
    // MA 0x000341a0 MaterialRenderState::SetBlend(mode): the blend mode in
    // bits 4:2 (1 normal, 2 alpha, 3 additive, 4 subtractive), z writes off
    // for the blended modes 2-4 and on for any other; the mask gets the
    // blend and z-write bits. Returns true.
    bool setBlend(std::int32_t mode);
    // MA 0x0003c330 RenderState::SetAlpha: alpha in [0, 1] (compared with
    // the doubles 0.0 and 1.0; a NaN passes both tests and is stored) is
    // stored and the mask gets 0x40; false and nothing changed otherwise.
    bool setAlpha(float a);
    // MA 0x0003d500: a scale at or above 0 (a NaN passes) is stored and the
    // mask gets 0x80; false and nothing changed below 0.
    bool setScale(float s);
    // MA 0x0003d570 MaterialRenderState::Merge: this state (the overrides of
    // an instance) takes the fields `other` (a material's own state) sets
    // and this one does not: shading, blend (through setBlend, which also
    // claims the z write), bits 6:5, bit 7, filter, two-sided, z write, bits
    // 12:11; the alpha and the scale of both multiply. A state with nothing
    // set becomes a copy. Returns true.
    bool merge(const MaterialRenderState& other);
    // MA 0x0003d160 MaterialRenderState::Apply: the cull mode (two-sided:
    // none, else the renderer's), and with the device's colour mode on the
    // blend (factors, operation, blend enable, fog colour and end restored or
    // changed, alpha reference), the z write (with the z-write mode on), the
    // shade mode and lighting, the texture filters of stages 0-2 and the
    // solid fill. False for a blend mode outside 1-4, true otherwise.
    bool apply() const;
};

// MA 0x000336e0 MaterialRenderState::Equals (named DisplaySettings::Equals
// before): equal when both masks are 0, or when all four words are equal (the
// floats compared as bit patterns, as the original compares dwords). MA
// 0x0003d100 and 0x0003d130 (the copy constructor and the assignment, the
// latter checking for self-assignment) are the struct's implicit copies.
bool equals(const MaterialRenderState& a, const MaterialRenderState& b);

} // namespace ma::engine
