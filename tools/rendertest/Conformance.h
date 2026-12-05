#pragma once

// rendertest --conformance: renders one image per RHI feature case (vertex
// layouts, texture formats, mip chains, cube maps, render targets, copies
// from the scene, depth, stencil, blending, alpha test, fog, culling and
// fill modes, points and sprites, primitive types) through the Vulkan and the
// OpenGL backend, checks probe pixels in each image against values computed
// on the CPU, and compares the two backends' images pixel by pixel. The
// xgfx-* cases (XgfxCases.cpp) draw through the Direct3D 8 layer:
// fixed-function lighting, texture stages, fog, stencil shadow volumes, point
// sprites, translated vertex programs, register combiners, render targets,
// vertex and index buffers and the gamma ramp; with OPENMA_GAME_DATA set they
// also draw with the game's own programs. Always headless: SDL's offscreen
// video driver, nothing appears on screen.

#include "render/DisplaySettings.h"

#include <cstdint>
#include <string>

struct ConformanceOptions {
    ma::render::DisplaySettings settings; // validation; the backend when backendGiven
    bool backendGiven = false;            // only that backend: probes, no comparison
    std::string outDir;                   // PNGs: <case>_<backend>.png and <case>_diff.png
    std::string only;                     // run just this case
    int tolerance = 8;                    // per-channel difference that makes a pixel differ
    std::uint32_t msaa = 1;               // scene target samples (--msaa)
};

// 0: every probe holds and the backends agree; 1: a probe or comparison
// failed; 3: the API reported validation errors; 77: a backend could not be
// created (nothing to compare).
int runConformance(const ConformanceOptions& options);
