#include "engine/moe/MoeEntityLibrary.h"

#include "core/Log.h"
#include "core/StringUtil.h"
#include "core/Timer.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntitySet.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace ma::engine {
namespace {

MoeEntityLibrary* g_lastConstructed = nullptr;    // 0x368624
bool g_editorMode = false;                        // 0x368630
bool g_loadFirstEntityOnly = false;               // 0x36876c
bool g_profileActivation = false;                 // 0x36876d
std::vector<std::string>* g_messageLog = nullptr; // 0x368634 (never set in retail)

// FindFirstOfClass's and CloneTree's result (0x36861c) and the class-name
// count (0x36862c): statics in the original, kept as such.
MoeEntity* g_found = nullptr;
int g_count = 0;

// ActivateEntityCB's statistics: entities visited (0x368640), templates
// applied (0x368644), the stopwatch (0x368670, constructed on first use) and
// the seconds spent applying templates (0x368658), activating (0x368650) and
// in SetExecuteEnabled (0x368648).
std::uint32_t g_activationsVisited = 0;
std::uint32_t g_activationTemplates = 0;
double g_activationTemplateSeconds = 0.0;
double g_activationActivateSeconds = 0.0;
double g_activationEnableSeconds = 0.0;

// MA 0x000241c0 mgTimer::mgTimer(false) on first use (the guard 0x3686a0),
// counting in the stopwatches' counter like the static ones (B01).
Stopwatch& activationStopwatch() {
    static Stopwatch stopwatch(false, statics::stopwatchTicks());
    return stopwatch;
}

} // namespace

// MA 0x0006cd70 MoeEntityLibrary::MoeEntityLibrary. The three hash maps get
// 100 buckets in the original (MA 0x0006cb50); the port's maps size
// themselves.
MoeEntityLibrary::MoeEntityLibrary() {
    g_lastConstructed = this;
}

// MA 0x0006ce40 MoeEntityLibrary::~MoeEntityLibrary
MoeEntityLibrary::~MoeEntityLibrary() {
    if (m_root) {
        traversePostOrder(*m_root, [](MoeEntity& e) { return destroyEntityCB(e, nullptr); });
        m_root = nullptr;
        m_uidCounter = kFirstUidCounter;
    }
    m_pendingDeletes.clear();
    // OpenMA: entities outside the root's tree (the original leaks them) are
    // freed with the library.
    for (MoeEntity* e = m_head; e;) {
        MoeEntity* next = e->next();
        delete e;
        e = next;
    }
    m_head = nullptr;
    m_tail = nullptr;
    if (g_lastConstructed == this)
        g_lastConstructed = nullptr;
}

// MA 0x0006d360 (unnamed)
bool MoeEntityLibrary::logMessage(const char* text, bool record) {
    if (record && g_messageLog)
        g_messageLog->emplace_back(text ? text : "");
    return false;
}

// MA 0x0006bd50
bool MoeEntityLibrary::slot1(std::uint32_t, std::uint32_t, std::uint32_t) {
    return false;
}

// MA 0x0006bd60
bool MoeEntityLibrary::slot2(std::uint32_t, std::uint32_t) {
    return false;
}

// MA 0x00011b30
void MoeEntityLibrary::slot4(std::uint32_t) {}

// MA 0x0006c170 MoeEntityLibrary::OnEntityRemoved
void MoeEntityLibrary::onEntityRemoved(MoeEntity* entity) {
    if (!entity || !g_editorMode)
        return;
    for (const std::uint32_t setUid : entity->setMemberships()) {
        if (MoeEntity* set = findInUidMap(setUid)) {
            if (MoeEntitySet* s = MoeEntitySet::fromEntity(set))
                s->removeMember(entity);
        }
    }
    entity->setMemberships().clear();
    // IsKindOf(MoeEntitySet), the class id global 0x368788.
    if (MoeEntitySet* set = MoeEntitySet::fromEntity(entity)) {
        for (const std::uint32_t memberUid : set->members()) {
            if (MoeEntity* member = findInUidMap(memberUid))
                member->removeSetMembership(entity, false);
        }
        set->members().clear();
    }
}

// MA 0x00011b40 (no-op)
void MoeEntityLibrary::onEntityLoaded(MoeEntity& /*entity*/, const moe::PropertyBag& /*bag*/) {}

// MA 0x00011990
std::uint32_t MoeEntityLibrary::remapClassId(std::uint32_t classId) {
    return classId;
}

bool MoeEntityLibrary::secondary0(std::uint32_t) {
    return false;
}

bool MoeEntityLibrary::secondary1(std::uint32_t) {
    return false;
}

bool MoeEntityLibrary::secondary2() {
    return false;
}

bool MoeEntityLibrary::secondary3(std::uint32_t, std::uint32_t) {
    return false;
}

// The list's tail: CreateEntity, InstantiateByUID and CloneEntity append.
void MoeEntityLibrary::appendToList(MoeEntity* entity) {
    if (!m_head) {
        m_head = entity;
        m_tail = entity;
        return;
    }
    m_tail->setNext(entity);
    entity->setPrev(m_tail);
    m_tail = entity;
}

// The class map lookup (MA 0x0006c640 MoeClassMap::FindOrInsert on the map
// 0x36863c) and the class's create function, MoeEntity's info (0x346580)
// standing in for an id the map lacks.
MoeEntity* MoeEntityLibrary::spawn(std::uint32_t classId, bool* unknown) {
    std::unique_ptr<MoeEntity> entity;
    if (const MoeFactory factory = registry().moeFactory(classId)) {
        entity = factory();
    } else {
        const bool registered = moe::findClass(moe::ClassFamily::Moe, classId) != nullptr;
        if (!registered && unknown)
            *unknown = true;
        entity = MoeEntity::create();
        if (registered && classId != entity->classInfo()->id)
            entity->setStandInFor(classId); // OpenMA: the class is not ported yet
    }
    MoeEntity* e = entity.release(); // the library owns it from here (deleted by DestroyEntityCB)
    e->setLibrary(this);
    e->setCreationTime(gameTimer().gameTimeMs()); // 0x364608
    appendToList(e);
    return e;
}

// MA 0x0006c790 MoeEntityLibrary::CreateEntity
MoeEntity* MoeEntityLibrary::createEntity(std::uint32_t classId, bool* unknown) {
    if (unknown)
        *unknown = false;
    return spawn(remapClassId(classId), unknown);
}

// MA 0x0006c870 MoeEntityLibrary::InstantiateByUID
MoeEntity* MoeEntityLibrary::instantiateByUid(std::uint32_t templateUid, bool activate) {
    if (!m_templateLibrary)
        return nullptr;
    const MoeEntity* tpl = m_templateLibrary->findInUidMap(templateUid);
    if (!tpl)
        return nullptr;
    // OpenMA: a template standing in for a class not ported yet instantiates
    // as the same stand-in.
    const std::uint32_t tplClass = tpl->standInFor() ? tpl->standInFor() : tpl->classInfo()->id;
    MoeEntity* e = spawn(remapClassId(tplClass), nullptr);
    e->setTemplateId(templateUid);
    e->setUid(allocateUid());
    m_uidMap[e->uid()] = e;
    applyTemplate(*e);
    if (activate && e->activate())
        e->setExecuteEnabled(true);
    return e;
}

// MA 0x0006c950 MoeEntityLibrary::CloneEntity
MoeEntity* MoeEntityLibrary::cloneEntity(const MoeEntity& src, MoeEntityLibrary* library) {
    MoeEntityLibrary* lib = library ? library : this;
    const std::uint32_t srcClass =
        src.standInFor() ? src.standInFor() : src.classInfo()->id; // OpenMA: as above
    MoeEntity* e = lib->spawn(lib->remapClassId(srcClass), nullptr);
    e->copyFrom(src, false);
    e->setUid(lib->allocateUid());
    m_uidMap[e->uid()] = e; // this library's map, as the original
    return e;
}

// MA 0x0006ca00 MoeEntityLibrary::CloneTreeRec(library, src, parent): the
// clone, appended below `parent`, then src's children below the clone.
namespace {
void cloneTreeRec(MoeEntityLibrary& self, MoeEntityLibrary* library, const MoeEntity& src,
                  MoeEntity* parent) {
    MoeEntity* e = self.cloneEntity(src, library);
    if (!g_found)
        g_found = e;
    if (parent)
        e->attachTo(parent, true);
    for (MoeEntity* c = src.child(); c; c = c->sibling())
        cloneTreeRec(self, library, *c, e);
}
} // namespace

// MA 0x0006cd10 MoeEntityLibrary::CloneTree
MoeEntity* MoeEntityLibrary::cloneTree(const MoeEntity& src, MoeEntityLibrary* library) {
    MoeEntityLibrary* lib = library ? library : this;
    g_found = nullptr;
    MoeEntity* top = cloneEntity(src, lib);
    if (!g_found)
        g_found = top;
    for (MoeEntity* c = src.child(); c; c = c->sibling())
        cloneTreeRec(*this, lib, *c, top);
    return g_found;
}

// MA 0x0006c030 MoeEntityLibrary::AllocateUID
std::uint32_t MoeEntityLibrary::allocateUid() {
    const auto liveInList = [this](std::uint32_t uid) {
        for (MoeEntity* e = m_head; e; e = e->next()) {
            if (!e->hasFlag(moe_flag::Preserved) && e->uid() == uid)
                return true;
        }
        return false;
    };
    if (g_editorMode) {
        // The counter restarts from the highest UID of the list; the first
        // candidate is that UID itself.
        std::uint32_t highest = 0;
        for (MoeEntity* e = m_head; e; e = e->next())
            highest = std::max(highest, e->uid());
        m_uidCounter = highest;
        for (;;) {
            const std::uint32_t uid = m_uidCounter;
            if (!liveInList(uid) && uid != 0)
                break;
            m_uidCounter = uid + 1;
        }
        return m_uidCounter;
    }
    std::uint32_t uid = ++m_uidCounter;
    for (;;) {
        const bool used = m_uidMapLookups ? findInUidMap(uid) != nullptr : liveInList(uid);
        if (!used && uid != 0)
            return uid;
        uid = ++m_uidCounter;
    }
}

// MA 0x0006bfd0 (unnamed)
std::uint32_t MoeEntityLibrary::allocateKey() {
    std::uint32_t key = ++m_keyCounter;
    for (;;) {
        if (!findByKey(key) && key != 0)
            return key;
        key = ++m_keyCounter;
    }
}

// MA 0x0006bf50 MoeEntityLibrary::FindByUID
MoeEntity* MoeEntityLibrary::findByUid(std::uint32_t uid, bool viaUidMap) const {
    if (viaUidMap)
        return findInUidMap(uid);
    for (MoeEntity* e = m_head; e; e = e->next()) {
        if (!e->hasFlag(moe_flag::Preserved) && e->uid() == uid)
            return e;
    }
    return nullptr;
}

// MA 0x0006bf10 MoeEntityLibrary::FindInUIDMap
MoeEntity* MoeEntityLibrary::findInUidMap(std::uint32_t uid) const {
    const auto it = m_uidMap.find(uid);
    return it == m_uidMap.end() ? nullptr : it->second;
}

// MA 0x0006bf90 MoeEntityLibrary::FindByFileUID
MoeEntity* MoeEntityLibrary::findByFileUid(std::uint32_t fileUid) const {
    const auto it = m_fileUidMap.find(fileUid);
    return it == m_fileUidMap.end() ? nullptr : it->second;
}

// MA 0x0006bed0 (named MoeEntityLibrary::FindInMap54)
MoeEntity* MoeEntityLibrary::findByKey(std::uint32_t key) const {
    const auto it = m_keyMap.find(key);
    return it == m_keyMap.end() ? nullptr : it->second;
}

// MA 0x0006c280 (unnamed)
MoeEntity* MoeEntityLibrary::findTemplate(std::uint32_t uid) const {
    if (!m_templateLibrary)
        return nullptr;
    return m_templateLibrary->findInUidMap(uid);
}

// MA 0x0006bdc0 MoeEntityLibrary::FindFirstOfClass, with the callback MA
// 0x0006bd20 (unnamed): an exact class match is kept and stops the walk.
MoeEntity* MoeEntityLibrary::findFirstOfClass(MoeEntity& root, std::uint32_t classId) {
    g_found = nullptr;
    traversePostOrder(root, [classId](MoeEntity& e) {
        if (e.classInfo()->id == classId) {
            g_found = &e;
            return false;
        }
        return true;
    });
    return g_found;
}

// MA 0x0006cca0 (named MoeEntityLibrary::FindFirstOfClassName), with the
// callback MA 0x0006bc60 (unnamed): _stricmp of the class names. The name's
// hash (MA 0x0006f450 MoeHash::HashName) must be a registered class.
int MoeEntityLibrary::countOfClassName(std::string_view name) {
    const std::uint32_t id = moe::PropertyBag::hashKey(name);
    if (!moe::findClass(moe::ClassFamily::Moe, id) || !m_root)
        return 0;
    g_count = 0;
    const std::string wanted(name);
    traversePostOrder(*m_root, [&wanted](MoeEntity& e) {
        if (str::iequals(e.classInfo()->name, wanted))
            ++g_count;
        return true;
    });
    return g_count;
}

// MA 0x0006c750 (named MoeEntityLibrary::RegisterFileUID)
void MoeEntityLibrary::registerUid(MoeEntity& entity) {
    m_uidMap[entity.uid()] = &entity;
}

// MA 0x0006c6b0 (named MoeEntityLibrary::RegisterByKey38)
void MoeEntityLibrary::registerByKey(MoeEntity* entity) {
    if (!entity)
        return;
    if (!findByKey(entity->key()))
        m_keyMap[entity->key()] = entity;
}

// MA 0x0006c120 MoeEntityLibrary::ApplyTemplate
bool MoeEntityLibrary::applyTemplate(MoeEntity& entity) {
    if (!m_templateLibrary)
        return false;
    const std::uint32_t templateId = entity.templateId(); // MA 0x0006d530
    if (templateId == 0)
        return false;
    const MoeEntity* tpl = m_templateLibrary->findInUidMap(templateId);
    if (!tpl)
        return false;
    entity.copyFrom(*tpl, true);
    return true;
}

// MA 0x0006bbf0 MoeEntityLibrary::Load: a reader object for this library
// (MA 0x00070130, the "Moe\Chunker" heap and room for 3000 records; MA
// 0x0006f7a0 frees it), then MA 0x00070ad0 / 0x00070a00 LoadFile: StreamIO
// (MA 0x00024240) opened with flags 9 (0x89 with the content cache); the
// reader reads it (its read callback MA 0x0002a080 is StreamIO::Read), then
// the stream is closed. The reader's record vector and property bags (MA
// 0x0006f4e0, 0x0006f550, 0x0006f5c0, 0x0006f820, 0x0006f9c0, 0x0006fa60,
// 0x0006fbf0, 0x0006fce0, 0x0006fd30, 0x0006fde0, 0x0006fe90, 0x0006ff40,
// 0x000700a0, 0x00071870, 0x000718c0 and their unwinding fragments
// 0x0006fa3f, 0x0006fb30, 0x0006ff1f) are moe::EntityStream's std::vector and
// moe::PropertyBag.
MoeEntity* MoeEntityLibrary::load(vfs::FileManager* files, std::string_view path, bool contentCache) {
    vfs::StreamIO stream;
    const std::uint32_t flags = contentCache ? 0x89u : 0x09u;
    if (!stream.open(files, path, flags))
        return nullptr;
    std::vector<std::byte> data(stream.size());
    if (!data.empty() && stream.read(data) != data.size())
        data.clear(); // a short read fails the stream's checks below, as the original's reader fails
    stream.close();

    moe::EntityStreamOptions options;
    options.firstEntityOnly = g_loadFirstEntityOnly;
    std::string error;
    const auto parsed = moe::readEntityStream(data, &error, options);
    if (!parsed) {
        // The reader's error exit clears the flag (and destroys the entities
        // it created; the port reads the whole stream before creating any).
        g_loadFirstEntityOnly = false;
        log::warn("moe: {}: {}", path, error);
        return nullptr;
    }
    // The flag is honoured, and cleared, once the first entity has been read.
    if (g_loadFirstEntityOnly && parsed->header.entityCount > 0)
        g_loadFirstEntityOnly = false;
    return instantiate(*parsed);
}

// MA 0x00070270 MoeEntityStream::Read, from the entity records on (the moe
// module ports the same steps for its own stand-in entities in
// moe::EntityLibrary::instantiate):
//  0. the file-UID map is emptied;
//  1. each record: CreateEntity(class id), flag 0x2; the record's bag
//     (for an unregistered class the original also reads the bag's UID and
//     Description and discards them);
//  2. each record: +0x5c = the bag's UID (int32 0 by default); a UID below
//     0x100 or one an entity of the list already has (FindByUID through the
//     list) is replaced by AllocateUID; SetUID; the file-UID map gets
//     fileUid -> entity, the UID map uid -> entity;
//  3. each record: LoadBaseProperties(bag, true);
//  4. the root: FindByFileUID(header root UID);
//  5. each record: LoadProperties(bag) (+0x20 slot 1), then the library's
//     OnEntityLoaded(entity, bag) (slot 6);
//  6. each record: flag 0x2 cleared; the file-UID map emptied.
MoeEntity* MoeEntityLibrary::instantiate(const moe::EntityStream& stream) {
    m_fileUidMap.clear();
    std::vector<MoeEntity*> entities;
    std::vector<moe::PropertyBag> bags;
    entities.reserve(stream.entities.size());
    bags.reserve(stream.entities.size());
    for (const auto& record : stream.entities) {
        bool unknown = false;
        MoeEntity* e = createEntity(record.classId, &unknown);
        e->setFlags(e->flags() | moe_flag::Loading);
        entities.push_back(e);
        bags.push_back(record.makeBag());
    }

    const std::uint32_t uidKey = moe::PropertyBag::hashKey("UID");
    for (std::size_t i = 0; i < entities.size(); ++i) {
        MoeEntity* e = entities[i];
        e->setFileUid(bags[i].getByHash(uidKey, moe::Variant::makeInt32(0)).asUInt32());
        std::uint32_t uid = e->fileUid();
        if (findByUid(uid, false) || uid < kFirstUidCounter)
            uid = allocateUid();
        e->setUid(uid);
        m_fileUidMap[e->fileUid()] = e;
        registerUid(*e);
    }

    for (std::size_t i = 0; i < entities.size(); ++i)
        entities[i]->loadBaseProperties(bags[i], true);

    MoeEntity* root = findByFileUid(stream.header.rootUid);

    for (std::size_t i = 0; i < entities.size(); ++i) {
        MoeEntity* e = entities[i];
        e->loadProperties(bags[i]);
        onEntityLoaded(*e, bags[i]);
    }

    for (MoeEntity* e : entities)
        e->setFlags(e->flags() & ~moe_flag::Loading);
    m_fileUidMap.clear();
    return root;
}

// MA 0x0006be30 (unnamed), with the callback MA 0x0006bdb0 (unnamed).
void MoeEntityLibrary::preActivateTree(MoeEntity& root) {
    traversePreOrder(root, [](MoeEntity& e) { return e.preActivate(); });
}

// MA 0x0006c600 MoeEntityLibrary::QueueDelete
void MoeEntityLibrary::queueDelete(const MoeEntity& entity) {
    m_pendingDeletes.push_back(entity.uid());
}

// MA 0x0006be50 MoeEntityLibrary::UnqueueDelete
void MoeEntityLibrary::unqueueDelete(const MoeEntity& entity) {
    const auto it = std::ranges::find(m_pendingDeletes, entity.uid());
    if (it != m_pendingDeletes.end())
        m_pendingDeletes.erase(it);
}

// MA 0x0006ca60 MoeEntityLibrary::FlushPendingDeletes. The count is read
// again after each entry: UIDs queued while deleting are flushed too.
void MoeEntityLibrary::flushPendingDeletes() {
    if (m_pendingDeletes.empty())
        return;
    for (std::size_t i = 0; i < m_pendingDeletes.size(); ++i) {
        MoeEntity* e = findInUidMap(m_pendingDeletes[i]);
        if (!e)
            continue;
        traversePostOrder(*e, [e](MoeEntity& d) { return destroyEntityCB(d, e); });
        destroyEntityCB(*e, nullptr);
    }
    m_pendingDeletes.clear();
}

// MA 0x0006c840 MoeEntityLibrary::DestroyEntityTree
void MoeEntityLibrary::destroyEntityTree(MoeEntity& entity) {
    MoeEntity* e = &entity;
    traversePostOrder(*e, [e](MoeEntity& d) { return destroyEntityCB(d, e); });
    destroyEntityCB(*e, nullptr);
}

// MA 0x0006c820 (unnamed)
void MoeEntityLibrary::destroyEntity(MoeEntity& entity) {
    destroyEntityCB(entity, nullptr);
}

// MA 0x0006c6f0 MoeEntityLibrary::DestroyEntityCB
bool MoeEntityLibrary::destroyEntityCB(MoeEntity& entity, const MoeEntity* skip) {
    if (&entity == skip)
        return true;
    MoeEntityLibrary* lib = entity.library();
    lib->onEntityRemoved(&entity);
    entity.onRemove();
    entity.setFlags(entity.flags() & ~moe_flag::Destroying);
    entity.detach();
    lib->eraseKey(&entity);
    lib->eraseUid(entity);
    lib->unlinkFromList(entity);
    delete &entity; // slot 1 with 1
    return true;
}

// MA 0x0006cc30 MoeEntityLibrary::Clear
void MoeEntityLibrary::clear(bool keepRoot) {
    if (!m_root)
        return;
    MoeEntity* skip = keepRoot ? m_root : nullptr;
    traversePostOrder(*m_root, [skip](MoeEntity& e) { return destroyEntityCB(e, skip); });
    if (!keepRoot)
        m_root = nullptr;
    m_uidCounter = kFirstUidCounter;
}

// MA 0x0006c540 (unnamed)
void MoeEntityLibrary::eraseKey(const MoeEntity* entity) {
    if (!entity)
        return;
    m_keyMap.erase(entity->key());
}

// MA 0x0006c5a0 (unnamed)
void MoeEntityLibrary::eraseUid(const MoeEntity& entity) {
    m_uidMap.erase(entity.uid());
}

// MA 0x0006bc90 (unnamed)
void MoeEntityLibrary::unlinkFromList(MoeEntity& entity) {
    if (m_head == &entity) {
        if (m_tail == &entity) {
            m_tail = nullptr;
            m_head = nullptr;
        } else {
            m_head = entity.next();
            m_head->setPrev(nullptr);
        }
    } else if (m_tail == &entity) {
        m_tail = entity.prev();
        m_tail->setNext(nullptr);
    } else {
        entity.prev()->setNext(entity.next());
        entity.next()->setPrev(entity.prev());
    }
    entity.setNext(nullptr);
    entity.setPrev(nullptr);
}

// MA 0x0006d9b0 MoeEntityLibrary::ActivateEntityCB. The stopwatch's lap
// readings after Activate are taken whether or not profiling is on (a
// stopped stopwatch reads 0).
bool MoeEntityLibrary::activateEntityCB(MoeEntity& entity) {
    Stopwatch& stopwatch = activationStopwatch();
    if (g_profileActivation)
        stopwatch.start(true);
    entity.library()->applyTemplate(entity);
    ++g_activationTemplates;
    if (g_profileActivation)
        g_activationTemplateSeconds = stopwatch.lapSeconds() + g_activationTemplateSeconds;
    if (entity.activate()) {
        g_activationActivateSeconds = stopwatch.lapSeconds() + g_activationActivateSeconds;
        entity.setExecuteEnabled(true);
        g_activationEnableSeconds = stopwatch.lapSeconds() + g_activationEnableSeconds;
    } else {
        g_activationActivateSeconds = stopwatch.lapSeconds() + g_activationActivateSeconds;
    }
    ++g_activationsVisited;
    return true;
}

MoeEntityLibrary* MoeEntityLibrary::lastConstructed() {
    return g_lastConstructed;
}

bool MoeEntityLibrary::editorMode() {
    return g_editorMode;
}

void MoeEntityLibrary::setEditorMode(bool on) {
    g_editorMode = on;
}

bool MoeEntityLibrary::loadFirstEntityOnly() {
    return g_loadFirstEntityOnly;
}

void MoeEntityLibrary::setLoadFirstEntityOnly(bool on) {
    g_loadFirstEntityOnly = on;
}

void MoeEntityLibrary::setProfileActivation(bool on) {
    g_profileActivation = on;
}

std::uint32_t MoeEntityLibrary::activationsVisited() {
    return g_activationsVisited;
}

std::uint32_t MoeEntityLibrary::activationTemplatesApplied() {
    return g_activationTemplates;
}

} // namespace ma::engine
