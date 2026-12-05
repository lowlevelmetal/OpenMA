#pragma once

// The render-state block of a material and the per-instance override a scene
// node or a draw carries (0x10 bytes; render map 7, MaterialRenderState): a
// mask of the fields it sets, the packed bits (shading 1:0, blend 4:2, the
// point-filter bit 8, two-sided bit 9, z-write bit 10, bits 11-12), an alpha
// (opacity, mask bit 0x40) and a scale.
//
// Unit E03 owns the three functions of it that sit in the renderer's code
// (equality, SetBlend and SetAlpha); the constructor (MA 0x0003d530), Merge (MA
// 0x0003d570), Apply (MA 0x0003d160) and the rest are unit E05's, which
// extends this struct when it lands.

#include <cstdint>

namespace ma::engine {

struct MaterialRenderState {
    // The mask bits SetBlend and SetAlpha set.
    static constexpr std::uint32_t kBlendSet = 0x2;
    static constexpr std::uint32_t kZWriteSet = 0x100;
    static constexpr std::uint32_t kAlphaSet = 0x40;
    // The bits' fields.
    static constexpr std::uint32_t kBlendMask = 0x1c; // bits 4:2
    static constexpr std::uint32_t kZWrite = 0x400;

    std::uint32_t mask = 0; // +0x0
    std::uint32_t bits = 0; // +0x4
    float alpha = 0;        // +0x8
    float scale = 0;        // +0xc

    // MA 0x000341a0 MaterialRenderState::SetBlend(mode): the blend mode in
    // bits 4:2 (1 normal, 2 alpha, 3 additive, 4 subtractive), z writes off
    // for the blended modes 2-4 and on for any other; the mask gets the
    // blend and z-write bits. Returns true.
    bool setBlend(std::int32_t mode);
    // MA 0x0003c330 RenderState::SetAlpha: alpha in [0, 1] (compared with
    // the doubles 0.0 and 1.0; a NaN passes both tests and is stored) is
    // stored and the mask gets 0x40; false and nothing changed otherwise.
    bool setAlpha(float a);
};

// MA 0x000336e0 MaterialRenderState::Equals (named DisplaySettings::Equals
// before): equal when both masks are 0, or when all four words are equal (the
// floats compared as bit patterns, as the original compares dwords).
bool equals(const MaterialRenderState& a, const MaterialRenderState& b);

} // namespace ma::engine
