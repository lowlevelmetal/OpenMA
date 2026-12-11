#pragma once

// MAPlayer's members as the World, the Game and the entity code reach them
// on a player they hold as a MoeEntity (unit G03; the World's and the
// Game's PlayerList::GetPlayer answers, a corporal's parent). Each helper is
// the class's own member.
//
// OpenMA: the original reads them unchecked, knowing the class; an entity
// that is not an MAPlayer, or none, answers a neutral value and takes no
// write (as game/world/EntityAccess.h does for the corporals).

#include "core/Vector.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerStats.h"

#include <cstdint>
#include <string>

namespace ma::game::player_access {

// MA 0x000d2880 MAPlayer::GetVehicle
inline engine::MoeEntity* vehicle(engine::MoeEntity* p) {
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->vehicle() : nullptr;
}
// MA 0x000d2390 MAPlayer::GetPort
inline std::int32_t port(engine::MoeEntity* p) {
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->port() : 0;
}
// MA 0x000d24e0 (named MAPlayer::DestroyCameraController)
inline void destroyHUD(engine::MoeEntity* p) {
    if (MAPlayer* m = asMAPlayer(p))
        m->destroyHUD();
}
// +0x90: MAEntity's nation.
inline std::int32_t nation(const engine::MoeEntity* p) {
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->nation() : 0;
}
// MA 0x000d25d0 (OpenMA: Name): +0xc8, the name a network game gives.
inline std::u16string name(const engine::MoeEntity* p) {
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->name() : std::u16string();
}
inline std::int32_t index(const engine::MoeEntity* p) { // +0xa8
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->index() : MAPlayer::kMaxPlayers;
}
// MA 0x000d2700 MAPlayer::GetLocalIndex (the original passes +0xa8, which
// it ignores)
inline std::int32_t localIndex(const engine::MoeEntity* p) {
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->localIndex() : 0;
}
inline std::uint32_t cameraUid(engine::MoeEntity* p) { // +0xac
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->cameraUid() : 0;
}
inline bool isLocal(engine::MoeEntity* p) { // +0xc2
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr && m->isLocal();
}
inline std::uint32_t skinIndex(const engine::MoeEntity* p) { // +0xd8
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->skinIndex() : 0;
}
inline bool canBeIt(engine::MoeEntity* p) { // +0xc3
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr && m->canBeIt();
}
inline std::int32_t lives(engine::MoeEntity* p) { // +0xd0
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->lives() : 0;
}
inline void setLives(engine::MoeEntity* p, std::int32_t lives) {
    if (MAPlayer* m = asMAPlayer(p))
        m->setLives(lives);
}
inline std::int32_t teamSpawnIndex(engine::MoeEntity* p) { // +0xd4
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->teamSpawnIndex() : 0;
}
inline void setDeathPosition(engine::MoeEntity* p, const Vec3& position) { // +0xdc
    if (MAPlayer* m = asMAPlayer(p))
        m->setDeathPosition(position);
}
inline float respawnTime(const engine::MoeEntity* p) { // +0xe8
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->respawnTime() : 0.0f;
}
inline void setRespawnTime(engine::MoeEntity* p, float time) { // +0xe8
    if (MAPlayer* m = asMAPlayer(p))
        m->setRespawnTime(time);
}
inline MAPlayerHUD* hud(engine::MoeEntity* p) { // +0xf4
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->hud() : nullptr;
}
inline std::uint32_t loadoutTemplate(engine::MoeEntity* p) { // +0x194
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr ? m->loadoutTemplate() : 0;
}
// +0xec slot 0 (MA 0x00102f70): statistic `stat`; 0 without statistics.
inline std::int32_t stat(engine::MoeEntity* p, std::int32_t stat) {
    const MAPlayer* m = asMAPlayer(p);
    return m != nullptr && m->stats() != nullptr ? m->stats()->get(stat) : 0;
}
// MA 0x000e5850 MAPlayer::AddStat (inlined by its callers in places)
inline void addStat(engine::MoeEntity* p, std::int32_t stat, std::int32_t amount) {
    MAPlayer* m = asMAPlayer(p);
    if (m != nullptr && m->stats() != nullptr)
        m->addStat(stat, amount);
}
// MA 0x000d2460 MAPlayer::OnWeaponGroupSelected
inline void onWeaponGroupSelected(engine::MoeEntity* p, std::int32_t group, std::uint32_t info) {
    if (MAPlayer* m = asMAPlayer(p))
        m->onWeaponGroupSelected(group, info);
}

} // namespace ma::game::player_access
