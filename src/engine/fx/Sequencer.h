#pragma once

// An effect instance's script runner (mgFX::Sequencer, vtable 0x2ecd14, one
// slot, 0x270 bytes; local/re/maps/fx.md 2, 4). A sequencer is what an
// effect file (.cfx) becomes: the controllers and emitters the file names
// (made by the manager's modules, unit E12), its parameter lists, its
// tracks (actions run when an event fires), its timed events and its string
// table (the .mat and .node files the emitters load), with a clock.
//
// Events: 0 when loaded or cloned (track 0 sets everything up), 1 when the
// effect node's world transform changes, 2 to stop (the emitters stop
// emitting; the sequencer finishes once every emitter is empty), others for
// the game (200/201 start and stop moving). Each event is told to the
// listeners first, then runs the first track of its id.
//
// Prototypes are loaded once per file (Manager::loadSequencer, which already
// creates the objects and runs track 0); every effect spawned clones one
// (cloneFrom). The effect scene node (mgFX::SceneNode, unit E12) owns its
// sequencer, copies its world position and transform into it and draws it.
//
// The .cfx framing is fmt's (fmt/EffectFile.h, the reading half of MA
// 0x0005fd70 and 0x0005f820); what the records do is here. The emitters,
// controllers and modules are unit E12's. The parity record is
// docs/parity/E11-fx-sequencer.md.

#include "core/Math.h"
#include "core/Transform.h"
#include "engine/fx/Clock.h"
#include "fmt/EffectFile.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::vfs {
class StreamIO;
}

namespace ma::engine {
class SceneMgr;
class SceneNode;
class mgMaterialBase;
class mgRenderer;
} // namespace ma::engine

namespace ma::engine::mgfx {

class Controller; // unit E12
class Emitter;    // unit E12
class Manager;
class ParameterInterface;
class SequencerListener;

// The events the engine itself fires (fx.md 2).
inline constexpr std::uint32_t kEventStart = 0;
inline constexpr std::uint32_t kEventTransformChanged = 1;
inline constexpr std::uint32_t kEventStop = 2;

// One controller of a sequencer (0x14 bytes): the controller and the
// parameters its value is pushed into every frame.
struct ControllerSlot {
    // One binding (8 bytes).
    struct Binding {
        ParameterInterface* target = nullptr; // +0x00
        std::uint32_t parameter = 0;          // +0x04
    };

    Controller* controller = nullptr; // +0x00
    // +0x04: AddControllerSlot (MA 0x0005f140) leaves it uninitialised and
    // the copies keep it; nothing reads it. OpenMA: 0.
    std::uint32_t unknown4 = 0;
    std::vector<Binding> bindings; // +0x08
};

// A controller's or an emitter's module and type as the file gives them (8
// bytes: two u16 values widened), kept for the clones.
struct ObjectType {
    std::uint32_t module = 0; // +0x00
    std::uint32_t type = 0;   // +0x04
};

// A timed event (0xc bytes): fires once when the elapsed time reaches it.
struct TimedEvent {
    std::uint32_t timeMs = 0;  // +0x00
    std::uint32_t eventId = 0; // +0x04
    bool fired = false;        // +0x08
};

// The record a timed event is kept as for the clones (8 bytes; note the
// order, the reverse of the file's).
struct TimedEventRecord {
    std::uint32_t eventId = 0; // +0x00
    std::uint32_t timeMs = 0;  // +0x04
};

class Sequencer {
public:
    // MA 0x0005e6b0 Sequencer::Sequencer: everything empty or zero, no
    // directory, the transform the identity in Euler form, the clock
    // constructed (stopped at the game time), the manager kept.
    explicit Sequencer(Manager* manager);
    // slot 0 MA 0x0005f120 Sequencer::`scalar deleting dtor', MA 0x0005e820
    // Sequencer::~Sequencer: each emitter destroyed (its slot 2), then each
    // controller (its slot 4), then each cached model (SceneNode slot 4) and
    // material (released, slot 14). It does not leave the manager's lists
    // (Manager::destroySequencer does that first).
    virtual ~Sequencer();
    Sequencer(const Sequencer&) = delete;
    Sequencer& operator=(const Sequencer&) = delete;

    // The "mgFX\Sequencer" heap (MA 0x003683fc), created on first use with
    // the flag 0x1000 (by Manager::LoadSequencer, MA 0x0005cd70, and
    // mgFX::SceneNode::CopyFrom, MA 0x0020e1e0).
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // --- Loading and cloning --------------------------------------------------------
    // MA 0x0005fd70 Sequencer::Load from the open stream: the clock reset,
    // then the rest of the stream read as a .cfx file (load(bytes)).
    void load(vfs::StreamIO& in);
    // MA 0x0005fd70 Sequencer::Load with MA 0x0005f820 Sequencer::LoadChunk
    // on the file's bytes, after the clock reset (OpenMA: the stream above
    // calls it; tests give bytes). A version other than 0x101 loads nothing.
    // Otherwise every chunk in file order (loadChunk), then the input slots
    // allocated when there are any, then event 0. OpenMA: a file fmt cannot
    // read (a track chunk under 4 bytes, an empty string table: the original
    // reads past them) loads nothing, and a chunk cut short by the end of the
    // file is dropped (the original would read garbage for it).
    void load(std::span<const std::byte> file);
    // MA 0x0005f1d0 Sequencer::CloneFrom: new controllers and emitters of the
    // prototype's types (through the manager), its timed events (none fired),
    // a deep copy of its parameter lists, tracks and strings, its cached
    // models cloned (SceneNode slot 7) and its materials shared (add-ref'd),
    // its owner, holder and directory, as many input slots; then the
    // listeners told event 0 and the first track of event 0 run (not
    // through triggerEvent).
    void cloneFrom(const Sequencer& proto);
    // MA 0x0005cef0 Sequencer::SetDirectory: the folder the file's names
    // resolve in (a 256-character buffer in the original).
    void setDirectory(std::string_view directory) { m_directory.assign(directory); }

    // --- Running -------------------------------------------------------------------
    // MA 0x0005cf20 Sequencer::Start: the clock reset and started; when it
    // was not running before, the manager relinks the sequencer into its
    // running list. The stop flag and the timed events' fired flags stay as
    // they were (a restarted sequencer does not fire its timed events again).
    void start();
    // MA 0x0005ee40 Sequencer::Stop: event 2.
    void stop() { triggerEvent(kEventStop); }
    // MA 0x0005ee50 Sequencer::OnTransformChanged: event 1.
    void onTransformChanged() { triggerEvent(kEventTransformChanged); }
    // MA 0x0005e3d0 Sequencer::TriggerEvent: every listener told (event,
    // 0, 0, 0) in the order they were added; the first track of the event
    // run; for event 2 each emitter's Stop (slot 7) and the stop flag set.
    // OpenMA: tracks firing events recursively give up past 256 levels (the
    // original overflows its stack; no retail file does it).
    void triggerEvent(std::uint32_t event);
    // MA 0x0005ee60 Sequencer::Update, once per game frame by the manager:
    // true (keep) unless the clock runs. Otherwise the clock advanced by the
    // frame step, the timed events, the time-driven controllers, then each
    // emitter's Update (slot 10) with the elapsed milliseconds, in creation
    // order; finished = stopping and every emitter empty (slot 4, asked only
    // while stopping). With an owner node, its bounding sphere grows to
    // 1.3f times the largest emitter radius when that is larger than its
    // radius (both its spheres set, the node marked dirty). Returns
    // !finished.
    bool update();
    // MA 0x0005e450 Sequencer::UpdateTimedEvents: in file order, every event
    // not fired yet whose time is at most the elapsed time (read once) fires
    // (triggerEvent) and is marked fired.
    void updateTimedEvents();
    // MA 0x0005d040 Sequencer::UpdateControllers: for each controller with
    // bindings, its value at float(elapsed ms) (slot 5), rounded to a float,
    // set into every bound parameter in order.
    void updateControllers();
    // MA 0x0005d010 Sequencer::Render: while the clock runs, each emitter's
    // Render (slot 9).
    void render();

    // --- Events, tracks and parameters ---------------------------------------------
    // MA 0x0005df60 Sequencer::AddListener: appended to the listener list.
    void addListener(SequencerListener* listener) { m_listeners.push_back(listener); }
    // MA 0x0005e120 Sequencer::RunTrack: each action in order. Action 0:
    // the target (emitter `index`, or controller `index` when the second
    // byte is set) asked for its parameter interface (QueryInterface 0x300,
    // slot 0) and, when it has one, parameter list `paramList` applied to
    // it. Action 1: event `index` fired. Other actions do nothing.
    void runTrack(const fmt::CfxTrack& track);
    // MA 0x0005e060 Sequencer::ApplyParamList: nothing for a list number out
    // of range (0xffff in seven retail tracks). Each entry in order: kind 0
    // sets the value (slot 2); kind 1 binds controller `index`
    // (bindController); kind 2, when there are input slots, sets slot
    // `index`'s value when float(slot count) > that value (the comparison is
    // the original's: it reads like a bounds check written against the
    // value). Other kinds do nothing.
    void applyParamList(std::uint32_t list, ParameterInterface* target);
    // MA 0x0005df90 Sequencer::BindController: when the target accepts the
    // binding (slot 3), the pair (target, parameter) is appended to
    // controller `controllerIndex`'s bindings.
    void bindController(ParameterInterface* target, std::uint32_t parameter, std::uint32_t controllerIndex);
    // MA 0x0005f140 Sequencer::AddControllerSlot: a slot for the controller,
    // without bindings.
    void addControllerSlot(Controller* controller);

    // --- What the emitters ask for ----------------------------------------------------
    // MA 0x0005d0d0 Sequencer::GetModel: string `index`'s scene node,
    // loaded the first time (the directory pushed, SceneMgr::LoadNodeFile
    // with flag 1, popped) and cached (also when it failed: nullptr is
    // cached and loaded again next time).
    engine::SceneNode* getModel(std::int32_t index, SceneMgr* scene);
    // MA 0x0005d130 Sequencer::GetMaterial: string `index`'s material, found
    // the first time through the renderer (slot 14, the directory pushed)
    // and cached; every call add-refs what it returns (slot 13).
    mgMaterialBase* getMaterial(std::int32_t index, mgRenderer* renderer);
    // MA 0x0005cf90 Sequencer::GetEmitter. OpenMA: nullptr out of range (the
    // original reads past its vector).
    Emitter* getEmitter(std::int32_t index) const;
    // MA 0x0005cfa0 Sequencer::GetController. OpenMA: nullptr out of range.
    Controller* getController(std::int32_t index) const;
    // MA 0x0005d1b0 Sequencer::GetEmitterCount
    std::int32_t emitterCount() const { return static_cast<std::int32_t>(m_emitters.size()); }
    // MA 0x0005cfb0 Sequencer::GetMaxEmitterRadius: the largest emitter
    // bounding radius (slot 3), from 0; a radius replaces the maximum
    // unless it is at most the maximum (so a NaN does).
    float maxEmitterRadius() const;

    // --- Fields -------------------------------------------------------------------
    // MA 0x0005cf10 Sequencer::IsFinished (+0x1bd)
    bool isFinished() const { return m_finished; }
    bool isStopping() const { return m_stopping; }
    // MA 0x0005cf60 Sequencer::SetOwnerNode: the effect node (+0x240).
    void setOwnerNode(engine::SceneNode* node) { m_owner = node; }
    engine::SceneNode* ownerNode() const { return m_owner; }
    // MA 0x0005cf70 Sequencer::SetHolderNode: the node destroyed once the
    // sequencer finishes (+0x244).
    void setHolderNode(engine::SceneNode* node) { m_holder = node; }
    // MA 0x0005cf80 Sequencer::GetHolderNode
    engine::SceneNode* holderNode() const { return m_holder; }

    Manager* manager() const { return m_manager; }
    const Clock& clock() const { return m_clock; }
    const std::string& directory() const { return m_directory; }

    // The render statistics at +0x10..+0x1c (stats()), by index: the
    // point sprites (type 0) and mesh instances (type 0) drawn, the oriented
    // mesh instances drawn (type 2), the live particle nodes (type 1).
    enum class Stat : int { SpritesDrawn = 0, MeshesDrawn = 1, OrientedDrawn = 2, ParticleNodes = 3 };
    // The render statistics the emitters keep (+0x10 sprites, +0x14 mesh
    // instances, +0x18 oriented instances, +0x1c particle nodes).
    std::int32_t* stats() { return m_stats; }
    // The drift ("wind") velocity (+0x20), mgFX::SceneNode::SetDriftVelocity.
    Vec3& drift() { return m_drift; }
    const Vec3& drift() const { return m_drift; }
    // The effect's world position (+0x1c8) and transform (+0x1e0), copied
    // from the effect node by its transform hook (MA 0x0020e910).
    Vec3& position() { return m_position; }
    const Vec3& position() const { return m_position; }
    Transform& transform() { return m_transform; }
    const Transform& transform() const { return m_transform; }
    // The input slots (+0x1c0, count +0x1c4; slots 0-2 get the position).
    std::span<float> slots() { return m_slots; }

    const std::vector<ControllerSlot>& controllers() const { return m_controllers; }
    const std::vector<Emitter*>& emitters() const { return m_emitters; }
    const std::vector<std::vector<fmt::CfxParam>>& paramLists() const { return m_paramLists; }
    const std::vector<fmt::CfxTrack>& tracks() const { return m_tracks; }
    const std::vector<TimedEvent>& timedEvents() const { return m_timedEvents; }
    const std::list<SequencerListener*>& listeners() const { return m_listeners; }
    const std::vector<ObjectType>& controllerTypes() const { return m_controllerTypes; }
    const std::vector<ObjectType>& emitterTypes() const { return m_emitterTypes; }
    const std::vector<TimedEventRecord>& timedEventRecords() const { return m_timedEventRecords; }
    const std::vector<std::string>& strings() const { return m_strings; }
    const std::vector<engine::SceneNode*>& models() const { return m_models; }
    const std::vector<mgMaterialBase*>& materials() const { return m_materials; }

private:
    // The next record of each kind while the chunks are walked.
    struct ChunkCursor {
        std::size_t controller = 0;
        std::size_t emitter = 0;
        std::size_t timedEvent = 0;
        std::size_t paramList = 0;
        std::size_t track = 0;
        bool stringsTaken = false;
        std::uint32_t slotCount = 0; // +0x1c4 while the chunks are read
    };
    // MA 0x0005f820 Sequencer::LoadChunk: what one chunk's records make.
    void loadChunk(const fmt::CfxFile& file, const fmt::CfxChunk& chunk, ChunkCursor& cursor);
    // The directory pushed on the manager's file manager around a load by
    // name (Path::PushDir / PopDir, MA 0x00028f70 / 0x00028e00).
    bool pushDirectory();
    void popDirectory();

    // +0x04..+0x0c: not written by the constructor.
    std::int32_t m_stats[4] = {};                         // +0x10
    Vec3 m_drift;                                         // +0x20
    std::vector<ControllerSlot> m_controllers;            // +0x2c
    std::vector<Emitter*> m_emitters;                     // +0x38
    std::vector<std::vector<fmt::CfxParam>> m_paramLists; // +0x44 {count, entries}
    std::vector<fmt::CfxTrack> m_tracks;                  // +0x50 {event, count, actions}
    std::vector<TimedEvent> m_timedEvents;                // +0x5c
    std::list<SequencerListener*> m_listeners;            // +0x68
    std::vector<ObjectType> m_controllerTypes;            // +0x6c
    std::vector<ObjectType> m_emitterTypes;               // +0x78
    std::vector<TimedEventRecord> m_timedEventRecords;    // +0x84
    std::string m_directory;                              // +0x90 char[256]
    std::vector<std::string> m_strings;                   // +0x190 (the table at +0x19c, its size +0x1a0)
    std::vector<engine::SceneNode*> m_models;                     // +0x1a4
    std::vector<mgMaterialBase*> m_materials;             // +0x1b0
    bool m_stopping = false;                              // +0x1bc
    bool m_finished = false;                              // +0x1bd
    std::vector<float> m_slots;                           // +0x1c0, count +0x1c4
    Vec3 m_position;                                      // +0x1c8
    Transform m_transform;                                // +0x1e0 (its matrix at +0x200)
    engine::SceneNode* m_owner = nullptr;                         // +0x240
    engine::SceneNode* m_holder = nullptr;                        // +0x244
    Clock m_clock;                                        // +0x248
    Manager* m_manager = nullptr;                         // +0x264

    // OpenMA: how deep triggerEvent is in nested track events.
    std::int32_t m_eventDepth = 0;
};

} // namespace ma::engine::mgfx
