#pragma once

// The entity library (the original's MoeEntityLibrary): owns entities, hands
// out UIDs and loads entity streams. Entity classes are supplied by a
// factory, so the game's classes plug in as they are ported.

#include "moe/Entity.h"
#include "moe/EntityStream.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace ma::moe {

// Creates the entity of a MoeClassInfo id, or returns null for an id it does
// not know. The library then creates a plain MoeEntity and reports the class
// as unknown, which is what the original does for an unregistered id.
using EntityFactory = std::function<std::unique_ptr<Entity>(std::uint32_t classId)>;

// A plain Entity for every registered MoeClassInfo id, null for others: what
// the library uses without a factory, enough to load any stream.
std::unique_ptr<Entity> createPlainEntity(std::uint32_t classId);

class EntityLibrary {
public:
    // MA 0x0006cd70 (the library constructor): next UID 0x100.
    static constexpr std::uint32_t kFirstUidCounter = 0x100;
    // MA 0x00070270: stream UIDs below this are always reallocated.
    static constexpr std::uint32_t kReservedUids = 0x100;

    explicit EntityLibrary(EntityFactory factory = {});
    virtual ~EntityLibrary();
    EntityLibrary(const EntityLibrary&) = delete;
    EntityLibrary& operator=(const EntityLibrary&) = delete;

    // MA 0x0006c790 MoeEntityLibrary::CreateEntity: remaps the id
    // (remapClassId), creates the class or, when unknown, a plain MoeEntity
    // (and sets *unknown), stamps the owner and the creation time, and
    // appends the entity to the library list.
    Entity* createEntity(std::uint32_t classId, bool* unknown = nullptr);

    // MA 0x0006c030 MoeEntityLibrary::AllocateUID: the counter is
    // pre-incremented until it is not 0 and names no entity: no live entity
    // in list order, or, while uidMapLookups() is set, no entry of the UID
    // map (which also holds entities pending deletion).
    std::uint32_t allocateUid();

    // MA 0x0006bf50 MoeEntityLibrary::FindByUID(uid, viaUidMap): without the
    // map, the first live entity (no PendingDelete flag) in list order with
    // this UID; with it, the UID map's entry, the entity last registered
    // with the UID (pending deletion or not).
    Entity* findByUid(std::uint32_t uid, bool viaUidMap = false) const;

    // Library +0x1c: which lookup AllocateUID uses. The constructor
    // (MA 0x0006cd70) clears it; MA 0x0006b970 MoeSystem::LoadRoot clears it
    // for the load and sets it afterwards.
    void setUidMapLookups(bool on) { m_uidMapLookups = on; }
    bool uidMapLookups() const { return m_uidMapLookups; }

    // MA 0x0006bf90 MoeEntityLibrary::FindByFileUID: the entity a stream UID
    // was loaded as. The map exists only while a stream loads.
    Entity* findByFileUid(std::uint32_t fileUid) const;

    // MA 0x0006d550 MoeEntity::SetUID followed by MA 0x0006c750 (named
    // MoeEntityLibrary::RegisterFileUID; it enters the entity's UID into the
    // UID map), as the stream loader calls them.
    void setUid(Entity& entity, std::uint32_t uid);

    struct LoadResult {
        Entity* root = nullptr;         // FindByFileUID(header root UID); may be null
        std::vector<Entity*> entities;  // in stream order
        std::vector<bool> unknownClass; // per entity: created as a plain MoeEntity
    };

    // MA 0x0006bbf0 MoeEntityLibrary::Load / MA 0x00070270 MoeEntityStream::Read:
    // reads the stream and instantiates it. Nothing is created when the
    // stream is malformed (the original creates and then destroys).
    std::optional<LoadResult> load(std::span<const std::byte> data, std::string* error = nullptr,
                                   const EntityStreamOptions& options = {});
    // The instantiation half, for a stream already read.
    LoadResult instantiate(const EntityStream& stream);

    // Removes and destroys one entity (OpenMA: the port's MA 0x0006bc90 list
    // unlink plus the delete); tree links pointing at it are not touched.
    void destroy(Entity* entity);
    // OpenMA: destroys every entity and resets the UID counter (the original's
    // Clear 0x6cc30 walks the root's tree; the port has no root yet).
    void clear();

    // The game time CreateEntity stamps into new entities (the original reads
    // the global 0x364608).
    void setCreationTime(std::uint32_t t) { m_creationTime = t; }
    std::uint32_t uidCounter() const { return m_uidCounter; }

    // Every entity in list (creation) order.
    const std::vector<std::unique_ptr<Entity>>& entities() const { return m_entities; }

protected:
    // Library vtable slot +0x1c, consulted by CreateEntity. The level library
    // (MA 0x00181970 MAEntityLibrary::RemapClassId) maps CSubObjectNode to
    // MoeSubObject.
    virtual std::uint32_t remapClassId(std::uint32_t classId) const { return classId; }
    // Library vtable slot +0x18, the stream reader's hook after an entity's
    // LoadProperties (MA 0x001819b0 MAEntityLibrary::OnEntityLoaded).
    virtual void onEntityLoaded(Entity& entity, const PropertyBag& bag);

private:
    void unindexUid(Entity& entity);

    EntityFactory m_factory;
    std::vector<std::unique_ptr<Entity>> m_entities;
    std::unordered_map<std::uint32_t, std::vector<Entity*>> m_byUid;
    std::unordered_map<std::uint32_t, Entity*> m_byFileUid;
    std::unordered_map<std::uint32_t, Entity*> m_uidMap; // library +0x2c
    bool m_uidMapLookups = false;                        // library +0x1c
    std::uint32_t m_uidCounter = kFirstUidCounter;
    std::uint32_t m_creationTime = 0;
    std::uint64_t m_nextSerial = 0;
};

} // namespace ma::moe
