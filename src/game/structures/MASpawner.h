#pragma once

// MASpawner, a unit factory (MoeClassInfo 0x0034c754, 0x104 bytes, primary
// vtable 0x00302cb0 with 24 slots, property interface 0x00302ca4 at +0x20,
// message receiver 0x00302c9c at +0x24; unit G20, local/re/maps/subobj.md
// 5.x "MAModSubObjectSpawn"). It sits under a corporal (a building with
// doors, a drop ship) and holds the units it makes as its children, which
// the Update pass does not visit (+0x35 cleared). Every SpawnRate seconds,
// while enabled and below MaxSpawners made and MaxActiveSpawners alive, it
// clones its next child's template (World::SpawnTemplate), copies the
// child's sets, nation, AI group, waypoint group, powerup drops and
// objective tags onto the clone, puts the clone under the terrain at the
// parent's next spawn point (an MAModSubObjectSpawn of the parent's modifier
// tree) or at the parent itself, and, when IsAnimated, opens the parent's
// doors (its respond state 1 modifiers), holds the unit until they have
// opened, waits AnimTime and closes them (respond state 2).
//
// A trigger named by TriggerEnableID keeps it disabled until it fires (a
// trigger message, 0x6a); a unit it made that is destroyed (0x66) frees its
// place and, at MaxActiveSpawners, delays the next spawn by SpawnRate.
//
// Slots kept from MAEntity: 0, 5, 6, 8, 12, 13, 15, 19, 21-23; slot 2 MA
// 0x00133f70 (MAEntity's Validate, a forward), slot 10 MA 0x00124670 (a
// no-op). Slots 16-18 (MA 0x00118de0, 0x00118fc0, 0x00119140) are the
// editor's. The receiver's slot 1 is MoeEntity's (MA 0x0006dcc0).

#include "game/entity/MAEntity.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace ma::game {

class MASpawner : public MAEntity {
public:
    // MA 0x00119610 MASpawner::MASpawner: MAEntity's; enabled, everything
    // else 0; +0x35 cleared (the children are not updated) and the group
    // flag 0x8 set.
    MASpawner();
    // MA 0x001197b0 MASpawner::Create (0x104 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00302cb0 ------------------------------------------------------------
    // slot 1 (+0x04) MA 0x00119860 MASpawner::ScalarDeletingDtor, MA
    // 0x001196e0 (the destructor: the cursors reset, the two lists, then
    // MAEntity's).
    ~MASpawner() override;
    // slot 3 (+0x0c) MA 0x00118db0 MASpawner::IsValidParent and its tail MA
    // 0x00118dc0: a parent kind of MACorporal, then MoeEntity's answer (MA
    // 0x00070d30, true).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00118f20: "Spawner".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00119fc0 MASpawner::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x001198e0 (named maybe_MASpawner::Activate):
    // MAEntity's; the UIDs of the children kind of MACorporal listed (the
    // units, cycled from the first); under a corporal with a modifier tree,
    // the UIDs of its MAModSubObjectSpawn modifiers (post-order, the spawn
    // points, cycled from the first); the next spawn at SpawnDelay (the
    // value, not a time); a trigger named by TriggerEnableID gets the spawner
    // as its target and the spawner starts disabled; with neither limit set,
    // MaxSpawners becomes 10.
    bool activate() override;
    // slot 11 (+0x2c) MA 0x0011a440 (named maybe_MASpawner::OnRemove; it is
    // the PreActivate slot): each child's template spawned once (a mech's
    // skin copied), pre-activated and destroyed, and each child's AI group,
    // waypoint group and powerup drops cloned and destroyed, so their
    // resources load with the level. True.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x00118f30 MASpawner::CopyFrom: without keepIdentity
    // MaxSpawners, SpawnRate, SpawnDelay, Heading, IsAnimated, AnimTime,
    // TriggerEnableID and MaxActiveSpawners (not IsGameCritical); then
    // MAEntity's. (The original asks IsKindOf(MASpawner), ignores the answer
    // and reads the fields whatever src is; OpenMA reads them from an
    // MASpawner only.)
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00118da0 MASpawner::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- message receiver (+0x24, vtable 0x00302c9c) -------------------------------------------
    // slot 0 MA 0x001195a0 (unnamed; OpenMA: MASpawner::OnMessage):
    // MoeEntity's; a destroyed message (0x66) with MaxActiveSpawners set and
    // reached delays the next spawn to now + SpawnRate, and the alive count
    // goes down by one either way; a trigger message (0x6a) enables a
    // disabled spawner, the first spawn SpawnDelay from now.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x00302ca4) -----------------------------------------
    // slot 0 MA 0x00119a10 MASpawner::SaveProperties: MaxSpawners (uint32),
    // SpawnRate, SpawnDelay, Heading (float), IsAnimated, IsGameCritical
    // (int32 0/1), AnimTime (float), TriggerEnableID, MaxActiveSpawners
    // (uint32); then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0011a580 MASpawner::LoadProperties: likewise, the current
    // values by default but 0 for the two flags.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual ----------------------------------------------------------------------------
    // MA 0x00119280 MASpawner::SetEnabled: off at once; on (when off) with
    // the first spawn SpawnDelay from now.
    void setEnabled(bool enabled);
    // MA 0x001192c0 MASpawner::PlaceSpawnedUnit(parent, unit): at the next
    // spawn point (its node's world position, its node's yaw in degrees plus
    // its SubObjHeading), else at the parent's body (its heading plus
    // Heading); the unit ignores collisions with the parent until they no
    // longer touch, gets flags 0x40100 and syncs its model (slot 21).
    void placeSpawnedUnit(engine::MoeEntity* parent, engine::MoeEntity* unit);
    // MA 0x00119420 MASpawner::OpenDoors(parent, unit): the parent's respond
    // state 1 modifiers counted and, when there are any, started; the unit
    // held (speed cap 0) until UpdateDoors lets it go.
    void openDoors(engine::MoeEntity* parent, engine::MoeEntity* unit);
    // MA 0x00119480 MASpawner::UpdateDoors: opening (1) until every respond
    // state 1 modifier is done, then the last unit released (speed cap 1000)
    // and AnimTime waited (0); then closing (2) until every respond state 2
    // modifier is done, then the next spawn SpawnRate from now.
    void updateDoors();
    // MA 0x00119880 MASpawner::CollectSpawnPointsCallback: the UID of an
    // entity kind of MAModSubObjectSpawn joins the spawn points. True.
    static bool collectSpawnPointsCallback(engine::MoeEntity& entity, MASpawner& spawner);

    bool enabled() const { return m_enabled; }
    std::uint32_t maxSpawners() const { return m_maxSpawners; }
    float spawnRate() const { return m_spawnRate; }
    float spawnDelay() const { return m_spawnDelay; }
    float heading() const { return m_heading; }
    bool isAnimated() const { return m_isAnimated; }
    float animTime() const { return m_animTime; }
    std::uint32_t maxActiveSpawners() const { return m_maxActiveSpawners; }
    bool isGameCritical() const { return m_isGameCritical; }
    float nextSpawnTime() const { return m_nextSpawnTime; }
    std::uint32_t spawnedCount() const { return m_spawnedCount; }
    std::uint32_t activeCount() const { return m_activeCount; }
    std::uint32_t triggerEnableId() const { return m_triggerEnableId; }
    std::uint32_t lastSpawnedUid() const { return m_lastSpawnedUid; }
    std::int32_t doorState() const { return m_doorState; }
    bool doorsBusy() const { return m_doorsBusy; }
    const std::vector<std::uint32_t>& spawnPoints() const { return m_spawnPoints; }
    const std::vector<std::uint32_t>& units() const { return m_units; }

private:
    bool m_enabled = true;                    // +0x98
    std::uint32_t m_maxSpawners = 0;          // +0x9c MaxSpawners
    float m_spawnRate = 0.0f;                 // +0xa0 SpawnRate (seconds)
    float m_spawnDelay = 0.0f;                // +0xa4 SpawnDelay (seconds)
    float m_heading = 0.0f;                   // +0xa8 Heading (degrees)
    bool m_isAnimated = false;                // +0xac IsAnimated
    float m_animTime = 0.0f;                  // +0xb0 AnimTime (seconds)
    std::uint32_t m_maxActiveSpawners = 0;    // +0xb4 MaxActiveSpawners
    bool m_isGameCritical = false;            // +0xb8 IsGameCritical
    float m_nextSpawnTime = 0.0f;             // +0xbc (game time, seconds)
    std::uint32_t m_spawnedCount = 0;         // +0xc0
    std::uint32_t m_activeCount = 0;          // +0xc4
    std::uint32_t m_triggerEnableId = 0;      // +0xc8 TriggerEnableID
    std::uint32_t m_doorUid = 0;              // +0xcc the parent whose doors move
    std::uint32_t m_lastSpawnedUid = 0;       // +0xd0
    std::int32_t m_doorCount = 0;             // +0xd4 the respond modifiers of the current state
    std::int32_t m_doorState = 0;             // +0xd8 1 opening, 0 open (waiting), 2 closing
    bool m_doorsBusy = false;                 // +0xdc
    float m_doorCloseTime = 0.0f;             // +0xe0 (game time, seconds)
    std::vector<std::uint32_t> m_spawnPoints; // +0xe4 the parent's MAModSubObjectSpawn UIDs
    // +0xf0: the next spawn point (an iterator in the original; it is set
    // only under a corporal parent, OpenMA starts it at 0).
    std::size_t m_spawnPointCursor = 0;
    std::vector<std::uint32_t> m_units; // +0xf4 the UIDs of the corporal children
    std::size_t m_unitCursor = 0;       // +0x100 the next unit
};

} // namespace ma::game
