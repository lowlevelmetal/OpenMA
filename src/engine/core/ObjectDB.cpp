#include "engine/core/ObjectDB.h"

#include "core/Crc32.h"
#include "core/Log.h"
#include "engine/bootstrap/Registry.h"
#include "moe/DBNodeStream.h"
#include "vfs/StreamIO.h"

#include <string>

namespace ma::engine {

namespace {

// 0x0036537c: where the in-tree search (MA 0x00022820) leaves the node it
// found.
DBNode* s_foundNode = nullptr;

// MA 0x00022820: stops the walk at the node with run-time id `arg`.
bool matchId(DBNode* node, std::uintptr_t arg) {
    if (node->id() == static_cast<std::uint32_t>(arg)) {
        s_foundNode = node;
        return false;
    }
    return true;
}

DBNode* asNode(SerializeObj* object) {
    // Every object of a DBNodeDB is a DBNode (DBNodeDB::createObject).
    return static_cast<DBNode*>(object);
}

} // namespace

// MA 0x0002a550, MA 0x0002a730
ObjectDB::~ObjectDB() = default;

// MA 0x0001d230 ClassRegistry::CreateInstanceById, as MA 0x0002a050 calls it
std::unique_ptr<RuntimeObj> ObjectDB::instantiate(std::uint32_t classId) {
    const RuntimeFactory factory = registry().runtimeFactory(classId);
    return factory ? factory() : nullptr;
}

// MA 0x0002a050
SerializeObj* ObjectDB::createObject(std::uint32_t classId) {
    std::unique_ptr<RuntimeObj> object = instantiate(classId);
    if (!object)
        return nullptr;
    if (!object->isKindOf(SerializeObj::staticClassId())) {
        log::error("objectdb: class {:#010x} ({}) is not a SerializeObj", classId, object->className());
        return nullptr;
    }
    return static_cast<SerializeObj*>(object.release());
}

// MA 0x0002bcb0
void ObjectDB::bindObject(const moe::DBPropertyBag& bag, SerializeObj* object) {
    const moe::Variant none = moe::Variant::makeUInt32(0);
    const std::uint32_t id = bag.get("SerializeObj::ID", none).asUInt32();
    object->setFileId(id);
    object->setId(id);
}

// MA 0x0002a5c0
void ObjectDB::saveObjectId(moe::DBPropertyBag& bag, const SerializeObj* object) {
    bag.set("SerializeObj::ID", moe::Variant::makeUInt32(object->id()));
}

// MA 0x0002c5b0 ObjectDB::LoadFile
SerializeObj* ObjectDB::loadFile(vfs::FileManager* files, std::string_view path) {
    vfs::StreamIO stream;
    if (!stream.open(files, path, vfs::StreamIO::kRead))
        return nullptr;
    std::vector<std::byte> data(stream.size());
    if (stream.read(data) != data.size()) {
        log::warn("objectdb: {} could not be read", path);
        data.clear();
    }
    SerializeObj* first = read(data);
    stream.close();
    return first;
}

// The loading half of MA 0x0002c1f0 DBNodeStream::Read
SerializeObj* ObjectDB::read(std::span<const std::byte> data) {
    // MA 0x00023fb0: the previous records go.
    m_records.clear();
    std::string error;
    const auto stream = moe::readDBNodeStream(data, m_streamType, &error);
    if (!stream) {
        log::debug("objectdb: {}", error);
        abortLoad();
        return nullptr;
    }
    m_records.reserve(stream->objects.size());
    for (const moe::DBNodeRecord& record : stream->objects) {
        SerializeObj* object = createObject(record.classId); // slot 4
        if (!object) {
            log::error("objectdb: no object for class {:#010x}", record.classId);
            abortLoad();
            return nullptr;
        }
        m_records.push_back({record.makeBag(), object});
    }
    for (Record& r : m_records)
        bindObject(r.bag, r.object); // slot 5
    for (Record& r : m_records)
        registerObject(r.object); // slot 1
    for (Record& r : m_records) {
        if (!r.object->loadProperties(r.bag)) { // the object's slot 4
            abortLoad();
            // OpenMA: the records forget the objects the abort destroyed
            // (the original keeps the pointers; nothing reads them).
            for (Record& gone : m_records)
                gone.object = nullptr;
            return nullptr;
        }
    }
    SerializeObj* first = nullptr;
    for (Record& r : m_records) {
        if (!first)
            first = r.object;
        finishObject(r.object); // slot 2
    }
    return first;
}

// MA 0x0002a0a0
void ObjectDB::setStreamType(std::string_view name) {
    m_streamType = crc32::hashName(name, false);
}

// MA 0x0002a750 (with the hash map's operator[], MA 0x0002a6c0)
void ObjectDB::insertIntoIdMap(SerializeObj* object) {
    m_objects[object->id()] = object;
}

// MA 0x0002a660 (with MA 0x0002a350)
void ObjectDB::removeFromIdMap(SerializeObj* object) {
    if (!object)
        return;
    if (const auto it = m_objects.find(object->id()); it != m_objects.end())
        m_objects.erase(it);
}

SerializeObj* ObjectDB::findById(std::uint32_t id) const {
    const auto it = m_objects.find(id);
    return it != m_objects.end() ? it->second : nullptr;
}

// MA 0x00022680
DBNodeDB::DBNodeDB() {
    setStreamType("DB");
}

// MA 0x00023600, MA 0x00023660
DBNodeDB::~DBNodeDB() {
    destroyTree(false);
    // OpenMA: what the original leaks.
    DBNode* node = m_head;
    while (node) {
        DBNode* next = node->m_next;
        delete node;
        node = next;
    }
    m_head = nullptr;
    m_tail = nullptr;
}

// MA 0x00022c70
void DBNodeDB::registerObject(SerializeObj* object) {
    DBNode* node = asNode(object);
    node->m_flags |= DBNode::kLoading;
    const std::uint32_t fileId = node->fileId();
    bool taken = false;
    for (const DBNode* n = m_head; n; n = n->m_next) {
        if (n->id() == fileId) {
            taken = true;
            break;
        }
    }
    node->setId(taken ? nextFreeId() : fileId);
    insertIntoIdMap(node);
}

// MA 0x00022760
void DBNodeDB::finishObject(SerializeObj* object) {
    if (!object)
        return; // OpenMA: the original faults
    asNode(object)->m_flags &= ~DBNode::kLoading;
}

// MA 0x00023590
void DBNodeDB::abortLoad() {
    DBNode* node = m_head;
    while (node) {
        DBNode* next = node->m_next;
        if ((node->m_flags & DBNode::kLoading) != 0)
            destroyNow(node);
        node = next;
    }
}

// MA 0x00022900
SerializeObj* DBNodeDB::createObject(std::uint32_t classId) {
    SerializeObj* object = ObjectDB::createObject(classId);
    if (!object)
        return nullptr; // OpenMA: the original faults
    if (!object->isKindOf(DBNode::staticClassId())) {
        log::error("objectdb: class {:#010x} ({}) is not a DBNode", classId, object->className());
        delete object;
        return nullptr;
    }
    DBNode* node = asNode(object);
    node->setOwner(this);
    if (!m_head) {
        m_head = node;
        m_tail = node;
        return node;
    }
    m_tail->m_next = node;
    node->m_prev = m_tail;
    m_tail = node;
    return node;
}

// MA 0x00022740 (MA 0x0002a660)
void DBNodeDB::onNodeDestroyed(SerializeObj* object) {
    removeFromIdMap(object);
}

// MA 0x000226e0
DBNode* DBNodeDB::createNode(std::uint32_t classId) {
    return asNode(createObject(classId));
}

// MA 0x00022710
DBNode* DBNodeDB::findLoadingNode(std::uint32_t fileId) const {
    for (DBNode* n = m_head; n; n = n->m_next) {
        if ((n->m_flags & DBNode::kLoading) != 0 && n->fileId() == fileId)
            return n;
    }
    return nullptr;
}

// MA 0x00022b50
DBNode* DBNodeDB::findNode(std::uint32_t id, bool inTree) const {
    if (!inTree) {
        for (DBNode* n = m_head; n; n = n->m_next) {
            if (n->id() == id)
                return n;
        }
        return nullptr;
    }
    s_foundNode = nullptr;
    DBNode* root = m_root;
    if (!root)
        return s_foundNode;
    DBNode* child = root->m_child;
    for (;;) {
        if (!child) {
            if (root->id() == id) {
                s_foundNode = root;
                return root;
            }
            return s_foundNode;
        }
        DBNode* next = child->m_sibling;
        const bool goOn = DBNode::traversePostOrder(child, id, &matchId, nullptr);
        child = next;
        if (!goOn)
            return s_foundNode;
    }
}

// MA 0x00022be0
std::uint32_t DBNodeDB::nextFreeId() {
    for (;;) {
        const std::uint32_t id = m_nextId;
        if (id != 0) {
            bool used = false;
            for (const DBNode* n = m_head; n; n = n->m_next) {
                if (n->id() == id) {
                    used = true;
                    break;
                }
            }
            if (!used)
                return id;
        }
        m_nextId = id + 1;
    }
}

// MA 0x000227a0
void DBNodeDB::unlinkNode(DBNode* node) {
    if (m_head == node) {
        if (m_tail == node) {
            m_head = nullptr;
            m_tail = nullptr;
        } else {
            m_head = node->m_next;
            m_head->m_prev = nullptr;
        }
    } else if (m_tail == node) {
        m_tail = node->m_prev;
        m_tail->m_next = nullptr;
    } else if (node->m_prev && node->m_next) { // OpenMA: the original faults on a node not listed
        node->m_prev->m_next = node->m_next;
        node->m_next->m_prev = node->m_prev;
    }
    node->m_next = nullptr;
    node->m_prev = nullptr;
}

// The body of MA 0x00022d50 (and of the loop of MA 0x00023590).
void DBNodeDB::destroyNow(DBNode* node) {
    DBNodeDB* owner = node->m_owner;
    if (owner)
        owner->onNodeDestroyed(node); // slot 8
    node->release();                  // slot 7
    node->m_flags &= ~DBNode::kFlag4;
    if (node->m_parent) {
        node->giveChildrenToParent();
        node->detach();
    } else {
        // OpenMA: the children of a node without a parent keep pointing at
        // it in the original after it is deleted; nothing live reads them
        // (the trees being destroyed are destroyed whole).
        for (DBNode* c = node->m_child; c; c = c->m_sibling)
            c->m_parent = nullptr;
    }
    if (owner)
        owner->unlinkNode(node);
    delete node;
}

// MA 0x00022d50
bool DBNodeDB::destroyNode(DBNode* node, std::uintptr_t keep) {
    if (reinterpret_cast<std::uintptr_t>(node) != keep) {
        if (DBNodeDB* owner = node->m_owner)
            owner->destroyNow(node);
        else
            delete node; // OpenMA: the original faults on a node without an owner
    }
    return true;
}

// MA 0x000234a0
void DBNodeDB::destroyTree(bool keepRoot) {
    DBNode* root = m_root;
    if (!root)
        return;
    const std::uintptr_t keep = keepRoot ? reinterpret_cast<std::uintptr_t>(root) : 0;
    DBNode* child = root->m_child;
    for (;;) {
        if (!child) {
            destroyNode(root, keep);
            break;
        }
        DBNode* next = child->m_sibling;
        const bool goOn = DBNode::traversePostOrder(child, keep, &destroyNode, nullptr);
        child = next;
        if (!goOn)
            break;
    }
    if (!keepRoot)
        m_root = nullptr;
    m_nextId = 1;
}

// MA 0x00023530
void DBNodeDB::destroySubtree(DBNode* node) {
    const auto self = reinterpret_cast<std::uintptr_t>(node);
    DBNode* child = node->m_child;
    bool goOn = true;
    while (child) {
        DBNode* next = child->m_sibling;
        goOn = DBNode::traversePostOrder(child, self, &destroyNode, nullptr);
        if (!goOn)
            break;
        child = next;
    }
    if (goOn)
        destroyNode(node, self); // keeps the node: the call does nothing
    destroyNode(node, 0);
}

} // namespace ma::engine
