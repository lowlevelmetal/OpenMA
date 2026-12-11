#pragma once

// MAComponentFrameRateGraph (RuntimeClass, parent MAComponent; vtable
// 0x2f6dd0, 22 slots, 0xc4 bytes, descriptor 0x34bad0; frontend map 8.2:
// "TESTING: Frame Rate Graph"): a graph of the frame rate. Every fifth frame Update puts the
// game timer's frame rate over those frames in front of a deque of floats
// and drops the oldest once the deque reaches "DisplayTicks"; Render draws
// the samples as a red line two pixels apart, bottom-aligned (one pixel per
// frame per second), a blue line at 30 and a scale of ticks every ten. No
// retail form holds it.
//
// The deque is STLport's (MA 0x000b34d0 its iterator's operator-, MA
// 0x000b38e0 and MA 0x000b39e0 its map's set-up, MA 0x000b3ac2 the latter's
// unwind handler); OpenMA uses std::deque, whose order is the same.
//
// Frame rate (PLAN 4.11): the samples are taken in Update (game frames);
// Render (drawn frames) only draws them. The game timer is fed in game
// frames, so the graph shows the game-frame rate, as the original's.

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <deque>
#include <memory>

namespace ma::game {

class MAComponentFrameRateGraph : public MAComponent {
public:
    // The edit-mode rectangle's colour, the samples' line (red 0xa0), the 30
    // line (blue 0xa0) and the scale's ticks (grey 0xa0), as bytes blue,
    // green, red, alpha.
    static constexpr Rgba8 kEditColour = {0xff, 0xff, 0xff, 0x80};
    static constexpr Rgba8 kSampleColour = {0x00, 0x00, 0xa0, 0xff};
    static constexpr Rgba8 kThirtyColour = {0xa0, 0x00, 0x00, 0xff};
    static constexpr Rgba8 kTickColour = {0xa0, 0xa0, 0xa0, 0xff};
    // The scale: 16 ticks ten pixels apart, every fifth one 5 pixels long,
    // the others 2.
    static constexpr std::int32_t kTicks = 16;
    static constexpr std::int32_t kTickSpacing = 10;

    // MA 0x000b3cc0 MAComponentFrameRateGraph::ctor: MAComponent's; an empty
    // deque (MA 0x000b39e0 with 0 elements); DBNode flags |= 0x11; 50 ticks
    // shown, a sample every 5 frames.
    MAComponentFrameRateGraph();
    // MA 0x000b3b60 MAComponentFrameRateGraph::dtor, MA 0x000b3bf0 (deleting).
    ~MAComponentFrameRateGraph() override;

    // MA 0x000b3e10 MAComponentFrameRateGraph::Create (0xc4 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845b4).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b3440 MAComponentFrameRateGraph::GetRuntimeClass (descriptor 0x34bad0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b3ec0 MAComponentFrameRateGraph::LoadProperties:
    // "DisplayTicks" (uint32); then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b3d60 MAComponentFrameRateGraph::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6: MA 0x0006af50 (GoGuiRootComponent::Initialize's body, shared):
    // GoGuiComponent's.
    // slot 7 (+0x1c) MA 0x000b3960 MAComponentFrameRateGraph::Release: the
    // samples cleared when there are any, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000b3450 MAComponentFrameRateGraph::GetTypeName.
    const char* typeDescription() const override { return "TESTING: Frame Rate Graph"; }
    // slot 13 (+0x34) MA 0x000b3530 MAComponentFrameRateGraph::Render (drawn
    // frames): MAComponent's; when the form shows its edit handles, a
    // translucent white rectangle over the viewport only. Otherwise, from x =
    // viewport x + DisplayTicks - samples, each sample after the first joined
    // to the one before by a line, 2 pixels per sample, at height bottom -
    // rate; the 30 line from the viewport's left to the last sample's x at
    // bottom - 30; the ticks upwards from the bottom.
    bool render() override;
    // slot 14 (+0x38) MA 0x000b3c10 MAComponentFrameRateGraph::Update (game
    // frames): MA 0x00011690's `true`; when the game timer's frame count is
    // a multiple of the sample interval, Timer::GetFPS(interval) as a float
    // in front, and the oldest dropped when the samples reach DisplayTicks.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000b3460 MAComponentFrameRateGraph::GetHelpText.
    const char* helpText() const override {
        return "Line graph of instantaneous framerate.  Blue line is 30fps, red line is current fps.";
    }

    const std::deque<float>& samples() const { return m_samples; }
    std::uint32_t displayTicks() const { return m_displayTicks; }
    std::uint32_t sampleInterval() const { return m_sampleInterval; }

private:
    std::deque<float> m_samples;        // +0x94..+0xbb (STLport deque: start, finish, map, map size)
    std::uint32_t m_displayTicks = 50;  // +0xbc "DisplayTicks"
    std::uint32_t m_sampleInterval = 5; // +0xc0, frames between samples
};

} // namespace ma::game
