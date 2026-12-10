#pragma once

// The databases DBNode streams load into (objects map 5.3, vtables map 8.6):
//
//   * ObjectDB (vtable 0x2e98d0, 7 slots, 0x2c bytes): the reader. It loads
//     a stream (MA 0x0002c5b0 ObjectDB::LoadFile, the loading passes of
//     MA 0x0002c1f0 DBNodeStream::Read) by creating each record's object by
//     class id, then binding, registering, loading the properties of and
//     finishing every object, pass by pass in record order, and keeps the
//     objects by run-time id. Its functions are in the moe foundation's
//     address range but moe ported only the stream's framing
//     (moe::readDBNodeStream), so they are ported here with their users.
//   * DBNodeDB (vtable 0x2e960c, 9 slots, 0x40 bytes): a database of DBNodes,
//     the base of GoGuiForm (E14) and ChatterBoxDB (G30). It owns its nodes:
//     a list in creation order, a tree under a root node, fresh run-time ids
//     for nodes whose stream id is taken, and the node destruction that
//     keeps the tree, the list and the id map consistent.

#include "engine/core/DBNode.h"
#include "moe/PropertyBag.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class ObjectDB {
public:
    // One loaded record (0x14 bytes): its property bag and the object made
    // for it.
    struct Record {
        moe::DBPropertyBag bag;
        SerializeObj* object = nullptr;
    };

    // MA 0x0002a7e0: no records, stream type 0, an empty id map (100
    // buckets).
    ObjectDB() = default;
    // slot 0: MA 0x0002a730 (deleting), MA 0x0002a550 (body): the id map and
    // the records cleared. The objects belong to the subclass.
    virtual ~ObjectDB();
    ObjectDB(const ObjectDB&) = delete;
    ObjectDB& operator=(const ObjectDB&) = delete;

    // slot 1 (+0x04, pure): after every object is bound, in record order.
    virtual void registerObject(SerializeObj* object) = 0;
    // slot 2 (+0x08, pure): after every object loaded its properties.
    virtual void finishObject(SerializeObj* object) = 0;
    // slot 3 (+0x0c, pure): the load failed.
    virtual void abortLoad() = 0;
    // slot 4 (+0x10) MA 0x0002a050: a new object of the class, through the
    // RuntimeClass registry (MA 0x0001d230 ClassRegistry::CreateInstanceById);
    // null for an unregistered class. The original also asks whether it is a
    // SerializeObj (MA 0x0001d000, by name) and ignores the answer; the port
    // refuses (and logs) an object that is not one. The caller owns it.
    virtual SerializeObj* createObject(std::uint32_t classId);
    // slot 5 (+0x14) MA 0x0002bcb0: both ids of the object from the record's
    // "SerializeObj::ID" (uint32, 0 by default).
    virtual void bindObject(const moe::DBPropertyBag& bag, SerializeObj* object);
    // slot 6 (+0x18) MA 0x0002a5c0: the object's run-time id as
    // "SerializeObj::ID" into a bag being saved.
    virtual void saveObjectId(moe::DBPropertyBag& bag, const SerializeObj* object);

    // MA 0x0002c5b0 ObjectDB::LoadFile (also reached through the jump at
    // MA 0x00022750): the file opened for reading (StreamIO flags 1) and
    // read; the first object, or null when the file does not open or the
    // load fails.
    SerializeObj* loadFile(vfs::FileManager* files, std::string_view path);
    // The loading half of MA 0x0002c1f0 DBNodeStream::Read, on the stream's
    // bytes (the original reads through StreamIO with the callback
    // MA 0x0002a080 as it goes): the records cleared; the stream read
    // (moe::readDBNodeStream, which checks the header's type against
    // streamType()); then, record by record, createObject (slot 4), the
    // bags; then bindObject (slot 5), registerObject (slot 1), the object's
    // LoadProperties and finishObject (slot 2), each a pass over all the
    // records. A failed LoadProperties calls abortLoad (slot 3) and gives
    // null; otherwise the result is the first record's object.
    //
    // OpenMA: a malformed stream (and an object no class makes, where the
    // original faults) calls abortLoad before any object is made; the
    // original has made the objects of the records read before the error by
    // then, which abortLoad leaves alone (they are not loading yet).
    SerializeObj* read(std::span<const std::byte> data);

    // MA 0x0002a0a0: the stream type to accept, HashName(name) (0 for "").
    void setStreamType(std::string_view name);
    std::uint32_t streamType() const { return m_streamType; }

    // MA 0x0002a750: the object under its run-time id (replacing one there).
    void insertIntoIdMap(SerializeObj* object);
    // MA 0x0002a660: the entry for the object's run-time id removed (null
    // ignored).
    void removeFromIdMap(SerializeObj* object);
    // The object with a run-time id (the map's lookup), null when none.
    SerializeObj* findById(std::uint32_t id) const;
    std::size_t idMapSize() const { return m_objects.size(); }

    // The records of the last read (MA 0x00023fb0 clears them at the next).
    const std::vector<Record>& records() const { return m_records; }

protected:
    // OpenMA: how createObject makes an object of a class: the registry's
    // factory (engine::registry()). Tools and tests override it.
    virtual std::unique_ptr<RuntimeObj> instantiate(std::uint32_t classId);
    void setStreamTypeHash(std::uint32_t type) { m_streamType = type; }

private:
    std::vector<Record> m_records; // +0x04..+0x0c
    // +0x10: the read callback (MA 0x0002a080, StreamIO::Read); the port
    // reads from a span.
    std::uint32_t m_streamType = 0; // +0x14
    // +0x18: hash_map<uint32 id, SerializeObj*>. Nothing iterates it.
    std::unordered_map<std::uint32_t, SerializeObj*> m_objects;
};

class DBNodeDB : public ObjectDB {
public:
    // MA 0x00022680: no root, no nodes, the next fresh id 1, stream type
    // HashName("DB").
    DBNodeDB();
    // slot 0: MA 0x00023660 (deleting), MA 0x00023600 (body): destroyTree
    // (false), then the ObjectDB part. OpenMA: the nodes still listed then
    // (not in the root's tree; the original leaks them) are deleted.
    ~DBNodeDB() override;

    // slot 1 MA 0x00022c70: the node marked loading, and given its stream id
    // as its run-time id unless a listed node already has that run-time id,
    // in which case it gets nextFreeId(); then entered in the id map. (Every
    // node of a load is listed with its stream id as run-time id by then, so
    // the node itself always matches: every loaded node gets a fresh id.)
    void registerObject(SerializeObj* object) override;
    // slot 2 MA 0x00022760: no longer loading.
    void finishObject(SerializeObj* object) override;
    // slot 3 MA 0x00023590: destroys every listed node still loading, in list
    // order (as destroyNode does).
    void abortLoad() override;
    // slot 4 MA 0x00022900: ObjectDB::createObject, which must make a DBNode
    // (the original asks and ignores the answer; the port refuses, and logs,
    // another class); its owner set to this database (slot 9); appended to the
    // list.
    SerializeObj* createObject(std::uint32_t classId) override;
    // slots 5 and 6: MA 0x00022780 and MA 0x00022790 jump to ObjectDB's.
    // slot 7 (+0x1c): MA 0x00011b30, a no-op with one argument in every
    // class; never overridden, not declared.
    // slot 8 (+0x20) MA 0x00022740 (a jump to MA 0x0002a660): a node is being
    // destroyed; its id leaves the map.
    virtual void onNodeDestroyed(SerializeObj* object);

    // MA 0x000226e0: createObject (slot 4) as a node.
    DBNode* createNode(std::uint32_t classId);
    // MA 0x00022710: the first listed node that is loading and has this
    // stream id; null when none.
    DBNode* findLoadingNode(std::uint32_t fileId) const;
    // MA 0x00022b50: the node with a run-time id: the first in the list, or
    // with `inTree` the first a post-order walk of the root's children meets
    // (MA 0x00022820), then the root itself.
    DBNode* findNode(std::uint32_t id, bool inTree) const;
    // MA 0x00022be0: the smallest id from the counter up that no listed node
    // has (0 is never given); the counter is left at it.
    std::uint32_t nextFreeId();
    // MA 0x000227a0: off the list.
    void unlinkNode(DBNode* node);

    // MA 0x00022d50: a tree-walk visitor that destroys `node` unless it is
    // the node `keep` (a DBNode*): its owner's onNodeDestroyed (slot 8), its
    // Release (slot 7), flag 4 cleared, its children given to its parent and
    // the node detached (when it has a parent), off its owner's list,
    // deleted. Always true.
    static bool destroyNode(DBNode* node, std::uintptr_t keep);
    // MA 0x000234a0: destroys the root's tree, children first (post-order),
    // the root last unless `keepRoot`; without keepRoot the root is cleared.
    // The id counter starts again at 1.
    void destroyTree(bool keepRoot);
    // MA 0x00023530: destroys the node's subtree, children first, then the
    // node.
    static void destroySubtree(DBNode* node);

    DBNode* root() const { return m_root; }
    void setRoot(DBNode* root) { m_root = root; }
    DBNode* firstNode() const { return m_head; }
    DBNode* lastNode() const { return m_tail; }
    // The byte +0x3c. Only the editor sets it; the GoGui components read it
    // (the typing sound does not play and the powerup icon's test image
    // loads while it is set; unit G34).
    bool flag3c() const { return m_unknown3c; }
    void setFlag3c(bool on) { m_unknown3c = on; }

private:
    void destroyNow(DBNode* node);

protected:
    DBNode* m_root = nullptr;   // +0x2c, the root node (its users convert it to the +0x10 interface and back)
    DBNode* m_head = nullptr;   // +0x30
    DBNode* m_tail = nullptr;   // +0x34
    std::uint32_t m_nextId = 1; // +0x38
    bool m_unknown3c = false;   // +0x3c, set 0 by the constructor; see flag3c
};

} // namespace ma::engine
