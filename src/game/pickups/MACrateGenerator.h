#pragma once

// MACrateGenerator, "Powerup respawner (Multiplayer only)" (MoeClassInfo
// 0x0034d87c, 0xb0 bytes, primary vtable 0x0030fd90 with 26 slots, receiver
// 0x0030fd7c at +0x24, property interface 0x0030fd84 at +0x20; unit G21,
// local/re/maps/mech.md 8): on the host of a network game, when no power-up
// lies within 15 of it for RespawnTime seconds, its next MAPowerupDrop
// child (in turn) drops one power-up at its position.
//
// Slots it keeps from MADummyObj: 2 MA 0x00179cc0 (a forward to MAEntity's
// Validate, ported in game/entity/MAEntity.cpp), 3 MA 0x00131af0 ("true"),
// 10 MA 0x0017b690 (nothing), 11 MA 0x001433e0 ("true"), 24 and 25, the
// receiver's slot 0 MA 0x00131b00 (MoeEntity's HandleMessage). Slots 16-18
// (MA 0x00179cf0, 0x00179e20, 0x00179e70) are the editor's.

#include "game/entity/MADummyObj.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAPowerupDrop;

class MACrateGenerator : public MADummyObj {
public:
    // The distance within which a power-up blocks the respawn (MA
    // 0x00306770).
    static constexpr float kBlockRadius = 15.0f;

    // MA 0x00179d90 MACrateGenerator::MACrateGenerator: MADummyObj's; respawn
    // time 120 s; +0x80 cleared; MoeEntity's flag 0x80 cleared, 0x508 set.
    MACrateGenerator();
    // MA 0x0017a0d0 MACrateGenerator::Create (0xb0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00179de0 MACrateGenerator::ScalarDeletingDtor, MA
    // 0x00179ca0 (the destructor: the vtables reset, then MADummyObj's MA
    // 0x0017c130).
    ~MACrateGenerator() override;
    // slot 4 (+0x10) MA 0x00179ce0: "Powerup respawner (Multiplayer only)".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00179fb0 MACrateGenerator::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00179e00 (named maybe_MACrateGenerator::Activate):
    // MAEntity's (MA 0x00122280), then the last respawn time is now.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00179d50 MACrateGenerator::CopyFrom: the respawn
    // time unless keepIdentity, then MADummyObj's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 19 (+0x4c) MA 0x0017a070 (unnamed; OpenMA:
    // MACrateGenerator::DrawHelper): an orange arrow pointing down (length
    // 10, size 1) at the position.
    void drawHelper() override;
    // slot 20 (+0x50) MA 0x00179c90 MACrateGenerator::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x0030fd84) -----------------------
    // slot 0 MA 0x0017a180 MACrateGenerator::SaveProperties: RespawnTime
    // (float), then MADummyObj's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0017a260 MACrateGenerator::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00179eb0 (unnamed; OpenMA: MACrateGenerator::NextDrop): the child
    // after the last one used (the first child when there is none, or it is
    // gone or the last); its UID is remembered. Null without children.
    engine::MoeEntity* nextDrop();
    // MA 0x00179f00 (unnamed; OpenMA: MACrateGenerator::PowerupNearby):
    // whether a child of the level's terrain entity that is exactly an
    // MAPowerUp lies within 15 (FastLength3) of the position.
    bool powerupNearby() const;

    float respawnTime() const { return m_respawnTime; }
    float lastRespawn() const { return m_lastRespawn; }
    std::uint32_t lastDropUid() const { return m_lastDropUid; }

protected:
    float m_respawnTime = 120.0f;    // +0xa4 RespawnTime (seconds)
    float m_lastRespawn = 0.0f;      // +0xa8 (game time)
    std::uint32_t m_lastDropUid = 0; // +0xac
};

} // namespace ma::game
