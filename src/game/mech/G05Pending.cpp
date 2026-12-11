#include "game/mech/G05Pending.h"

#include "core/Pending.h"

namespace ma::game::g05_pending {

using engine::MoeEntity;

// --- G11 -----------------------------------------------------------------------------------------

MAAIBrain* MAMechAIBrain_create(MAMech* /*owner*/) {
    MA_PENDING(0x00189220, "MAMechAIBrain::MAMechAIBrain");
    return nullptr;
}

void MAMechAIBrain_destroy(MAAIBrain* brain) {
    if (brain != nullptr)
        MA_PENDING(0x001891b0, "MAMechAIBrain destructor");
}

bool MAAIBrain_activate(MAAIBrain* /*brain*/, MAMech* /*owner*/) {
    MA_PENDING(0x001894e0, "MAMechAIBrain slot 5 (activate)");
    return true;
}

void MAAIBrain_update(MAAIBrain* /*brain*/) {
    MA_PENDING(0x0018bc90, "MAAIBrain::Update");
}

void MAAIBrain_setEnabled(MAAIBrain* /*brain*/, bool /*enabled*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x84 (enabled)");
}

// --- G25 -----------------------------------------------------------------------------------------

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*modifier*/) {
    MA_PENDING(0x0015d530, "MAModSubObjectState +0xe0 (flags)");
    return 0;
}

// --- G33 -----------------------------------------------------------------------------------------

bool Profile_vibrationP1() {
    MA_PENDING(0x0038637d, "profile Vibration byte (player 1)");
    return false;
}

bool Profile_vibrationP2() {
    MA_PENDING(0x00384b0d, "profile Vibration byte (player 2)");
    return false;
}

// --- G21 -----------------------------------------------------------------------------------------

bool MAPowerUp_canPickUp(MoeEntity* /*powerUp*/, MoeEntity* /*mech*/) {
    MA_PENDING(0x000cedf0, "MAPowerUp (can the mech take it)");
    return false;
}

void MAPowerUp_apply(MoeEntity* /*powerUp*/, MoeEntity* /*mech*/) {
    MA_PENDING(0x000cf3b0, "MAPowerUp (given to the mech)");
}

bool MAPowerUp_field1b8(const MoeEntity* /*powerUp*/) {
    MA_PENDING(0x000cfa50, "MAPowerUp +0x1b8");
    return false;
}

// --- G08 -----------------------------------------------------------------------------------------

void MAWeaponLoadout_setClassEffects(MoeEntity* /*loadout*/, std::int32_t /*fireClass*/, std::int32_t /*mode*/,
                                     std::int32_t /*b*/, float /*scale*/) {
    MA_PENDING(0x000c66a0, "MAWeaponLoadout::SetClassEffects");
}

// --- G09 -----------------------------------------------------------------------------------------

std::uint32_t MAProjectile_damage(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x218 (damage)");
    return 0;
}

bool MAProjectile_canKnockdown(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x2b4 (can knock down)");
    return false;
}

void DecalMgr_stampManaged(const Ray& /*ray*/, MoeEntity* /*surface*/, void* /*material*/, float /*radius*/,
                           float /*heading*/) {
    MA_PENDING(0x00182be0, "DecalMgr::StampManaged");
}

// --- G10 -----------------------------------------------------------------------------------------

bool MATank_field8a5(const MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x8a5");
    return false;
}

// --- G19 -----------------------------------------------------------------------------------------

Vec3 MADirectionalLight_direction(MoeEntity* /*light*/) {
    MA_PENDING(0x00133300, "MADirectionalLight +0xa0 (its direction)");
    return Vec3{0.0f, -1.0f, 0.0f};
}

// --- G17 -----------------------------------------------------------------------------------------

void* MATerrainInfo_get() {
    MA_PENDING(0x0013b9f0, "MATerrainInfo::Get");
    return nullptr;
}

bool MATerrainInfo_isInZone(void* /*info*/, std::int32_t /*layer*/, std::int32_t /*channel*/, float /*x*/,
                            float /*z*/) {
    MA_PENDING(0x0013baa0, "MATerrainInfo::IsInZone");
    return false;
}

std::string MATerrainInfo_zoneEffect(void* /*info*/, std::int32_t /*channel*/) {
    MA_PENDING(0x0013ba00, "MATerrainInfo (a channel's effect path)");
    return {};
}

X87 MATerrain_getHeight(const Vec3& /*position*/) {
    MA_PENDING(0x000de590, "MATerrain::GetHeight");
    return 0.0;
}

// --- G18 -----------------------------------------------------------------------------------------

void* MAEnvironment_get() {
    MA_PENDING(0x000d4ee0, "MAEnvironment::Get");
    return nullptr;
}

float MAEnvironment_field(void* /*environment*/, std::uint32_t /*offset*/) {
    MA_PENDING(0x000d6e60, "MAEnvironment (zone tables)");
    return 0.0f;
}

} // namespace ma::game::g05_pending
