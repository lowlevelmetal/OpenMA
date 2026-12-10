#include "game/mech/G07Pending.h"

#include "core/Pending.h"
#include "engine/moe/MoeMsg.h"

namespace ma::game::g07_pending {

using engine::MoeEntity;

// --- G03 -----------------------------------------------------------------------------------------

bool GameOptions_isNetworkGame() {
    MA_PENDING(0x000e5620, "GameOptions::Get +0x84 (network game)");
    return false;
}

MoeEntity* PlayerList_getPlayer(std::int32_t /*index*/) {
    MA_PENDING(0x000d2770, "PlayerList::GetPlayer");
    return nullptr;
}

MoeEntity* MAPlayer_getVehicle(MoeEntity* /*player*/) {
    MA_PENDING(0x000d2880, "MAPlayer::GetVehicle");
    return nullptr;
}

std::int32_t MAPlayer_getLocalIndex(MoeEntity* /*player*/, std::int32_t /*index*/) {
    MA_PENDING(0x000d2700, "MAPlayer::GetLocalIndex");
    return 0;
}

std::int32_t MAPlayer_getPort(MoeEntity* /*player*/) {
    MA_PENDING(0x000d2390, "MAPlayer::GetPort");
    return -1;
}

std::int32_t MAPlayer_index(const MoeEntity* /*player*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xa8 (index)");
    return -1;
}

bool MAPlayer_rumbleOn(const MoeEntity* /*player*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xc2 (rumble on)");
    return false;
}

float MAPlayer_lastDamageTime(const MoeEntity* /*player*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xe8 (last damage time)");
    return 0.0f;
}

void MAPlayer_incrementStat(MoeEntity* /*player*/, std::int32_t /*stat*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xec (statistics, slots 0 and 1)");
}

bool Profile_vibrationP1() {
    MA_PENDING(0x0038637d, "profile Vibration byte (player 1)");
    return false;
}

bool Profile_vibrationP2() {
    MA_PENDING(0x00384b0d, "profile Vibration byte (player 2)");
    return false;
}

// --- G05 -----------------------------------------------------------------------------------------

bool MAMech_playerRumbleOn(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000ef5c0, "MAMech::PlayerRumbleOn");
    return true;
}

std::int32_t MAMech_playerPort(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000ef5f0, "MAMech::GetPlayerPort");
    return -1;
}

std::int32_t MAMech_animationIndex(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000eeef0, "MAMech::GetAnimationIndex");
    return 0;
}

void MAMech_applyAnimSpeed(MoeEntity* /*mech*/, float /*speed*/, Vec3& /*out*/) {
    MA_PENDING(0x000f25f0, "MAMech::ApplyAnimSpeed");
}

void MAMech_stomp(MoeEntity* /*mech*/, MoeEntity* /*target*/) {
    MA_PENDING(0x000f15d0, "MAMech::Stomp");
}

std::uint32_t MAMech_limbTemplate(const MoeEntity* /*mech*/, bool /*left*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x970/+0x974 (arm limb templates)");
    return 0;
}

std::int32_t MAMech_type(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (mech type)");
    return 0;
}

bool MAMech_slot57(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech slot 57 (+0xe4)");
    return false;
}

void MAMech_prepareLimb(MoeEntity* /*mech*/, MoeEntity* /*limb*/) {
    MA_PENDING(0x000f5f30, "MAMech::PrepareLimb");
}

// --- G08 -----------------------------------------------------------------------------------------

void MAWeaponLoadout_c6110(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c6110, "MAWeaponLoadout (weapon groups after a lost limb)");
}

// --- G09/G10/G20/G21 -----------------------------------------------------------------------------

std::uint32_t MAProjectile_splashDamage(const MoeEntity* /*p*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x1f0 (splash damage)");
    return 0;
}

std::uint32_t MAProjectile_damage(const MoeEntity* /*p*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x218 (damage)");
    return 0;
}

std::uint32_t MAProjectile_field228(const MoeEntity* /*p*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x228");
    return 0;
}

std::int32_t MAProjectile_playerIndex(const MoeEntity* /*p*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x258 (player index)");
    return -1;
}

std::uint32_t MAEffect_splashDamage(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x190 (splash damage)");
    return 0;
}

std::uint32_t MAEffect_damage(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x220 (damage)");
    return 0;
}

std::int32_t MAEffect_playerIndex(const MoeEntity* /*e*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x22c (player index)");
    return -1;
}

void MAEffectShield_setRadius(MoeEntity* /*shield*/, float /*radius*/) {
    MA_PENDING(0x00130180, "MAEffectShield +0x230 (radius)");
}

std::uint32_t MARubble_damage(const MoeEntity* /*rubble*/) {
    MA_PENDING(0x0012faa0, "MARubble +0x230 (contact damage)");
    return 0;
}

float MABuildingDestroyed_damageRate(const MoeEntity* /*e*/) {
    MA_PENDING(0x00126fd0, "MABuildingDestroyed +0x194 (damage rate)");
    return 0.0f;
}

float MACorporalDestroyed_damageRate(const MoeEntity* /*e*/) {
    MA_PENDING(0x0017aca0, "MACorporalDestroyed +0x190 (damage rate)");
    return 0.0f;
}

float MATurret_engageRadius(const MoeEntity* /*turret*/) {
    MA_PENDING(0x001381b0, "MATurret +0x890 (engagement radius)");
    return 0.0f;
}

bool MATank_field8a5(const MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x8a5");
    return false;
}

// --- G11 -----------------------------------------------------------------------------------------

bool ArmorLocation_damage(ArmorLocation& /*location*/, std::int32_t /*amount*/) {
    MA_PENDING(0x00189ef0, "ArmorLocation::Damage");
    return false;
}

void MAAIBrain_setEnabled(MAAIBrain* /*brain*/, bool /*enabled*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x84 (enabled)");
}

void MAAIBrain_notifyAttacker(MAAIBrain* /*brain*/, std::uint32_t /*arg*/) {
    MA_PENDING(0x0018ac50, "MAAIBrain::NotifyAttacker");
}

std::int32_t MAAIBrain_mode(const MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x100 (mode)");
    return 0;
}

// --- G17/E13 -------------------------------------------------------------------------------------

X87 MATerrain_getHeight(const Vec3& /*position*/) {
    MA_PENDING(0x000de590, "MATerrain::GetHeight");
    return 0.0;
}

void MATerrain_getNormal(Vec3& out, const Vec3& /*position*/) {
    MA_PENDING(0x000de9d0, "MATerrain::GetNormal");
    out = Vec3{0.0f, 1.0f, 0.0f};
}

void* MATerrainInfo_get() {
    MA_PENDING(0x0013b9f0, "MATerrainInfo::Get");
    return nullptr;
}

bool MATerrainInfo_isInZone(void* /*info*/, std::int32_t /*a*/, std::int32_t /*zone*/, float /*x*/,
                            float /*z*/) {
    MA_PENDING(0x0013baa0, "MATerrainInfo::IsInZone");
    return false;
}

const void* MATerrainInfo_layer(void* /*info*/, std::int32_t /*a*/, std::int32_t /*n*/) {
    MA_PENDING(0x0013ba70, "MATerrainInfo (zone layer)");
    return nullptr;
}

std::uint32_t TerrainLayer_bits(const void* /*layer*/) {
    MA_PENDING(0x0013c1e0, "TerrainLayer +0x10 (zone bits)");
    return 0;
}

std::uint32_t MATerrainInfo_zoneBitsAt(void* /*info*/, float /*x*/, float /*z*/) {
    MA_PENDING(0x0013bb00, "MATerrainInfo (zone bits at a position)");
    return 0;
}

X87 Terrain_getHeight(const Vec3& /*position*/) {
    MA_PENDING(0x000628a0, "Terrain::GetHeight");
    return 0.0;
}

X87 Terrain_getHeightAndNormal(const Vec3& /*position*/, Vec3& /*normal*/) {
    MA_PENDING(0x00062ad0, "Terrain::GetHeightAndNormal");
    return 0.0;
}

// --- E10 -----------------------------------------------------------------------------------------

void AnimNode_rebindBones(engine::SceneNode* /*node*/) {
    MA_PENDING(0x00053d30, "AnimNode::RebindBones");
}

// --- G25 -----------------------------------------------------------------------------------------

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*modifier*/) {
    MA_PENDING(0x0015d530, "MAModSubObjectState +0xe0 (flags)");
    return 0;
}

// --- G28 -----------------------------------------------------------------------------------------

bool MAMsg_isValid(const engine::MoeMsg& msg) {
    MA_PENDING(0x00195180, "MAMsg::IsValid");
    return msg.engine::MoeMsg::isValid();
}

// --- G30 -----------------------------------------------------------------------------------------

void ChatterBox_playEvent(std::string_view /*name*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x000d2060, "ChatterBox::PlayEvent");
}

} // namespace ma::game::g07_pending
