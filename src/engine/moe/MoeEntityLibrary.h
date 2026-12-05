#pragma once

// MoeEntityLibrary (0x70 bytes, primary vtable 0x002ed668 with 8 slots, a
// secondary 0x002ed658 at +0x4; local/re/maps/objects.md 2.3, 6.3,
// gameobj.md 4.2-4.4 and 8, vtables.md 7.10): owns entities, hands out UIDs,
// loads entity streams, applies templates and destroys entities, at once or
// at the end of the frame (the pending-delete list).
//
// Entities are kept in a doubly linked list (+0x0c head, +0x10 tail, through
// MoeTreeNode +0x18/+0x1c) in creation order; the library owns them (the
// port allocates them with the C++ allocator; the original takes them from
// the "Moe\MoeEntity" pool) and deletes them when it destroys them. The maps
// are hash maps in the original whose iteration order nothing observes, so
// the port uses std::unordered_map.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::moe {
class PropertyBag;
struct EntityStream;
} // namespace ma::moe

namespace ma::vfs {
class FileManager;
} // namespace ma::vfs

namespace ma::engine {

// MA vtable 0x002ed648 (Class_2ed648, 4 _purecall slots): the interface at
// library +0x4. Its meaning is not known (no caller found); every
// implementation (MoeEntityLibrary 0x002ed658, MAEntityLibrary) answers false.
class MoeEntityLibrarySecondary {
public:
    MoeEntityLibrarySecondary(const MoeEntityLibrarySecondary&) = delete;
    MoeEntityLibrarySecondary& operator=(const MoeEntityLibrarySecondary&) = delete;

    virtual bool secondary0(std::uint32_t a) = 0;                  // slot 0
    virtual bool secondary1(std::uint32_t a) = 0;                  // slot 1
    virtual bool secondary2() = 0;                                 // slot 2
    virtual bool secondary3(std::uint32_t a, std::uint32_t b) = 0; // slot 3

protected:
    MoeEntityLibrarySecondary() = default;
    ~MoeEntityLibrarySecondary() = default;
};

class MoeEntityLibrary : public MoeEntityLibrarySecondary {
public:
    // The first UID a library hands out is one more than this (MA 0x0006cd70
    // and MoeEntityLibrary::Clear set the counter to 0x100); stream UIDs
    // below it are always reallocated (MA 0x00070270).
    static constexpr std::uint32_t kFirstUidCounter = 0x100;

    // MA 0x0006cd70 MoeEntityLibrary::MoeEntityLibrary: no root, empty list,
    // the UID and key counters 0x100, list lookups for AllocateUID (+0x1c 0),
    // no template library, the three maps with 100 buckets, an empty
    // pending-delete list; the library becomes the last constructed one
    // (0x368624).
    MoeEntityLibrary();

    // --- primary vtable 0x002ed668 ------------------------------------------
    // slot 0 (+0x00) MA 0x0006d360 (unnamed; OpenMA: LogMessage(text,
    // record)): with `record`, appends the text to the editor's message list
    // (the pointer 0x368634, which nothing in retail sets); answers false.
    // (Classified as STL by the plan's index and in no unit; ported here.)
    virtual bool logMessage(const char* text, bool record);
    // slot 1 (+0x04) MA 0x0006bd50: false; meaning not known (no caller found).
    virtual bool slot1(std::uint32_t a, std::uint32_t b, std::uint32_t c);
    // slot 2 (+0x08) MA 0x0006bd60: false; meaning not known.
    virtual bool slot2(std::uint32_t a, std::uint32_t b);
    // slot 3 (+0x0c) MA 0x0006d070 MoeEntityLibrary::ScalarDeletingDtor,
    // 0x0006ce40 MoeEntityLibrary::~MoeEntityLibrary: destroys the root's
    // tree (post-order, every entity), empties the pending deletes.
    virtual ~MoeEntityLibrary();
    // slot 4 (+0x10) MA 0x00011b30 (no-op); meaning not known.
    virtual void slot4(std::uint32_t a);
    // slot 5 (+0x14) MA 0x0006c170 MoeEntityLibrary::OnEntityRemoved(e),
    // called for every entity destroyed. Only in the editor's mode (0x368630,
    // never set in retail): the sets the entity belongs to drop it, and when
    // it is a set its members drop their record of it.
    virtual void onEntityRemoved(MoeEntity* entity);
    // slot 6 (+0x18) OnEntityLoaded(e, bag): MA 0x00011b40 (no-op), the
    // stream reader's hook after an entity's LoadProperties.
    virtual void onEntityLoaded(MoeEntity& entity, const moe::PropertyBag& bag);
    // slot 7 (+0x1c) RemapClassId(id): MA 0x00011990 (the id itself),
    // consulted by CreateEntity, InstantiateByUID and CloneEntity.
    virtual std::uint32_t remapClassId(std::uint32_t classId);

    // --- the secondary at +0x4 (vtable 0x002ed658) ---------------------------
    bool secondary0(std::uint32_t a) override;                  // MA 0x0021cca0 (false)
    bool secondary1(std::uint32_t a) override;                  // MA 0x0021cca0 (false)
    bool secondary2() override;                                 // MA 0x001a9fa0 (false)
    bool secondary3(std::uint32_t a, std::uint32_t b) override; // MA 0x0006bd60 (false)

    // --- fields ------------------------------------------------------------------
    // +0x08: the root of the library's tree. MoeSystem::LoadRoot stores it
    // with MA 0x00071650 (the folded "+8" setter).
    MoeEntity* root() const { return m_root; }
    void setRoot(MoeEntity* root) { m_root = root; }
    MoeEntity* head() const { return m_head; } // +0x0c, the oldest entity
    MoeEntity* tail() const { return m_tail; } // +0x10, the newest
    std::uint32_t uidCounter() const { return m_uidCounter; }
    void setUidCounter(std::uint32_t counter) { m_uidCounter = counter; }
    std::uint32_t keyCounter() const { return m_keyCounter; }
    // +0x1c: AllocateUID looks UIDs up in the UID map (true) or walks the
    // list (false). MoeSystem::LoadRoot clears it for the load and sets it
    // afterwards.
    bool uidMapLookups() const { return m_uidMapLookups; }
    void setUidMapLookups(bool on) { m_uidMapLookups = on; }
    // +0x20: the library templates are taken from (the global library; World+4).
    MoeEntityLibrary* templateLibrary() const { return m_templateLibrary; }
    void setTemplateLibrary(MoeEntityLibrary* library) { m_templateLibrary = library; }
    // +0x64: the UIDs queued for deletion.
    const std::vector<std::uint32_t>& pendingDeletes() const { return m_pendingDeletes; }

    // --- creation --------------------------------------------------------------
    // MA 0x0006c790 MoeEntityLibrary::CreateEntity(classId, unknown): the id
    // goes through RemapClassId; a registered class creates its object and an
    // unregistered one a MoeEntity (*unknown set); the entity's owner is this
    // library, its creation time the game time (0x364608); it is appended to
    // the list. OpenMA: a registered class whose port has not landed yet is
    // created as a MoeEntity too (standInFor() names the class; *unknown
    // stays false, as for the real class).
    MoeEntity* createEntity(std::uint32_t classId, bool* unknown = nullptr);
    // MA 0x0006c870 MoeEntityLibrary::InstantiateByUID(templateUid, activate):
    // with a template library holding the UID, an entity of the template's
    // class, template id set, a new UID (entered in the UID map), the
    // template applied, and with `activate` activated (SetExecuteEnabled(true)
    // when Activate succeeds). Null otherwise.
    MoeEntity* instantiateByUid(std::uint32_t templateUid, bool activate);
    // MA 0x0006c950 MoeEntityLibrary::CloneEntity(src, library): an entity of
    // src's class in `library` (this one when null), CopyFrom(src, false), a
    // new UID from `library`, entered in THIS library's UID map.
    MoeEntity* cloneEntity(const MoeEntity& src, MoeEntityLibrary* library = nullptr);
    // MA 0x0006cd10 MoeEntityLibrary::CloneTree(src, library): clones src and,
    // below the clone, each of its descendants (appended in order, MA
    // 0x0006ca00 MoeEntityLibrary::CloneTreeRec); the clone of src is not
    // attached anywhere. Returns the first clone made.
    MoeEntity* cloneTree(const MoeEntity& src, MoeEntityLibrary* library = nullptr);

    // MA 0x0006c030 MoeEntityLibrary::AllocateUID: the counter is
    // pre-incremented until it is not 0 and names no entity (a live entity of
    // the list, entities with flag 0x8000 not counting, or with
    // uidMapLookups() an entry of the UID map). In the editor's mode the
    // counter first restarts from the highest UID of the list.
    std::uint32_t allocateUid();
    // MA 0x0006bfd0 (unnamed; OpenMA: AllocateKey): the same for the key
    // counter (+0x18) and the key map (+0x50).
    std::uint32_t allocateKey();

    // --- lookups -----------------------------------------------------------------
    // MA 0x0006bf50 MoeEntityLibrary::FindByUID(uid, viaUidMap): through the
    // UID map, or the first entity of the list with the UID that lacks flag
    // 0x8000.
    MoeEntity* findByUid(std::uint32_t uid, bool viaUidMap) const;
    // MA 0x0006bf10 MoeEntityLibrary::FindInUIDMap
    MoeEntity* findInUidMap(std::uint32_t uid) const;
    // MA 0x0006bf90 MoeEntityLibrary::FindByFileUID: the entity a stream UID
    // was loaded as (the map only holds entries while a stream loads).
    MoeEntity* findByFileUid(std::uint32_t fileUid) const;
    // MA 0x0006bed0 (named MoeEntityLibrary::FindInMap54; OpenMA: FindByKey)
    MoeEntity* findByKey(std::uint32_t key) const;
    // MA 0x0006c280 (unnamed; OpenMA: FindTemplate): the template library's
    // UID-map entry, null without a template library.
    MoeEntity* findTemplate(std::uint32_t uid) const;
    // MA 0x0006bdc0 MoeEntityLibrary::FindFirstOfClass(root, classId): the
    // first entity of root's tree, post-order, whose class is exactly the id.
    MoeEntity* findFirstOfClass(MoeEntity& root, std::uint32_t classId);
    // MA 0x0006cca0 (named MoeEntityLibrary::FindFirstOfClassName; it counts:
    // OpenMA CountOfClassName): the number of entities of the root's tree
    // whose class name equals `name` without case; 0 when no class has that
    // name or there is no root.
    int countOfClassName(std::string_view name);

    // MA 0x0006c750 (named MoeEntityLibrary::RegisterFileUID; it enters the
    // entity's UID into the UID map: OpenMA RegisterUID)
    void registerUid(MoeEntity& entity);
    // MA 0x0006c6b0 (named MoeEntityLibrary::RegisterByKey38): enters the
    // entity under its key (+0x38) unless the key map has the key already.
    void registerByKey(MoeEntity* entity);

    // --- templates -----------------------------------------------------------------
    // MA 0x0006c120 MoeEntityLibrary::ApplyTemplate(e): with a template
    // library and a template id that its UID map holds, e->CopyFrom(template,
    // true); answers whether it did.
    bool applyTemplate(MoeEntity& entity);

    // --- loading -------------------------------------------------------------------
    // MA 0x0006bbf0 MoeEntityLibrary::Load(path, contentCache), through MA
    // 0x00070a00 MoeEntityLibrary::LoadFile (and its copy 0x00070ad0): opens
    // the file (StreamIO flags 0x09, 0x89 with the content cache) through the
    // file manager, reads the entity stream (moe::readEntityStream, the
    // framing of MA 0x00070270 MoeEntityStream::Read) and instantiates it.
    // Returns the root entity, null when the file does not open or the
    // stream is malformed. `files` is the file manager the original reads as
    // a singleton.
    MoeEntity* load(vfs::FileManager* files, std::string_view path, bool contentCache);
    // The instantiation half of MA 0x00070270 MoeEntityStream::Read (the
    // moe module ports its framing): every record's entity is created (flag
    // 0x2 while loading), given its stream UID or a new one, its base
    // properties and links, then LoadProperties and OnEntityLoaded; returns
    // the entity of the header's root UID.
    MoeEntity* instantiate(const moe::EntityStream& stream);

    // MA 0x0006be30 (unnamed; OpenMA: PreActivateTree): pre-order from the
    // root, PreActivate (slot 11) on each entity; the walk stops at the
    // first false (MA 0x0006bdb0, the callback).
    void preActivateTree(MoeEntity& root);

    // --- destruction ---------------------------------------------------------------
    // MA 0x0006c600 MoeEntityLibrary::QueueDelete: appends the entity's UID.
    void queueDelete(const MoeEntity& entity);
    // MA 0x0006be50 MoeEntityLibrary::UnqueueDelete: erases the first entry
    // with the entity's UID.
    void unqueueDelete(const MoeEntity& entity);
    // MA 0x0006ca60 MoeEntityLibrary::FlushPendingDeletes: for each queued UID
    // (entries queued meanwhile included) that the UID map resolves: its
    // descendants destroyed post-order, then the entity itself (DestroyEntityCB's
    // steps). Then the list is emptied.
    void flushPendingDeletes();
    // MA 0x0006c840 MoeEntityLibrary::DestroyEntityTree: the same at once for
    // one entity and its descendants.
    void destroyEntityTree(MoeEntity& entity);
    // MA 0x0006c820 (unnamed; OpenMA: DestroyEntity): DestroyEntityCB(e, null),
    // the entity alone (its children move to its parent).
    void destroyEntity(MoeEntity& entity);
    // MA 0x0006c6f0 MoeEntityLibrary::DestroyEntityCB(e, skip): unless e is
    // `skip`, through e's own library: OnEntityRemoved(e), e->OnRemove(),
    // flag 0x4 cleared, e detached from the tree (its children to its
    // parent), its key and UID map entries erased, unlinked from the list,
    // deleted. Answers true.
    static bool destroyEntityCB(MoeEntity& entity, const MoeEntity* skip);
    // MA 0x0006cc30 MoeEntityLibrary::Clear(keepRoot): with a root, destroys
    // its tree post-order (the root too unless keepRoot), forgets the root
    // unless keepRoot and sets the UID counter back to 0x100.
    void clear(bool keepRoot);

    // MA 0x0006c540 (unnamed; OpenMA: EraseKey): erases the key map's entry
    // with the entity's key, whatever entity it names.
    void eraseKey(const MoeEntity* entity);
    // MA 0x0006c5a0 (unnamed; OpenMA: EraseUID): the same for the UID map.
    void eraseUid(const MoeEntity& entity);
    // MA 0x0006bc90 (unnamed; OpenMA: UnlinkFromList): takes the entity out
    // of the list and clears its list links.
    void unlinkFromList(MoeEntity& entity);

    // --- activation ------------------------------------------------------------------
    // MA 0x0006d9b0 MoeEntityLibrary::ActivateEntityCB(e): the template
    // applied (e's library), then Activate and, when it succeeds,
    // SetExecuteEnabled(true); timed with a stopwatch when the profiling flag
    // (0x36876d) is set. Answers true.
    static bool activateEntityCB(MoeEntity& entity);

    // --- process state ----------------------------------------------------------------
    // 0x368624: the library constructed last.
    static MoeEntityLibrary* lastConstructed();
    // 0x368630: the editor's mode. Nothing in retail sets it; OpenMA keeps
    // the editor paths it selects and lets tests set it.
    static bool editorMode();
    static void setEditorMode(bool on);
    // 0x36876c: the next stream load stops after its first entity (set by
    // MA 0x000ce2c0 Game::LoadMissionHeader; the reader clears it).
    static bool loadFirstEntityOnly();
    static void setLoadFirstEntityOnly(bool on);
    // 0x36876d: ActivateEntityCB times itself.
    static void setProfileActivation(bool on);
    // ActivateEntityCB's counters: entities visited (0x368640) and templates
    // applied (0x368644).
    static std::uint32_t activationsVisited();
    static std::uint32_t activationTemplatesApplied();

protected:
    // CreateEntity's steps after the remap, shared by InstantiateByUID and
    // CloneEntity (which inline them): the class's object or a MoeEntity, its
    // owner and creation time, appended to the list.
    MoeEntity* spawn(std::uint32_t classId, bool* unknown);
    void appendToList(MoeEntity* entity);

    MoeEntity* m_root = nullptr;                                // +0x08
    MoeEntity* m_head = nullptr;                                // +0x0c
    MoeEntity* m_tail = nullptr;                                // +0x10
    std::uint32_t m_uidCounter = kFirstUidCounter;              // +0x14
    std::uint32_t m_keyCounter = kFirstUidCounter;              // +0x18
    bool m_uidMapLookups = false;                               // +0x1c
    MoeEntityLibrary* m_templateLibrary = nullptr;              // +0x20
    std::uint32_t m_unknown24 = 0;                              // +0x24 (0; no reader found)
    std::unordered_map<std::uint32_t, MoeEntity*> m_uidMap;     // +0x28
    std::unordered_map<std::uint32_t, MoeEntity*> m_fileUidMap; // +0x3c
    std::unordered_map<std::uint32_t, MoeEntity*> m_keyMap;     // +0x50
    std::vector<std::uint32_t> m_pendingDeletes;                // +0x64
};

} // namespace ma::engine
