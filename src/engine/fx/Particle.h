#pragma once

// One particle of the mgFX library (local/re/maps/fx.md 7.2): a 0x60-byte
// record of the ParticleFX module's shared pool. Everything is in world
// space; the emitters move it (Emitter::updateParticle) and draw it.
//
// Frame rate (local/re/port/PLAN.md 4.11, docs/architecture.md "Frame
// rate"): the record also keeps what was drawn of it at the end of the
// previous game frame (position, size, rotation, colour), captured when a
// game frame updates it, so that a drawn frame between two game frames can
// blend the two (drawState). The game never reads the blend.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine::mgfx {

// The colour bytes at +0x54, in the order of a D3DCOLOR in memory.
enum ParticleColor : int { kBlue = 0, kGreen = 1, kRed = 2, kAlpha = 3 };

struct Particle {
    float age = 0.0f;           // +0x00 P0: normalised, dead at >= 1
    float ageRate = 0.0f;       // +0x04 P1: 1 / lifetime (per second)
    float size = 0.0f;          // +0x08 P2
    Vec3 rotation;              // +0x0c P3-P5: pitch, yaw, roll (radians)
    Vec3 angularVelocity;       // +0x18 P6-P8
    Vec3 velocity;              // +0x24 P9-P11
    Vec3 deceleration;          // +0x30 P12-P14
    Vec3 initialVelocity;       // +0x3c P15-P17: the signs the X/Z deceleration follows
    Vec3 position;              // +0x48 P18-P20
    std::uint8_t color[4] = {}; // +0x54 blue, green, red, alpha

    // OpenMA (frame rate): the drawn state at the end of the previous game
    // frame, and the game frame (SceneNode::gameFrame()) it was kept in; the
    // game frame the particle was born in (Emitter::drawnParticle draws an
    // attached particle with its effect's node over that game frame).
    Vec3 previousPosition;
    float previousSize = 0.0f;
    Vec3 previousRotation;
    std::uint8_t previousColor[4] = {};
    std::uint32_t previousFrame = 0;
    std::uint32_t bornFrame = 0;

    // OpenMA: keeps the drawn state as the previous one (the start of a game
    // frame's update of this particle).
    void keepPrevious(std::uint32_t frame);
    // OpenMA: no previous state to blend from (a particle just born).
    void resetPrevious(std::uint32_t frame);

    // OpenMA: the state to draw at `alpha` between the previous game frame
    // (0) and the last one (1), `frame` being SceneNode::gameFrame() when
    // drawing: the last game frame's exactly unless alpha is below 1 and the
    // particle was updated in the last game frame (kept in the game frame
    // before `frame`: the frame driver ends the game frame after the effects'
    // update). Positions, sizes and rotations are lerped, the colour bytes
    // lerped and rounded.
    Particle drawState(float alpha, std::uint32_t frame) const;
};

} // namespace ma::engine::mgfx
