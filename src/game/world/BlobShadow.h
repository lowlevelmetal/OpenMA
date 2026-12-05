#pragma once

// The blob shadows (local/re/maps/gameobj.md 4.4 step 9): soft dark spots
// drawn on the terrain under the shadow-casting nodes near each active
// camera. BlobShadow::Init runs at the end of Game::InitLevel; the drawing
// (MA 0x000ce220) runs from App::RenderScene. Drawing only: nothing here
// feeds back into the game.
//
// The three static vectors of the original (constructed by the static
// initialisers of slots 139 and 140, and one more): the sphere query's
// result 0x387c08 (512 null entries first), the record list 0x387c14 (512
// zero records first) and the casters gathered 0x387c20.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <vector>

namespace ma::engine {
class SceneMgr;
class SceneNode;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

namespace BlobShadow {

// One spot (0x1c bytes), the record the renderer's DrawScreenOverlays (slot
// 47, +0xbc) takes as its ScreenOverlay: the spot's place in the terrain's
// texture space, its height above the ground (the renderer does not read
// it), its colour bytes (a D3DCOLOR), its size and whether it is drawn.
struct Record {
    float u = 0.0f;            // +0x00 world x / terrain width
    float height = 0.0f;       // +0x04 above the ground
    float v = 0.0f;            // +0x08 1 - world z / terrain depth
    std::uint8_t rgba[4] = {}; // +0x0c
    float sizeU = 0.0f;        // +0x10
    float sizeV = 0.0f;        // +0x14
    bool used = false;         // +0x18
};

// MA 0x000ccc00 BlobShadow::Init: without an environment that lists shadow
// casters, the lightmap pass off and no blob shadows. Otherwise every
// shadowed entity's node gets its shadow type (MA 0x000cbd30 then MA
// 0x000cbcd0, post-order over the level), the texture Terrain/spot.tif is
// loaded, the terrain is given the scene's main light (MA 0x000ccba0) and the
// lightmap pass is on.
bool init();
// MA 0x000cbd30 (unnamed; OpenMA: SetShadowTypeCB): an MAEntity whose +0x78
// is 1 casts shadow type 5 (or 1 with `alternate`) on its road node or its
// own node.
bool setShadowTypeCB(engine::MoeEntity& entity, bool alternate);
// MA 0x000cbcd0 (unnamed; OpenMA: SetReceiveTypeCB): an MAEntity with +0x74
// gives its node shadow type 1.
bool setReceiveTypeCB(engine::MoeEntity& entity, bool alternate);
// MA 0x000ccba0 (unnamed; OpenMA: FindShadowLight): the first active child of
// the scene root that is a visible light of kind 2.
engine::SceneNode* findShadowLight(engine::SceneNode* root);

// MA 0x000ce220 (unnamed; OpenMA: BlobShadow::Render): for each active
// camera the casters near it are gathered, then their spots drawn. OpenMA
// (frame rate, PLAN 4.11): a drawn frame between game frames passes its
// blend `alpha`, and the spots follow the casters' blended world positions
// (SceneNode::drawWorld); alpha 1 is the original's drawing. The gathering
// (the SDS query) uses the current state.
bool render(float alpha = 1.0f);
// MA 0x000cde00 (unnamed; OpenMA: GatherCasters(scene, camera, out)): the
// SDS's sphere query of radius 0.625 * the camera's view distance, centred
// half that distance ahead of the camera; then the casters below each hit.
bool gatherCasters(engine::SceneMgr* scene, engine::SceneNode* camera, std::vector<engine::SceneNode*>& out);
// MA 0x000cdd60 (unnamed; OpenMA: CollectCasters(node, out)): the node when
// it is a light that casts a blob shadow, then its active children's.
bool collectCasters(engine::SceneNode* node, std::vector<engine::SceneNode*>& out);
// MA 0x000ce1a0 (unnamed; OpenMA: DrawSpots(scene, terrain, texture))
void drawSpots(engine::SceneMgr* scene, void* terrain, engine::mgTexture* texture, float alpha = 1.0f);
// MA 0x000cdf20 (unnamed; OpenMA: BuildRecords(casters, records, terrain)):
// a record for each caster above the ground and not higher than its
// maximum: the spot's texture position, its size and colour, fading from
// the near size and colour at the minimum height to the far ones at the
// maximum (alpha 96 at the minimum).
void buildRecords(const std::vector<engine::SceneNode*>& casters, std::vector<Record>& records, void* terrain,
                  float alpha = 1.0f);

// The static vectors (slots 139 and 140: MA 0x00235240 and MA 0x00235260,
// with MA 0x000cd1e0 and MA 0x000cd290 their constructors).
std::vector<engine::SceneNode*>& queryScratch(); // 0x387c08
std::vector<Record>& records();                  // 0x387c14
std::vector<engine::SceneNode*>& casters();      // 0x387c20
void constructQueryScratch();
void constructRecords();
// The statistics 0x3849c4 (casters drawn) and 0x3849c0.
std::uint32_t lastCasterCount();
std::uint32_t stat3849c0();

} // namespace BlobShadow

} // namespace ma::game
