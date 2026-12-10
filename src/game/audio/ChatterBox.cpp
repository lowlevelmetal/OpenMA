#include "game/audio/ChatterBox.h"

#include "core/Crc32.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/Memory.h"
#include "game/audio/ChatterObjEvent.h"
#include "game/audio/ChatterObjWav.h"
#include "game/audio/EventInstance.h"
#include "game/world/World.h"

#include <algorithm>
#include <memory>
#include <string>

namespace ma::game {

using engine::DBNode;

namespace {

ChatterBox* g_chatterBox = nullptr;       // 0x387c78
engine::mem::Heap* g_eventHeap = nullptr; // 0x00389404

// The walk PlayEventObject(At) gives its visitor (0x1c bytes on the stack).
struct NewInstanceWalk {
    ChatterBox* chatter = nullptr;      // +0x00
    bool forOwner = false;              // +0x04
    Vec3 position;                      // +0x08
    engine::MoeEntity* owner = nullptr; // +0x14
    std::uint32_t handle = 0;           // +0x18
};

// The walk EnumEventNames gives its visitors: the sink and its context.
struct ChoiceWalk {
    EventChoiceSink* sink = nullptr;
    std::uintptr_t context = 0;
    bool slot2 = false;
};

// MA 0x000d1320 (unnamed; the visitor of EnumEventNamesA: the sink's slot 2)
// and MA 0x000d1360 (EnumEventNamesB's: slot 1): an event's name and hash
// added. True.
bool addEventChoiceCB(DBNode* node, std::uintptr_t walk) {
    if (node->isKindOf(ChatterObjEvent::staticClassId())) {
        const auto* w = reinterpret_cast<const ChoiceWalk*>(walk);
        if (w->slot2)
            w->sink->addChoice2(w->context, node->description().c_str(), node->descriptionHash());
        else
            w->sink->addChoice1(w->context, node->description().c_str(), node->descriptionHash());
    }
    return true;
}

// MA 0x00201200 GetLanguageName (a foundation function the core module has
// by its own enum only): the names table 0x350060, "Undefined" for a code
// out of 1..4. Code 0 asks GetGameLanguage (MA 0x00201190) first.
const char* languageNameOfCode(int code) {
    static constexpr const char* kNames[] = {"Undefined", "English", "Japanese", "German", "French"};
    if (code == 0)
        code = World::gameLanguageCode();
    if (code <= 0 || code > 4)
        return kNames[0];
    return kNames[code];
}

// The C runtime's _splitpath (replaced): the drive ("X:"), the directory
// (up to and including the last slash or backslash), the file name and the
// extension (from the last dot of the rest, dot included).
struct SplitPath {
    std::string drive;
    std::string dir;
    std::string fname;
    std::string ext;
};
SplitPath splitPath(std::string_view path) {
    SplitPath out;
    if (path.size() >= 2 && path[1] == ':') {
        out.drive = std::string(path.substr(0, 2));
        path.remove_prefix(2);
    }
    if (const auto slash = path.find_last_of("\\/"); slash != std::string_view::npos) {
        out.dir = std::string(path.substr(0, slash + 1));
        path.remove_prefix(slash + 1);
    }
    if (const auto dot = path.rfind('.'); dot != std::string_view::npos) {
        out.ext = std::string(path.substr(dot));
        path = path.substr(0, dot);
    }
    out.fname = std::string(path);
    return out;
}

} // namespace

// --- ChatterBoxDB ------------------------------------------------------------------------

// MA 0x000d11a0 ChatterBoxDB::ChatterBoxDB
ChatterBoxDB::ChatterBoxDB() {
    setStreamType("ChatterBox");
}

// --- ChatterBox: the singleton -----------------------------------------------------------

// MA 0x000d2220 ChatterBox::Get
ChatterBox* ChatterBox::get() {
    if (g_chatterBox == nullptr)
        createInstance();
    return g_chatterBox;
}

// MA 0x000d21a0 ChatterBox::CreateInstance
bool ChatterBox::createInstance() {
    delete g_chatterBox;
    g_chatterBox = nullptr;
    g_chatterBox = new ChatterBox();
    return g_chatterBox != nullptr;
}

// MA 0x000d1200 ChatterBox::DestroyInstance
void ChatterBox::destroyInstance() {
    delete g_chatterBox;
    g_chatterBox = nullptr;
}

ChatterBox* ChatterBox::instance() {
    return g_chatterBox;
}

// MA 0x000d1fe0 ChatterBox::ChatterBox
ChatterBox::ChatterBox() {
    m_events.reserve(100); // MA 0x000d1d10: 100 buckets
}

// MA 0x000d1a50 ChatterBox::~ChatterBox
ChatterBox::~ChatterBox() {
    stopAll();
    // The members then: the database (its tree destroyed), the map, the list.
}

// --- Playing ---------------------------------------------------------------------------

// MA 0x000d2060 ChatterBox::PlayEvent
std::uint32_t ChatterBox::playEvent(std::string_view name, engine::MoeEntity* owner, bool walk) {
    ChatterObjEvent* event = findEvent(crc32::hashName(name, true)); // MA 0x0001d110 HashName(name, 1)
    if (event == nullptr)
        return 0;
    return playEventObject(event, owner, walk);
}

// MA 0x000d20d0 ChatterBox::PlayEventAt
std::uint32_t ChatterBox::playEventAt(std::string_view name, const Vec3& position, bool walk) {
    ChatterObjEvent* event = findEvent(crc32::hashName(name, true));
    if (event == nullptr)
        return 0;
    return playEventObjectAt(event, position, walk);
}

// MA 0x000d1da0 ChatterBox::PlayEventObject
std::uint32_t ChatterBox::playEventObject(ChatterObjEvent* event, engine::MoeEntity* owner, bool walk) {
    const std::uint32_t handle = m_nextHandle;
    if (!walk) {
        newInstanceForOwner(event, owner, handle);
    } else {
        NewInstanceWalk w;
        w.chatter = this;
        w.forOwner = true;
        w.owner = owner;
        w.handle = handle;
        bool completed = true;
        for (DBNode* c = event->child(); c != nullptr;) {
            DBNode* next = c->sibling();
            if (!DBNode::traversePostOrder(c, reinterpret_cast<std::uintptr_t>(&w), &newInstanceCB,
                                           nullptr)) {
                completed = false;
                break;
            }
            c = next;
        }
        if (completed && event->isKindOf(ChatterObjEvent::staticClassId()))
            newInstanceForOwner(event, w.owner, w.handle);
    }
    if (++m_nextHandle == 0)
        m_nextHandle = 1;
    return handle;
}

// MA 0x000d1e90 ChatterBox::PlayEventObjectAt
std::uint32_t ChatterBox::playEventObjectAt(ChatterObjEvent* event, const Vec3& position, bool walk) {
    const std::uint32_t handle = m_nextHandle;
    if (!walk) {
        newInstanceAtPosition(event, position, handle);
    } else {
        NewInstanceWalk w;
        w.chatter = this;
        w.forOwner = false;
        w.position = position;
        w.owner = nullptr;
        w.handle = handle;
        bool completed = true;
        for (DBNode* c = event->child(); c != nullptr;) {
            DBNode* next = c->sibling();
            if (!DBNode::traversePostOrder(c, reinterpret_cast<std::uintptr_t>(&w), &newInstanceCB,
                                           nullptr)) {
                completed = false;
                break;
            }
            c = next;
        }
        if (completed && event->isKindOf(ChatterObjEvent::staticClassId()))
            newInstanceAtPosition(event, w.position, w.handle);
    }
    if (++m_nextHandle == 0)
        m_nextHandle = 1;
    return handle;
}

// MA 0x000d1cc0 (OpenMA: NewInstanceCB)
bool ChatterBox::newInstanceCB(DBNode* node, std::uintptr_t context) {
    if (!node->isKindOf(ChatterObjEvent::staticClassId()))
        return true;
    auto* w = reinterpret_cast<NewInstanceWalk*>(context);
    auto* event = static_cast<ChatterObjEvent*>(node);
    if (w->forOwner)
        w->chatter->newInstanceForOwner(event, w->owner, w->handle);
    else
        w->chatter->newInstanceAtPosition(event, w->position, w->handle);
    return true;
}

// MA 0x000d1ae0 ChatterBox::NewInstanceForOwner
bool ChatterBox::newInstanceForOwner(ChatterObjEvent* event, engine::MoeEntity* owner, std::uint32_t handle) {
    engine::mem::createHeapOnce(g_eventHeap, 0x7fffffff, "ChatterBox\\Event", engine::mem::kHeapUsePools);
    auto* instance = new EventInstance(event, owner); // MA 0x00183cc0
    instance->setHandle(handle);
    m_instances.push_back(instance);
    return true;
}

// MA 0x000d1bd0 ChatterBox::NewInstanceAtPosition
bool ChatterBox::newInstanceAtPosition(ChatterObjEvent* event, const Vec3& position, std::uint32_t handle) {
    engine::mem::createHeapOnce(g_eventHeap, 0x7fffffff, "ChatterBox\\Event", engine::mem::kHeapUsePools);
    auto* instance = new EventInstance(event, position); // MA 0x00183c20
    instance->setHandle(handle);
    m_instances.push_back(instance);
    return true;
}

// --- Handles -------------------------------------------------------------------------

// MA 0x000d1290 ChatterBox::StopEvent
void ChatterBox::stopEvent(std::uint32_t handle) {
    for (EventInstance* instance : m_instances) {
        if (instance->handle() == handle) {
            instance->stop(); // MA 0x00182e80
            return;
        }
    }
}

// MA 0x000d12c0 ChatterBox::SetEventVolumeScale
void ChatterBox::setEventVolumeScale(std::uint32_t handle, float scale) {
    for (EventInstance* instance : m_instances) {
        if (instance->handle() == handle) {
            instance->setVolumeScale(scale); // MA 0x00182e50
            return;
        }
    }
}

// MA 0x000d12f0 ChatterBox::IsEventPlaying
bool ChatterBox::isEventPlaying(std::uint32_t handle) const {
    return std::any_of(m_instances.begin(), m_instances.end(),
                       [handle](const EventInstance* instance) { return instance->handle() == handle; });
}

// MA 0x000d13a0 ChatterBox::Update
void ChatterBox::update() {
    engine::FrameHashTable::get(); // MA 0x00021f40 (its user compiled out)
    std::size_t i = 0;
    while (i < m_instances.size()) {
        EventInstance* instance = m_instances[i];
        if (instance->update()) { // MA 0x00183880
            delete instance;
            m_instances.erase(m_instances.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            ++i;
        }
    }
    engine::FrameHashTable::get();
}

// MA 0x000d15d0 ChatterBox::StopAll
void ChatterBox::stopAll() {
    for (EventInstance* instance : m_instances)
        delete instance;
    m_instances.clear();
}

// --- The event map -------------------------------------------------------------------

ChatterObjEvent* ChatterBox::findEvent(std::uint32_t hash) const {
    const auto it = m_events.find(hash);
    return it != m_events.end() ? it->second : nullptr;
}

// MA 0x000d1620 ChatterBox::GetEventName
const char* ChatterBox::eventName(std::uint32_t hash) const {
    const ChatterObjEvent* event = findEvent(hash);
    return event != nullptr ? event->description().c_str() : ""; // 0x002e8393
}

// MA 0x000d1670 ChatterBox::HasEvent
bool ChatterBox::hasEvent(std::string_view name) const {
    return findEvent(crc32::hashName(name, true)) != nullptr;
}

// MA 0x000d1f90 ChatterBox::RegisterEvent
bool ChatterBox::registerEvent(DBNode* node, std::uintptr_t chatter) {
    if (node->isKindOf(ChatterObjEvent::staticClassId())) {
        auto* self = reinterpret_cast<ChatterBox*>(chatter);
        // MA 0x000d18d0 (the map grown to count + 1), MA 0x000d1850
        // EventMap::Insert (STLport's insert_unique: a name already entered
        // keeps its event).
        self->m_events.emplace(node->descriptionHash(), static_cast<ChatterObjEvent*>(node));
    }
    return true;
}

// MA 0x000d2140 ChatterBox::BuildEventMap
void ChatterBox::buildEventMap() {
    m_events.clear(); // MA 0x002159e0
    DBNode* root = m_db.root();
    if (root == nullptr)
        return;
    for (DBNode* c = root->child(); c != nullptr;) {
        DBNode* next = c->sibling();
        if (!DBNode::traversePostOrder(c, reinterpret_cast<std::uintptr_t>(this), &registerEvent, nullptr))
            return;
        c = next;
    }
    registerEvent(root, reinterpret_cast<std::uintptr_t>(this));
}

// MA 0x000d1410 (ChatterBox::EnumEventNamesA)
void ChatterBox::enumEventNamesA(EventChoiceSink& sink, std::uintptr_t context, bool addNone) const {
    enumEventNames(sink, context, addNone, true);
}

// MA 0x000d14c0 (ChatterBox::EnumEventNamesB)
void ChatterBox::enumEventNamesB(EventChoiceSink& sink, std::uintptr_t context, bool addNone) const {
    enumEventNames(sink, context, addNone, false);
}

void ChatterBox::enumEventNames(EventChoiceSink& sink, std::uintptr_t context, bool addNone,
                                bool slot2) const {
    DBNode* root = m_db.root();
    if (root == nullptr)
        return;
    ChoiceWalk w{&sink, context, slot2};
    if (addNone) {
        if (slot2)
            sink.addChoice2(context, "<none>", 0);
        else
            sink.addChoice1(context, "<none>", 0);
    }
    for (DBNode* c = root->child(); c != nullptr;) {
        DBNode* next = c->sibling();
        if (!DBNode::traversePostOrder(c, reinterpret_cast<std::uintptr_t>(&w), &addEventChoiceCB, nullptr))
            return;
        c = next;
    }
    addEventChoiceCB(root, reinterpret_cast<std::uintptr_t>(&w));
}

// --- Localisation ----------------------------------------------------------------------

// MA 0x000d1220 Path::StripLastDirectory
std::string stripLastDirectory(std::string_view directory) {
    std::string out(directory);
    if (out.empty())
        return "\\";
    if (out.back() == '\\')
        out.pop_back();
    if (const auto slash = out.rfind('\\'); slash != std::string::npos)
        out.resize(slash + 1);
    return out;
}

// MA 0x000d2240 ChatterBox::LocalizeWavCallback
bool ChatterBox::localizeWavCallback(DBNode* node, std::uintptr_t languageName) {
    if (!node->isKindOf(ChatterObjWav::staticClassId()))
        return true;
    auto* wav = static_cast<ChatterObjWav*>(node);
    if (!wav->localized())
        return true;
    // _splitpath, the directory without its last folder, then
    // "%s%s%s\%s%s" (drive, directory, language, name, extension). The
    // original's buffers (260 bytes) never fill with the retail paths.
    const SplitPath parts = splitPath(wav->path());
    std::string path = parts.drive;
    path += stripLastDirectory(parts.dir);
    path += reinterpret_cast<const char*>(languageName);
    path += '\\';
    path += parts.fname;
    path += parts.ext;
    wav->setPath(std::move(path));
    return true;
}

// MA 0x000d2310 ChatterBox::LocalizeWavPaths
bool ChatterBox::localizeWavPaths(int language) {
    DBNode* root = m_db.root();
    if (root != nullptr) {
        const char* name = languageNameOfCode(language);
        DBNode::traversePreOrder(root, reinterpret_cast<std::uintptr_t>(name), &localizeWavCallback,
                                 nullptr); // MA 0x000229c0
    }
    return true;
}

// MA 0x00182de0 ChatterBox::GetVoiceTypeForEvent
std::int32_t ChatterBox::voiceTypeForEvent(const DBNode* event) {
    const std::uint32_t id = event->classId(); // slot 2
    if (id == ChatterObject3DMixEvent::staticClassId())
        return 3;
    return id == ChatterObject3DEvent::staticClassId() ? 2 : 1;
}

} // namespace ma::game
