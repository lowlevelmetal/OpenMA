#pragma once

// OpenMA debugging aid (not in MA): the frame-rate log
// (OPENMA_DEBUG_FRAME_LOG=<file>; docs/framerate.md). The game frames and the
// drawn frames are apart (docs/architecture.md, "Frame rate"); this log
// writes one line per game frame with hashes of the game's state, and one per
// drawn frame with what it drew, so that runs at different display rates can
// be compared (the game frames must match exactly: nothing drawn may feed
// back) and the drawn motion checked for smoothness.
//
//   G <game frame> t=<game ms> dt=<ms> ent=<hash>/<entities>
//     scene=<hash>/<nodes> rnd=<hash> moved=<nodes> jumps=<nodes>
//     longest=<units> cam=<x y z> mech=<x y z>
//    J type=<t> name=<n> parent=<n> move=<units> from=<x y z> to=<x y z>
//      rows=<scale before>/<after> drawn=on-parent|as-is
//                                               (a node drawn unblended)
//   D <drawn frame> wall=<s> sim=<s> gf=<game frames run> a=<alpha>
//     views=<n> va=<alpha> cam=<x y z> fwd=<x y z> mech=<x y z>
//     mfwd=<x y z> mview=<x y z> torso=<x y z> tfwd=<x y z>
//    N <serial>:<name> <x y z>                  (OPENMA_DEBUG_FRAME_LOG_PARTS)
//    P <serial>:<effect>/<emitter> <id> <age> <x y z>
//
// The G line's camera and 'Mech are the game frame's (the current world
// matrices); moved counts the nodes whose world matrix changed in it and
// jumps those of them drawn unblended (a J line each). The D line's are those
// drawn: the view RenderView gave the renderer camera (its position and
// forward axis), the 'Mech's nodes blended by the drawn frame's alpha, and
// the 'Mech's position in that view (x right, y up, z ahead). `sim` is the
// real time the game clock was told (the synthetic one with
// OPENMA_DEBUG_DISPLAY_RATE). A J line's `drawn` says whether the node is
// drawn on its parent's drawn matrix or as it is (SceneNode::drawWorld).
// With OPENMA_DEBUG_FRAME_LOG_PARTS set, each D line is followed by the
// player vehicle's drawn parts (N: every model part, light and effect node
// the cull pass draws) and the particles of its effects (P, numbered as
// they are born), where they are drawn in the vehicle's drawn frame
// (docs/framerate.md 3.11). tools/framerate/framelog.py reads it.

#include <cstdint>
#include <string>

namespace ma::game::frame_log {

// The state of the game after a game frame, as hashes (FNV-1a, 64 bits).
struct GameFrameState {
    std::uint64_t entities = 0; // every entity of the library: UID, class, hit points, position, heading
    std::uint64_t scene = 0;    // every scene node: type, name, flags, world matrix
    std::uint64_t random = 0;   // the rand() stream, the MT19937 statics and the game's MT19937
    std::uint32_t gameTimeMs = 0;
    std::uint32_t frameDtMs = 0;
    std::size_t entityCount = 0;
    std::size_t nodeCount = 0;

    bool operator==(const GameFrameState&) const = default;
    std::string describe() const;
};
GameFrameState captureGameFrame();

// Whether OPENMA_DEBUG_FRAME_LOG is set (read once).
bool enabled();
// A game frame has run (`index` counts them from 1).
void gameFrame(std::uint64_t index);
// A frame has been drawn: `wall` the real clock (s), `sim` the real time the
// game clock has been told (s), `gameFrames` the game frames run, `alpha` the
// blend drawn.
void drawnFrame(std::uint64_t index, double wall, double sim, std::uint64_t gameFrames, double alpha);

} // namespace ma::game::frame_log
