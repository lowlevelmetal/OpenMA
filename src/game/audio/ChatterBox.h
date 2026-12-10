#pragma once

// The ChatterBox (vtable 0x2fa3c0, 1 slot, 0x68 bytes; the singleton
// 0x387c78; local/re/maps/audio.md 4): the game's sound events. Gameplay
// asks it to play an event by name (PlayEvent, with an owner entity the
// sound follows, or PlayEventAt a fixed position) and gets a handle to stop
// the event, scale its volume or ask whether it still plays. The events are
// the ChatterObjEvent objects of its database (ChatterBoxDB): \Sound\SFX.cbx
// with Music.cbx, MusicB.cbx and MusicC.cbx under its root, loaded by the
// World (World::LoadGlobalLibraries), whose voice waves are then moved to the
// language's folder (LocalizeWavPaths) and whose events are entered in a
// map by the CRC of their lower-cased name (BuildEventMap).
//
// Every playing event is an EventInstance in the ChatterBox's list; Update
// (once per game frame, from the App's loops) updates each and deletes those
// that ended. All the instances of one PlayEvent share its handle; handles
// count up from 1 and skip 0.

#include "core/Vector.h"
#include "engine/core/ObjectDB.h"

#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class ChatterObjEvent;
class EventInstance;

// ChatterBoxDB (vtable 0x2fa390, 9 slots, 0x40 bytes, at ChatterBox+0x24):
// the DBNode database (DBNodeDB, unit E01) of the sound objects; every slot
// is DBNodeDB's but the destructor.
class ChatterBoxDB : public engine::DBNodeDB {
public:
    // MA 0x000d11a0 ChatterBoxDB::ChatterBoxDB: DBNodeDB's, then the stream
    // type HashName("ChatterBox") (MA 0x0002a0a0), that of the .cbx files.
    ChatterBoxDB();
    // MA 0x000d11f0 ChatterBoxDB::~ChatterBoxDB (DBNodeDB's, MA 0x00023600:
    // the tree destroyed), MA 0x000d1270 (deleting).
    ~ChatterBoxDB() override = default;
};

// The editor's choice list that ChatterBox::enumEventNames fills (an object
// of the editor's attribute layer, not ported): its slots 1 and 2 both add a
// choice (the context, the event's name, its hash).
class EventChoiceSink {
public:
    virtual ~EventChoiceSink() = default;
    virtual void addChoice1(std::uintptr_t context, const char* name,
                            std::uint32_t hash) = 0; // slot 1 (+0x04)
    virtual void addChoice2(std::uintptr_t context, const char* name,
                            std::uint32_t hash) = 0; // slot 2 (+0x08)
};

class ChatterBox {
public:
    // MA 0x000d2220 ChatterBox::Get: the singleton, made first (CreateInstance)
    // when there is none.
    static ChatterBox* get();
    // MA 0x000d21a0 ChatterBox::CreateInstance: the singleton deleted and made
    // anew; whether there is one.
    static bool createInstance();
    // MA 0x000d1200 ChatterBox::DestroyInstance (the App's shutdown)
    static void destroyInstance();
    // OpenMA: the singleton when there is one, without making it.
    static ChatterBox* instance();

    // MA 0x000d1fe0 ChatterBox::ChatterBox: no instances, an empty event map
    // (100 buckets, MA 0x000d1d10), the database, the next handle 1.
    ChatterBox();
    // slot 0: MA 0x000d1d80 (deleting), MA 0x000d1a50 ChatterBox::~ChatterBox:
    // StopAll, then the database (its tree destroyed), the map, the list.
    virtual ~ChatterBox();
    ChatterBox(const ChatterBox&) = delete;
    ChatterBox& operator=(const ChatterBox&) = delete;

    // MA 0x000d2060 ChatterBox::PlayEvent(name, owner, walk): the event of
    // that name (its hash without case) played for `owner` (null: none, a 2D
    // or menu sound); its handle, or 0 when no event has the name. Every
    // retail call passes walk = false.
    std::uint32_t playEvent(std::string_view name, engine::MoeEntity* owner, bool walk);
    // MA 0x000d20d0 ChatterBox::PlayEventAt(name, position, walk): at a fixed
    // world position.
    std::uint32_t playEventAt(std::string_view name, const Vec3& position, bool walk);
    // MA 0x000d1da0 ChatterBox::PlayEventObject(event, owner, walk): an
    // instance of the event under the next handle; with `walk`, an instance
    // of every event below it (post-order, MA 0x000d1cc0) and then of the
    // event itself, all with the handle. The handle is returned and the
    // counter moved on (1 after wrapping to 0).
    std::uint32_t playEventObject(ChatterObjEvent* event, engine::MoeEntity* owner, bool walk);
    // MA 0x000d1e90 ChatterBox::PlayEventObjectAt(event, position, walk)
    std::uint32_t playEventObjectAt(ChatterObjEvent* event, const Vec3& position, bool walk);
    // MA 0x000d1ae0 ChatterBox::NewInstanceForOwner, MA 0x000d1bd0
    // ChatterBox::NewInstanceAtPosition: an instance (heap "ChatterBox\Event";
    // its constructor starts the waves) given the handle and appended to the
    // list. True.
    bool newInstanceForOwner(ChatterObjEvent* event, engine::MoeEntity* owner, std::uint32_t handle);
    bool newInstanceAtPosition(ChatterObjEvent* event, const Vec3& position, std::uint32_t handle);

    // MA 0x000d1290 ChatterBox::StopEvent: the first instance with the handle
    // stopped (EventInstance::Stop).
    void stopEvent(std::uint32_t handle);
    // MA 0x000d12c0 ChatterBox::SetEventVolumeScale: the first instance with
    // the handle scaled.
    void setEventVolumeScale(std::uint32_t handle, float scale);
    // MA 0x000d12f0 ChatterBox::IsEventPlaying: whether an instance has the
    // handle.
    bool isEventPlaying(std::uint32_t handle) const;
    // MA 0x000d13a0 ChatterBox::Update: each instance updated in list order;
    // one that is over deleted and erased (the walk stays in place). Fetches
    // the frame table (FrameHashTable::Get) before and after, as the
    // original's profiling hooks.
    void update();
    // MA 0x000d15d0 ChatterBox::StopAll: every instance deleted at once, the
    // list emptied.
    void stopAll();

    // MA 0x000d1620 ChatterBox::GetEventName: the name of the event with the
    // hash, "" when there is none.
    const char* eventName(std::uint32_t hash) const;
    // MA 0x000d1670 ChatterBox::HasEvent
    bool hasEvent(std::string_view name) const;
    // MA 0x000d1410 (named ChatterBox::EnumEventNamesA) and MA 0x000d14c0
    // (EnumEventNamesB; objects map 3.2: AddSoundEventChoices): the editor's
    // sound-event choices: "<none>" (hash 0) first when `addNone`, then the
    // name and hash of every event of the database, each root child's
    // subtree in post-order (MA 0x000d1320, MA 0x000d1360) and the root last.
    // A adds through the sink's slot 2, B through its slot 1.
    void enumEventNamesA(EventChoiceSink& sink, std::uintptr_t context, bool addNone) const;
    void enumEventNamesB(EventChoiceSink& sink, std::uintptr_t context, bool addNone) const;

    // MA 0x000d2140 ChatterBox::BuildEventMap: the map cleared, then every
    // event of the database entered (RegisterEvent), each root child's
    // subtree in post-order and the root last; the first event of a name
    // keeps it.
    void buildEventMap();
    // MA 0x000d2310 ChatterBox::LocalizeWavPaths(language): every localized
    // wave of the database (pre-order from the root) moved to the language's
    // folder (MA 0x00201200 GetLanguageName of the code: 1 English, 2
    // Japanese, 3 German, 4 French). True.
    bool localizeWavPaths(int language);
    // MA 0x00182de0 ChatterBox::GetVoiceTypeForEvent: the voice kind an
    // event's waves get, by its exact class: 3D Mix 3, 3D 2, any other 1.
    static std::int32_t voiceTypeForEvent(const engine::DBNode* event);

    // The database (+0x24) and the loaded tree's root (+0x50).
    ChatterBoxDB& database() { return m_db; }
    engine::DBNode* root() const { return m_db.root(); }
    const std::vector<EventInstance*>& instances() const { return m_instances; }
    std::uint32_t nextHandle() const { return m_nextHandle; }
    std::size_t eventCount() const { return m_events.size(); }
    // The event of a name hash (the map's lookup), null when none.
    ChatterObjEvent* findEvent(std::uint32_t hash) const;

private:
    // MA 0x000d1f90 ChatterBox::RegisterEvent (a tree-walk visitor; the
    // argument is the ChatterBox): an event entered under its name's hash
    // (the map grown first, MA 0x000d18d0; MA 0x000d1850 EventMap::Insert
    // keeps an entry already there). True.
    static bool registerEvent(engine::DBNode* node, std::uintptr_t chatter);
    // MA 0x000d1cc0 (unnamed; OpenMA: NewInstanceCB): PlayEventObject's
    // visitor: an instance of every event met.
    static bool newInstanceCB(engine::DBNode* node, std::uintptr_t context);
    // MA 0x000d2240 ChatterBox::LocalizeWavCallback (the argument is the
    // language's name)
    static bool localizeWavCallback(engine::DBNode* node, std::uintptr_t languageName);
    void enumEventNames(EventChoiceSink& sink, std::uintptr_t context, bool addNone, bool slot2) const;

    std::vector<EventInstance*> m_instances; // +0x04..+0x0c (owned)
    // +0x10: hash_map<uint32 name hash, event> (100 buckets). Only looked up.
    std::unordered_map<std::uint32_t, ChatterObjEvent*> m_events;
    ChatterBoxDB m_db;              // +0x24 (0x40 bytes; its root at +0x50)
    std::uint32_t m_nextHandle = 1; // +0x64
};

// MA 0x000d1220 Path::StripLastDirectory: a directory path ("\a\b\c\")
// without its last directory ("\a\b\"); an empty path becomes "\".
std::string stripLastDirectory(std::string_view directory);

} // namespace ma::game
