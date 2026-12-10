#pragma once

// Unit G30's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// What the neutral values leave working: without GameOptions, PlayerList
// and MAPlayer (unit G03) the music controller finds no player and stays at
// level 1 of the mission's theme; without MARoot (G27) the theme is "G";
// without MAMover's AI brain (G07, G11) no unit is a threat. Without the
// decal manager (G09) the blob shadows draw nothing; without MAEnvironment
// (G18) their alpha stays 0.3. The World, MACorporal, the sound manager, the
// scene nodes and the renderer (units G02, G04, E02, E07, E03) are called
// directly.

#include "core/Vector.h"

#include <cstdint>

namespace ma {
struct Ray;
}

namespace ma::engine {
class MoeEntity;
class mgMaterialBase;
} // namespace ma::engine

namespace ma::game::pendingG30 {

// --- G03: GameOptions, PlayerList, MAPlayer -----------------------------------------------
// GameOptions (MA 0x000e52d0 GameOptions::GameOptions, the singleton of
// MA 0x000e5620 GameOptions::Get): +0x84 the multiplayer flag; +0x124 the
// game (non-null while one is set up).
bool GameOptions_IsMultiplayer();
bool GameOptions_HasGame();
// MA 0x000d2e70 PlayerList::GetLocal(index): the index-th local player
// (+0xc2) of the player table 0x387cf4. Neutral: none.
engine::MoeEntity* PlayerList_GetLocal(int index);
// MA 0x000d2880 MAPlayer::GetVehicle. Neutral: none.
engine::MoeEntity* MAPlayer_GetVehicle(engine::MoeEntity* player);

// --- G07 / G11: the AI brain ---------------------------------------------------------------
// MAMover's slot 42 (+0xa8; MA 0x00105c20 "none" in MAMover, overridden by
// the units with a brain): the unit's MAAIBrain. Neutral: none.
void* MAMover_GetAIBrain(engine::MoeEntity* unit);
// MAAIBrain +0x84 (MA 0x0018a230 MAAIBrain::MAAIBrain, unit G11): whether
// the brain is alerted. Neutral: false.
bool AIBrain_IsAlerted(void* brain);

// --- G27: MARoot ---------------------------------------------------------------------------
// MARoot +0x118 (MA 0x000fe5c0 MARoot::MARoot): the mission's MusicType
// (1 "A", 2 "W", other "G"). Neutral: 0.
std::int32_t MARoot_MusicType(engine::MoeEntity* root);

// --- G18: MAEnvironment --------------------------------------------------------------------
// MA 0x000d4ee0 MAEnvironment::Get (0x387d00; MA 0x000d6e60 its
// constructor). Neutral: none.
void* MAEnvironment_Get();
// MAEnvironment +0x1ec: the blob shadows' alpha. Neutral: 0.3.
float MAEnvironment_ShadowAlpha(void* environment);

// --- G09: the decal manager and its decals; G17: the terrain ------------------------------
// MA 0x000cc060 DecalMgr::Get (0x387c30). Neutral: none.
void* DecalMgr_Get();
// MA 0x00182c10 DecalMgr::StampConforming(ray, terrain, material, size, 0):
// a decal conforming to the ground the ray meets. Neutral: none.
void* DecalMgr_StampConforming(void* decalMgr, const Ray& ray, engine::MoeEntity* terrain,
                               engine::mgMaterialBase* material, float size);
// 0x00387d34: the terrain entity (MA 0x000debc0 MATerrain::MATerrain, unit
// G17). Neutral: none.
engine::MoeEntity* TerrainEntity();
// MA 0x0018d870 (unnamed; in unit G11's range): the decal's node (+4), when
// it has one, made visible or hidden (SceneNode::SetVisible(on, 1)).
void ShadowDecal_SetVisible(void* decal, bool visible);
// The decal's slot 2 (+0x08; the conforming decal DecalMgr::StampConforming
// makes, ConformingTerrainDecal, MA 0x00196610, unit G09): its position
// (+0x10) set to the ray origin again and its node marked dirty.
void ShadowDecal_Place(void* decal, const Vec3& origin);
// MA 0x0018d890 (unnamed; in unit G11's range): the decal's node, when it has
// one, through its render-item interface (+0x160) slot 1.
void ShadowDecal_Draw(void* decal);

} // namespace ma::game::pendingG30
