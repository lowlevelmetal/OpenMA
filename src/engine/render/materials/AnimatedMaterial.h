#pragma once

// ANIMATED (type 6; vtable 0x2eb590, 0xf8 bytes): a texture sequence
// ("<base name> 01<ext>" ...) played on the game clock (render map 7). The
// position (+0xd0, in loops) is the time since the start divided by the
// period while playing; the frame is position x frame count, and with
// blending on (the first stage only) two frames are cross-faded by the
// fraction through TFACTOR.
//
// Frame rate (PLAN 4.11): the clock is the game time (0x364610), which
// advances in game frames. A drawn frame between two game frames can show
// the time blended between them (setDrawnGameTime, set by the frame driver
// each drawn frame); unset, the pass reads the game time as the original.

#include "engine/render/materials/mgMaterial.h"

#include <optional>
#include <vector>

namespace ma::engine {

class AnimatedMaterial : public mgMaterial {
public:
    // Slot 15's block (0x18 bytes).
    struct Params {
        float position = 0.0f;    // +0x00 -> +0xd0
        std::int32_t loops = -1;  // +0x04 -> +0xb4
        bool playing = true;      // +0x08 -> +0xc0
        float period = 1.0f;      // +0x0c -> +0xe0, when playing
        bool restart = false;     // +0x10: restart the clock
        float startOffset = 0.0f; // +0x14: seconds from now
    };

    // MA 0x00042e60 AnimatedMaterial::AnimatedMaterial: no frames, mipmapped,
    // wrapped, endless, blended, playing, rate 1-1, period 1.
    explicit AnimatedMaterial(MaterialManager* owner);
    // slot 0 MA 0x00043030 (deleting; the +4 interface's MA 0x00042f10), MA
    // 0x00042f20: every frame released.
    ~AnimatedMaterial() override;

    // slot 1 MA 0x00042360
    std::int32_t type() const override { return 6; }
    // slot 3 MA 0x00042bc0: mgMaterial's, the frames (referenced) and the
    // settings; the position 0, and the start and the period drawn again
    // from the game's random stream A (0x3679c8).
    bool copyFrom(const mgMaterialBase& other) override;
    // slot 10 MA 0x00042480: the frames.
    std::int32_t textureCount() const override;
    // slot 11 MA 0x00042490
    bool texture(std::int32_t index, mgTexture** out) override;
    // slot 15 MA 0x000424c0. Returns true.
    bool setParams(const void* params) override;
    // slot 17 MA 0x00042980 AnimatedMaterial::EndPass
    bool endPass(std::int32_t stage, xgfx::Device* device) override;
    // slot 21 MA 0x00043050: "base" (quoted), animMaxFrameNum (64),
    // animLoops, animBlendFrames, animPlaying, animRate " %f - %f" (the
    // period drawn between them), animRandomStart (the start drawn up to it
    // from now), the tiling, mipmapping and bias, then every frame from 1 to
    // animMaxFrameNum the renderer finds.
    bool parseParams(fmt::IniFile& ini) override;
    // slot 25 MA 0x00042860: nothing before the start or past the loops; the
    // cross-fade (MA 0x00042630) on the first stage with blending, else the
    // current frame (MA 0x00042510).
    bool setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) override;

    // OpenMA: the game time drawn frames show (the previous game frame's
    // time blended to the current one's by the clock's alpha); nullopt
    // returns to the game time. Only the passes read it; loading, copying
    // and setParams keep the game time.
    static void setDrawnGameTime(std::optional<double> seconds);

    const std::vector<mgTexture*>& frames() const { return m_frames; }
    std::int32_t loops() const { return m_loops; }
    bool blendFrames() const { return m_blendFrames; }
    bool playing() const { return m_playing; }
    float randomStart() const { return m_randomStart; }
    float rateMin() const { return m_rateMin; }
    float rateMax() const { return m_rateMax; }
    float position() const { return m_position; }
    double startTime() const { return m_startTime; }
    float period() const { return m_period; }
    std::uint32_t addressU() const { return m_addressU; }
    std::uint32_t addressV() const { return m_addressV; }
    bool mipmapping() const { return m_mipmapping; }
    float mipmapBias() const { return m_mipmapBias; }

private:
    // MA 0x00042510 AnimatedMaterial::SetupStage: one frame in the stage,
    // MODULATE2X with the diffuse colour.
    bool setupStage(mgTexture* frame, std::int32_t stage);
    // MA 0x00042630 AnimatedMaterial::SetupCrossfade: the frame and the next
    // in the stage and the one after, blended by the fraction of `frame`.
    bool setupCrossfade(float frame, std::int32_t stage);

    std::vector<mgTexture*> m_frames; // +0x98
    bool m_mipmapping = true;         // +0xa4
    float m_mipmapBias = 0.0f;        // +0xa8
    std::uint32_t m_addressU = 1;     // +0xac
    std::uint32_t m_addressV = 1;     // +0xb0
    std::int32_t m_loops = -1;        // +0xb4
    bool m_blendFrames = true;        // +0xb8
    std::int32_t m_frameCount = 0;    // +0xbc (not set by the constructor)
    bool m_playing = true;            // +0xc0
    float m_randomStart = 0.0f;       // +0xc4
    float m_rateMin = 1.0f;           // +0xc8
    float m_rateMax = 1.0f;           // +0xcc
    float m_position = 0.0f;          // +0xd0
    double m_startTime = 0.0;         // +0xd8
    float m_period = 1.0f;            // +0xe0
    // +0xe4 .. +0xf0: cleared by the constructor, not read.
};

} // namespace ma::engine
