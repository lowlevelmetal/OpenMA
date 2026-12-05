#include "moe/EntityLibrary.h"

#include "moe/ClassRegistry.h"

#include <algorithm>

namespace ma::moe {

std::unique_ptr<Entity> createPlainEntity(std::uint32_t classId) {
    if (!findClass(ClassFamily::Moe, classId))
        return nullptr;
    return std::make_unique<Entity>(classId);
}

EntityLibrary::EntityLibrary(EntityFactory factory) : m_factory(std::move(factory)) {
    if (!m_factory)
        m_factory = createPlainEntity;
}

EntityLibrary::~EntityLibrary() = default;

void EntityLibrary::onEntityLoaded(Entity& /*entity*/, const PropertyBag& /*bag*/) {}

// MA 0x0006c790 MoeEntityLibrary::CreateEntity.
Entity* EntityLibrary::createEntity(std::uint32_t classId, bool* unknown) {
    if (unknown)
        *unknown = false;
    const std::uint32_t id = remapClassId(classId);
    std::unique_ptr<Entity> e = m_factory(id);
    if (!e) {
        // An unregistered id: MoeEntity's class info creates the entity.
        e = std::make_unique<Entity>(kMoeEntityClassId);
        if (unknown)
            *unknown = true;
    }
    e->m_library = this;
    e->m_creationTime = m_creationTime;
    e->m_serial = m_nextSerial++;
    Entity* raw = e.get();
    m_entities.push_back(std::move(e)); // the tail of the library list
    m_byUid[raw->m_uid].push_back(raw);
    return raw;
}

// MA 0x0006c030 MoeEntityLibrary::AllocateUID (the retail path; the editor
// flag 0x368630 that rescans for the highest UID is never set).
std::uint32_t EntityLibrary::allocateUid() {
    std::uint32_t uid = ++m_uidCounter;
    while (findByUid(uid, m_uidMapLookups) || uid == 0)
        uid = ++m_uidCounter;
    return uid;
}

Entity* EntityLibrary::findByUid(std::uint32_t uid, bool viaUidMap) const {
    if (viaUidMap) {
        const auto it = m_uidMap.find(uid);
        return it == m_uidMap.end() ? nullptr : it->second;
    }
    const auto it = m_byUid.find(uid);
    if (it == m_byUid.end())
        return nullptr;
    Entity* best = nullptr;
    for (Entity* e : it->second)
        if (!e->hasFlag(entity_flag::PendingDelete) && (!best || e->m_serial < best->m_serial))
            best = e;
    return best;
}

Entity* EntityLibrary::findByFileUid(std::uint32_t fileUid) const {
    const auto it = m_byFileUid.find(fileUid);
    return it == m_byFileUid.end() ? nullptr : it->second;
}

void EntityLibrary::unindexUid(Entity& entity) {
    const auto it = m_byUid.find(entity.m_uid);
    if (it == m_byUid.end())
        return;
    auto& list = it->second;
    // Order within a bucket does not matter: findByUid picks by serial.
    const auto pos = std::find(list.begin(), list.end(), &entity);
    if (pos != list.end()) {
        *pos = list.back();
        list.pop_back();
    }
    if (list.empty())
        m_byUid.erase(it);
}

void EntityLibrary::setUid(Entity& entity, std::uint32_t uid) {
    unindexUid(entity);
    entity.m_uid = uid;
    m_byUid[uid].push_back(&entity);
    m_uidMap.insert_or_assign(uid, &entity);
}

std::optional<EntityLibrary::LoadResult>
EntityLibrary::load(std::span<const std::byte> data, std::string* error, const EntityStreamOptions& options) {
    const auto stream = readEntityStream(data, error, options);
    if (!stream)
        return std::nullopt;
    return instantiate(*stream);
}

// MA 0x00070270 MoeEntityStream::Read, from the entity records on:
//  1. every record: CreateEntity(class id), flag Loading (the original does
//     this while it reads, and destroys them all on a read error);
//  2. every record: the bag's UID (default 0) is the file UID; a UID below
//     0x100 or one a live entity already has is replaced by AllocateUID;
//     the file-UID map gets fileUid -> entity (a later duplicate wins);
//  3. every record: LoadBaseProperties(bag, links);
//  4. root = FindByFileUID(header root UID);
//  5. every record: entity LoadProperties(bag), then the library's
//     OnEntityLoaded(entity, bag);
//  6. every record: clear Loading; the file-UID map is emptied.
EntityLibrary::LoadResult EntityLibrary::instantiate(const EntityStream& stream) {
    LoadResult result;
    std::vector<PropertyBag> bags;
    bags.reserve(stream.entities.size());
    m_byFileUid.clear();

    for (const auto& record : stream.entities) {
        bool unknown = false;
        Entity* e = createEntity(record.classId, &unknown);
        e->m_flags |= entity_flag::Loading;
        result.entities.push_back(e);
        result.unknownClass.push_back(unknown);
        bags.push_back(record.makeBag());
    }

    const std::uint32_t uidKey = PropertyBag::hashKey("UID");
    for (std::size_t i = 0; i < bags.size(); ++i) {
        Entity* e = result.entities[i];
        e->m_fileUid = bags[i].getByHash(uidKey, Variant::makeInt32(0)).asUInt32();
        std::uint32_t uid = e->m_fileUid;
        if (findByUid(uid) || uid < kReservedUids)
            uid = allocateUid();
        setUid(*e, uid);
        m_byFileUid.insert_or_assign(e->m_fileUid, e);
    }

    for (std::size_t i = 0; i < bags.size(); ++i)
        result.entities[i]->loadBaseProperties(bags[i], true);

    result.root = findByFileUid(stream.header.rootUid);

    for (std::size_t i = 0; i < bags.size(); ++i) {
        Entity* e = result.entities[i];
        e->loadProperties(bags[i]);
        onEntityLoaded(*e, bags[i]);
    }

    for (Entity* e : result.entities)
        e->m_flags &= ~entity_flag::Loading;
    m_byFileUid.clear();
    return result;
}

void EntityLibrary::destroy(Entity* entity) {
    if (!entity)
        return;
    unindexUid(*entity);
    if (const auto it = m_uidMap.find(entity->m_uid); it != m_uidMap.end() && it->second == entity)
        m_uidMap.erase(it);
    for (auto it = m_byFileUid.begin(); it != m_byFileUid.end();)
        it = it->second == entity ? m_byFileUid.erase(it) : std::next(it);
    const auto it = std::find_if(m_entities.begin(), m_entities.end(),
                                 [entity](const std::unique_ptr<Entity>& p) { return p.get() == entity; });
    if (it != m_entities.end())
        m_entities.erase(it);
}

void EntityLibrary::clear() {
    m_entities.clear();
    m_byUid.clear();
    m_byFileUid.clear();
    m_uidMap.clear();
    m_uidCounter = kFirstUidCounter;
}

} // namespace ma::moe
