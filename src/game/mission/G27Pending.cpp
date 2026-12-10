#include "game/mission/G27Pending.h"

#include "core/Crc32.h"
#include "core/Pending.h"
#include "game/world/World.h"
#include "vfs/FileManager.h"

namespace ma::game::g27_pending {

using engine::MoeEntity;

// --- vfs ------------------------------------------------------------------------------------

std::uint32_t File_GetCrc(std::string_view path) {
    MA_PENDING(0x00026640, "File::GetCrc");
    if (path.empty() || path.front() == '\0')
        return 0;
    const vfs::FileManager* files = World::defaultFileManager();
    if (files == nullptr || !files->exists(path))
        return 0;
    return crc32::hashStringNoCase(files->currentDirectory().makeAbsolute(path));
}

// --- G03 ------------------------------------------------------------------------------------

int PlayerList_Count() {
    MA_PENDING(0x00235320, "PlayerList (the players' vector 0x387cf4)");
    return 0;
}

MoeEntity* PlayerList_GetPlayer(int /*index*/) {
    MA_PENDING(0x000d2770, "PlayerList::GetPlayer");
    return nullptr;
}

std::int32_t MAPlayer_GetStat(MoeEntity* /*player*/, std::int32_t /*stat*/) {
    MA_PENDING(0x000d3fe0, "MAPlayer +0xec (statistics, slot 0)");
    return 0;
}

MoeEntity* MAPlayer_GetVehicle(MoeEntity* /*player*/) {
    MA_PENDING(0x000d2880, "MAPlayer::GetVehicle");
    return nullptr;
}

// --- G28 ------------------------------------------------------------------------------------

std::int32_t CountLivingMechs() {
    MA_PENDING(0x00103090, "CountLivingMechs");
    return 0;
}

// --- G05 / G07 ------------------------------------------------------------------------------

void MAMech_SetResourceZoneFlag(MoeEntity* /*mech*/, std::int32_t /*type*/, bool /*inside*/) {
    MA_PENDING(0x000ef030, "MAMech::SetResourceZoneFlag");
}

float MAMech_Heat(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x598 (heat)");
    return 0.0f;
}

float MAMech_MaxHeat(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x590 (maximum heat)");
    return 0.0f;
}

void MAMech_SetHeat(MoeEntity* /*mech*/, float /*heat*/) {
    MA_PENDING(0x000ef050, "MAMech::SetHeat");
}

float MAMech_JumpJetCharge(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x50c (jump jet charge)");
    return 0.0f;
}

float MAMech_JumpJetMax(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x514 (jump jet maximum)");
    return 0.0f;
}

void MAMech_SetJumpJetCharge(MoeEntity* /*mech*/, float /*charge*/) {
    MA_PENDING(0x000f43b0, "MAMech +0x50c (jump jet charge, set)");
}

void MechArmor_ApplyDamage(MoeEntity* /*mech*/, std::int32_t /*amount*/, std::int32_t /*a*/,
                           std::int32_t /*b*/) {
    MA_PENDING(0x001052f0, "MechArmor::ApplyDamage");
}

// --- E12 ------------------------------------------------------------------------------------

engine::SceneNode* mgFXSceneNode_New() {
    MA_PENDING(0x0020ea10, "mgFX::SceneNode::SceneNode");
    return nullptr;
}

bool mgFXSceneNode_Load(engine::SceneNode* /*node*/, std::string_view /*path*/) {
    MA_PENDING(0x0020e660, "mgFX::SceneNode::Load");
    return false;
}

// --- G01 / E06 ------------------------------------------------------------------------------

void RenderHelper_DrawCircle(const Vec3& /*centre*/, float /*radius*/, std::int32_t /*segments*/,
                             std::uint32_t /*argb*/) {
    MA_PENDING(0x0004aea0, "RenderHelper circle");
}

void RenderHelper_DrawArrow(const Vec3& /*origin*/, Transform& /*rotation*/, float /*length*/, float /*size*/,
                            std::uint32_t /*argb*/) {
    MA_PENDING(0x0004aac0, "RenderHelper arrow");
}

} // namespace ma::game::g27_pending
