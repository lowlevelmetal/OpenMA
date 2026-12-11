// Generated from G02Pending.h (by a script under local/work/G02): each stub
// logs once (MA_PENDING) and returns a neutral value.
#include "game/world/G02Pending.h"

#include "core/Pending.h"
#include "engine/sprite/Sprite2DMgr.h"

namespace ma::game::g02_pending {

void FileManager_SetContentCacheEnabled(bool /*on*/) {
    MA_PENDING(0x00024590, "FileManager::SetContentCacheEnabled");
}

void ContentCache_Clear() {
    MA_PENDING(0x00025d30, "ContentCache::Clear");
}

bool Profile_ExtraMechsUnlocked(int /*profile*/) {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the profile's +0x95)");
    return false;
}

std::int32_t Profile_CurrentDifficulty() {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the difficulty 0x386394)");
    return {};
}

void* Terrain_RenderObject() {
    MA_PENDING(0x000debc0, "MATerrain (0x387d38)");
    return {};
}

void Terrain_SetShadowLight(engine::SceneNode* /*light*/) {
    MA_PENDING(0x000debc0, "MATerrain (+0x98)->+0x168");
}

std::uint32_t MAWpnGrpRef_GroupTemplate(MoeEntity* /*ref*/) {
    MA_PENDING(0x00127c60, "MAWpnGrpRef +0x74");
    return {};
}

void MAWpnGrp_CopyFromRef(MoeEntity* /*group*/, MoeEntity* /*ref*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa8/+0xac/+0xb0");
}

std::uint32_t MAWpnGrp_BarrelTemplate(MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa0");
    return {};
}

bool MAEnvironment_HasShadowCasters() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get (+0x160/+0x164)");
    return false;
}

bool MAEnvironment_EffectsFlag() {
    MA_PENDING(0x000d6e60, "MAEnvironment (0x387d0c)");
    return false;
}

void MAPowerUp_EnforceActiveLimit() {
    MA_PENDING(0x000cf780, "MAPowerUp::EnforceActiveLimit");
}

void MACorporalDestroyed_EnforceWreckLimit() {
    MA_PENDING(0x0017b1c0, "MACorporalDestroyed::EnforceWreckLimit");
}

} // namespace ma::game::g02_pending
