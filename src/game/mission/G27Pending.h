#pragma once

// Unit G27's calls into code that is not ported yet (port plan 4.7): one stub
// per target, named after it, each citing the target's address so that
// searching for "MA_PENDING(0x<address>" finds it when the owner lands.
//
// What the neutral values leave working: without MAPlayer (G03) the player
// list is empty, so the nation statistics are 0 and no nation is present;
// without MAMech (G05) and MechArmor (G07) a resource zone counts its
// resources but changes nothing on the mech; without mgFX (E12) no effect is
// instantiated or cached; without RenderHelper (G01/E06) the start points draw
// no helper. File::GetCrc (a vfs foundation function the vfs module has not
// ported yet) has a stand-in, see below.

#include "core/Math.h"

#include <cstdint>
#include <string_view>

namespace ma {
class Transform;
} // namespace ma

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game::g27_pending {

// --- vfs: File::GetCrc --------------------------------------------------------------------
// MA 0x00026640 File::GetCrc(path): the content CRC-32 of the file (the
// package record's, computed on the first request), 0 for an empty path or a
// file that is not found. The ResourceCache keys its caches by it. Stand-in
// until the vfs module ports it: 0 for an empty or missing path (the World's
// file manager decides), otherwise the engine CRC-32 of the lower-cased
// absolute path. Two files with the same content under different names share
// one cache entry in the original and two here.
std::uint32_t File_GetCrc(std::string_view path);

// --- G03: the player list ------------------------------------------------------------------
// MA 0x00387cf4..0x00387cf8 (the players' vector, StaticInit 0x00235320): its size.
int PlayerList_Count();
// MA 0x000d2770 PlayerList::GetPlayer(index, library)
engine::MoeEntity* PlayerList_GetPlayer(int index);
// MAPlayer +0xec (constructor MA 0x000d3fe0): the statistics object; its
// slot 0 reads statistic `stat`.
std::int32_t MAPlayer_GetStat(engine::MoeEntity* player, std::int32_t stat);
// MA 0x000d2880 MAPlayer::GetVehicle
engine::MoeEntity* MAPlayer_GetVehicle(engine::MoeEntity* player);

// --- G28: the living players' mechs --------------------------------------------------------
// MA 0x00103090 (unnamed; OpenMA: CountLivingMechs): the players whose
// vehicle is an MAMech with +0x8ec set.
std::int32_t CountLivingMechs();

// --- G05 / G07: the mech a resource zone serves -----------------------------------------
// MA 0x000ef030 (named MAMech::AddWeaponHeat; it stores `inside` at +0x4c0 +
// type, OpenMA: MAMech::SetResourceZoneFlag)
void MAMech_SetResourceZoneFlag(engine::MoeEntity* mech, std::int32_t type, bool inside);
// MAMech +0x598 (heat) and +0x590 (its maximum) (constructor MA 0x000f43b0)
float MAMech_Heat(engine::MoeEntity* mech);
float MAMech_MaxHeat(engine::MoeEntity* mech);
// MA 0x000ef050 MAMech::SetHeat
void MAMech_SetHeat(engine::MoeEntity* mech, float heat);
// MAMech +0x50c (the jump jets' charge) and +0x514 (its maximum)
float MAMech_JumpJetCharge(engine::MoeEntity* mech);
float MAMech_JumpJetMax(engine::MoeEntity* mech);
void MAMech_SetJumpJetCharge(engine::MoeEntity* mech, float charge);
// MA 0x001052f0 MechArmor::ApplyDamage(amount, location, part) on the mech's
// armour (+0x1e4).
void MechArmor_ApplyDamage(engine::MoeEntity* mech, std::int32_t amount, std::int32_t a, std::int32_t b);

// --- E12: the effect scene nodes ------------------------------------------------------------
// MA 0x0020ea10 mgFX::SceneNode::SceneNode (0x1a0 bytes from the "mgFX\SceneNode"
// heap, built with the World's scene services) and MA 0x0020e660
// mgFX::SceneNode::Load(path, 0). Null and false while pending.
engine::SceneNode* mgFXSceneNode_New();
bool mgFXSceneNode_Load(engine::SceneNode* node, std::string_view path);

// --- G01 / E06: the debug helpers -------------------------------------------------------------
// MA 0x00011900 RenderHelper::Get, then MA 0x0004aea0 (a circle: centre,
// radius, segments, ARGB colour) and MA 0x0004aac0 (an arrow: origin,
// rotation, length, size, ARGB colour).
void RenderHelper_DrawCircle(const Vec3& centre, float radius, std::int32_t segments, std::uint32_t argb);
void RenderHelper_DrawArrow(const Vec3& origin, Transform& rotation, float length, float size,
                            std::uint32_t argb);

} // namespace ma::game::g27_pending
