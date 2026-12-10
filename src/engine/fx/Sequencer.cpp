#include "engine/fx/Sequencer.h"

#include "core/Log.h"
#include "engine/core/Memory.h"
#include "engine/fx/Controller.h"
#include "engine/fx/Emitter.h"
#include "engine/fx/Manager.h"
#include "engine/fx/SequencerInterfaces.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Sphere.h"
#include "vfs/FileManager.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <bit>

namespace ma::engine::mgfx {
namespace {

// The "mgFX\Sequencer" heap (MA 0x003683fc).
mem::Heap* g_sequencerHeap = nullptr;

// 1.3f (MA 0x002ecd18, 0x3fa66666): the owner's bounding sphere is the
// largest emitter radius times this.
constexpr float kBoundsGrowth = std::bit_cast<float>(0x3fa66666u);

// OpenMA: how deep events fired by tracks may nest.
constexpr std::int32_t kMaxEventDepth = 256;

// QueryInterface(0x300) (slot 0; the id passed by address, as RunTrack
// does): the object's parameter interface. OpenMA: null for a null object
// (see ~Sequencer).
template <typename T>
ParameterInterface* parameterInterfaceOf(T* object) {
    if (object == nullptr)
        return nullptr;
    const std::uint32_t id = iid::kParameters;
    void* out = nullptr;
    object->queryInterface(&id, &out);
    return static_cast<ParameterInterface*>(out);
}

} // namespace

// MA 0x0005e6b0 Sequencer::Sequencer
Sequencer::Sequencer(Manager* manager) : m_manager(manager) {
    m_transform.setIdentityEuler(); // MA 0x001f56a0
}

// MA 0x0005e820 Sequencer::~Sequencer (with the scalar deleting destructor,
// MA 0x0005f120)
Sequencer::~Sequencer() {
    // OpenMA: the lists hold null for a type whose module slot is empty.
    for (Emitter* emitter : m_emitters)
        if (emitter != nullptr)
            emitter->destroy(); // slot 2
    for (ControllerSlot& slot : m_controllers)
        if (slot.controller != nullptr)
            slot.controller->destroy(); // slot 4
    for (engine::SceneNode* model : m_models) {
        if (model != nullptr)
            model->destroyTree(); // slot 4
    }
    for (mgMaterialBase* material : m_materials) {
        if (material != nullptr)
            material->release(); // slot 14
    }
}

void* Sequencer::operator new(std::size_t size) {
    mem::createHeapOnce(g_sequencerHeap, 0x7fffffff, "mgFX\\Sequencer", mem::kHeapUsePools);
    // OpenMA: the memory is the C++ allocator's; the heap is an accounting
    // category (engine/core/Memory.h).
    return ::operator new(size);
}

void Sequencer::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// --- Loading and cloning ---------------------------------------------------------------

// MA 0x0005fd70 Sequencer::Load
void Sequencer::load(vfs::StreamIO& in) {
    const std::uint32_t size = in.size();
    const std::uint32_t at = in.tell();
    std::vector<std::byte> bytes(size > at ? size - at : 0);
    if (!bytes.empty() && in.read(bytes) != bytes.size())
        bytes.clear(); // a stream that does not read gives no version
    load(bytes);
}

// MA 0x0005fd70 Sequencer::Load with MA 0x0005f820 Sequencer::LoadChunk
void Sequencer::load(std::span<const std::byte> file) {
    m_clock.reset(); // MA 0x0005fe40
    std::string error;
    const auto cfx = fmt::readCfx(file, &error);
    if (!cfx) {
        // The original returns quietly on another version (and reads past
        // the malformed chunks fmt refuses).
        log::warn("fx: {}: {}", m_directory, error);
        return;
    }
    ChunkCursor cursor;
    for (const fmt::CfxChunk& chunk : cfx->chunks)
        loadChunk(*cfx, chunk, cursor);
    // The input slots: uninitialised memory in the original, zeros here.
    if (cursor.slotCount != 0)
        m_slots.assign(cursor.slotCount, 0.0f);
    triggerEvent(kEventStart);
}

// MA 0x0005f820 Sequencer::LoadChunk
void Sequencer::loadChunk(const fmt::CfxFile& file, const fmt::CfxChunk& chunk, ChunkCursor& cursor) {
    switch (chunk.type) {
    case fmt::cfx::kControllers:
        for (std::uint32_t i = 0; i < chunk.size >> 2; ++i) {
            const fmt::CfxObjectType& record = file.controllers[cursor.controller++];
            Controller* controller = nullptr; // OpenMA: the original's output is not initialised
            if (m_manager != nullptr)
                m_manager->createController(this, static_cast<std::uint8_t>(record.module), record.type,
                                            &controller);
            m_controllerTypes.push_back({record.module, record.type});
            addControllerSlot(controller);
        }
        break;
    case fmt::cfx::kEmitters:
        for (std::uint32_t i = 0; i < chunk.size >> 2; ++i) {
            const fmt::CfxObjectType& record = file.emitters[cursor.emitter++];
            Emitter* emitter = nullptr; // OpenMA: as above
            if (m_manager != nullptr)
                m_manager->createEmitter(this, static_cast<std::uint8_t>(record.module), record.type,
                                         &emitter);
            m_emitterTypes.push_back({record.module, record.type});
            m_emitters.push_back(emitter);
        }
        break;
    case fmt::cfx::kTimedEvents:
        for (std::uint32_t i = 0; i < chunk.size >> 3; ++i) {
            const fmt::CfxTimedEvent& record = file.timedEvents[cursor.timedEvent++];
            m_timedEventRecords.push_back({record.eventId, record.timeMs});
            m_timedEvents.push_back({record.timeMs, record.eventId, false});
        }
        break;
    case fmt::cfx::kParamList: {
        const std::vector<fmt::CfxParam>& list = file.paramLists[cursor.paramList++];
        for (const fmt::CfxParam& param : list) {
            if (param.kind == 2) // +0x1c4: one more than the largest slot
                cursor.slotCount = std::max<std::uint32_t>(param.index + 1u, cursor.slotCount);
        }
        m_paramLists.push_back(list);
        break;
    }
    case fmt::cfx::kTrack:
        m_tracks.push_back(file.tracks[cursor.track++]);
        break;
    case fmt::cfx::kStrings:
        // fmt gives every table's names in one list; the original appends
        // each table's as it reads it, which ends the same.
        if (!cursor.stringsTaken) {
            m_strings.insert(m_strings.end(), file.strings.begin(), file.strings.end());
            cursor.stringsTaken = true;
        }
        // The caches, one entry per name (MA 0x00053790 and 0x0005e010, the
        // vectors' resize with null entries).
        m_models.resize(m_strings.size(), nullptr);
        m_materials.resize(m_strings.size(), nullptr);
        break;
    default: // the load stops (fmt stops after this chunk)
        break;
    }
}

// MA 0x0005f1d0 Sequencer::CloneFrom
void Sequencer::cloneFrom(const Sequencer& proto) {
    m_controllerTypes.reserve(proto.m_controllerTypes.size());
    m_controllers.reserve(proto.m_controllerTypes.size());
    for (const ObjectType& type : proto.m_controllerTypes) {
        m_controllerTypes.push_back(type);
        Controller* controller = nullptr; // OpenMA: the original reuses an argument's slot
        if (m_manager != nullptr)
            m_manager->createController(this, static_cast<std::uint8_t>(type.module),
                                        static_cast<std::uint16_t>(type.type), &controller);
        addControllerSlot(controller);
    }
    m_emitterTypes.reserve(proto.m_emitterTypes.size());
    m_emitters.reserve(proto.m_emitterTypes.size());
    for (const ObjectType& type : proto.m_emitterTypes) {
        m_emitterTypes.push_back(type);
        Emitter* emitter = nullptr;
        if (m_manager != nullptr)
            m_manager->createEmitter(this, static_cast<std::uint8_t>(type.module),
                                     static_cast<std::uint16_t>(type.type), &emitter);
        m_emitters.push_back(emitter);
    }
    m_timedEventRecords.reserve(proto.m_timedEventRecords.size());
    m_timedEvents.reserve(proto.m_timedEventRecords.size());
    for (const TimedEventRecord& record : proto.m_timedEventRecords) {
        m_timedEventRecords.push_back(record);
        m_timedEvents.push_back({record.timeMs, record.eventId, false});
    }
    m_paramLists = proto.m_paramLists; // deep copies
    m_tracks = proto.m_tracks;
    m_strings = proto.m_strings; // the table copied and its names rebased
    m_models.reserve(proto.m_models.size());
    for (engine::SceneNode* model : proto.m_models)
        m_models.push_back(model != nullptr ? model->cloneTree() : nullptr); // slot 7
    m_materials.reserve(proto.m_materials.size());
    for (mgMaterialBase* material : proto.m_materials) {
        m_materials.push_back(material);
        if (material != nullptr)
            material->addRef(); // slot 13
    }
    m_holder = proto.m_holder;
    m_owner = proto.m_owner;
    m_directory = proto.m_directory;
    if (!proto.m_slots.empty())
        m_slots.assign(proto.m_slots.size(), 0.0f); // uninitialised in the original
    for (SequencerListener* listener : m_listeners)
        listener->onSequencerEvent(static_cast<std::int32_t>(kEventStart), 0, 0, 0);
    for (const fmt::CfxTrack& track : m_tracks) {
        if (track.eventId == kEventStart) {
            runTrack(track);
            break;
        }
    }
}

// --- Running -------------------------------------------------------------------------

// MA 0x0005cf20 Sequencer::Start
void Sequencer::start() {
    const Clock::State was = m_clock.state();
    m_clock.reset();
    m_clock.start();
    if (was != Clock::kRunning && m_manager != nullptr)
        m_manager->relinkSequencer(this); // MA 0x0005cd20
}

// MA 0x0005e3d0 Sequencer::TriggerEvent
void Sequencer::triggerEvent(std::uint32_t event) {
    if (m_eventDepth >= kMaxEventDepth) // OpenMA (the header says why)
        return;
    ++m_eventDepth;
    for (SequencerListener* listener : m_listeners)
        listener->onSequencerEvent(static_cast<std::int32_t>(event), 0, 0, 0); // slot 0
    for (const fmt::CfxTrack& track : m_tracks) {
        if (track.eventId == event) {
            runTrack(track);
            break;
        }
    }
    if (event == kEventStop) {
        for (Emitter* emitter : m_emitters)
            if (emitter != nullptr) // OpenMA: see ~Sequencer
                emitter->stop();    // slot 7
        m_stopping = true;
    }
    --m_eventDepth;
}

// MA 0x0005ee60 Sequencer::Update
bool Sequencer::update() {
    if (m_clock.state() != Clock::kRunning)
        return true;
    bool finished = m_stopping;
    m_clock.update();    // MA 0x0005fe60
    updateTimedEvents(); // MA 0x0005e450
    updateControllers(); // MA 0x0005d040
    const std::uint32_t elapsed = m_clock.elapsedMs();
    for (Emitter* emitter : m_emitters) {
        if (emitter == nullptr) // OpenMA: see ~Sequencer
            continue;
        emitter->update(elapsed);              // slot 10
        if (m_stopping && !emitter->isEmpty()) // slot 4
            finished = false;
    }
    m_finished = finished;
    if (m_owner != nullptr) {
        const float radius = maxEmitterRadius(); // MA 0x0005cfb0, stored as a float
        BoundingVolume* volume = m_owner->volume();
        if (volume != nullptr && volume->bounds().radius < radius) { // OpenMA: the original has no null test
            // The original calls the volume's slot 3 (its kind) here and
            // drops the answer; it then writes both spheres of a
            // SphereVolume whatever the kind.
            const VolumeKind kind = volume->kind();
            m_owner->markDirty(); // MA 0x0004c540
            Sphere sphere;
            sphere.set(Vec3{0.0f, 0.0f, 0.0f}, static_cast<float>(static_cast<X87>(radius) * kBoundsGrowth));
            // The local sphere (+0x14) and the world sphere (+0x04). OpenMA:
            // only a sphere volume (the effect node's) is written; another
            // kind would be overwritten as if it were one.
            if (kind == VolumeKind::Sphere)
                static_cast<SphereVolume&>(*volume) = SphereVolume(sphere);
        }
    }
    return !finished;
}

// MA 0x0005e450 Sequencer::UpdateTimedEvents
void Sequencer::updateTimedEvents() {
    const std::uint32_t elapsed = m_clock.elapsedMs();
    for (std::size_t i = 0; i < m_timedEvents.size(); ++i) {
        if (!m_timedEvents[i].fired && m_timedEvents[i].timeMs <= elapsed) {
            triggerEvent(m_timedEvents[i].eventId);
            m_timedEvents[i].fired = true;
        }
    }
}

// MA 0x0005d040 Sequencer::UpdateControllers
void Sequencer::updateControllers() {
    float value = 0.0f;
    for (ControllerSlot& slot : m_controllers) {
        if (slot.bindings.empty())
            continue;
        // The u32 converted with the +2^32 fix for "negative" values (exact
        // in X87), then rounded to the float argument.
        const auto t = static_cast<float>(static_cast<X87>(m_clock.elapsedMs()));
        // OpenMA: a slot without a controller (see ~Sequencer) gives 0.
        value =
            slot.controller != nullptr ? static_cast<float>(slot.controller->evaluate(t)) : 0.0f; // slot 5
        for (const ControllerSlot::Binding& binding : slot.bindings)
            binding.target->setParameter(binding.parameter, &value); // slot 2
    }
}

// MA 0x0005d010 Sequencer::Render
void Sequencer::render() {
    if (m_clock.state() != Clock::kRunning)
        return;
    for (Emitter* emitter : m_emitters)
        if (emitter != nullptr) // OpenMA: see ~Sequencer
            emitter->render();  // slot 9
}

// --- Events, tracks and parameters -----------------------------------------------------

// MA 0x0005e120 Sequencer::RunTrack
void Sequencer::runTrack(const fmt::CfxTrack& track) {
    for (const fmt::CfxAction& action : track.actions) {
        if (action.action == 0) {
            ParameterInterface* target = nullptr;
            if (action.targetIsController == 0) {
                // OpenMA: an index out of range does nothing (the original
                // reads past the vector).
                if (action.index < m_emitters.size())
                    target = parameterInterfaceOf(m_emitters[action.index]); // slot 0
            } else if (action.index < m_controllers.size()) {
                target = parameterInterfaceOf(m_controllers[action.index].controller); // slot 0
            }
            if (target != nullptr)
                applyParamList(action.paramList, target);
        } else if (action.action == 1) {
            triggerEvent(action.index);
        }
    }
}

// MA 0x0005e060 Sequencer::ApplyParamList
void Sequencer::applyParamList(std::uint32_t list, ParameterInterface* target) {
    if (list >= m_paramLists.size())
        return;
    const std::vector<fmt::CfxParam>& entries = m_paramLists[list];
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const fmt::CfxParam& param = entries[i];
        switch (param.kind) {
        case 0:
            target->setParameter(param.param, &param.value); // slot 2
            break;
        case 1:
            bindController(target, param.param, param.index);
            break;
        case 2: {
            // OpenMA: an index past the slots does nothing (the slot count
            // covers every index of the file, so only a hand-made call can).
            if (m_slots.empty() || param.index >= m_slots.size())
                break;
            const float& slot = m_slots[param.index];
            const auto count = static_cast<X87>(static_cast<std::uint32_t>(m_slots.size()));
            if (count > static_cast<X87>(slot)) // ordered: a NaN slot is not set
                target->setParameter(param.param, &slot);
            break;
        }
        default:
            break;
        }
    }
}

// MA 0x0005df90 Sequencer::BindController
void Sequencer::bindController(ParameterInterface* target, std::uint32_t parameter,
                               std::uint32_t controllerIndex) {
    if (!target->bindController(parameter, controllerIndex)) // slot 3
        return;
    if (controllerIndex >= m_controllers.size()) // OpenMA: the original writes past the vector
        return;
    m_controllers[controllerIndex].bindings.push_back({target, parameter});
}

// MA 0x0005f140 Sequencer::AddControllerSlot
void Sequencer::addControllerSlot(Controller* controller) {
    ControllerSlot slot;
    slot.controller = controller;
    m_controllers.push_back(std::move(slot));
}

// --- What the emitters ask for -----------------------------------------------------------

bool Sequencer::pushDirectory() {
    vfs::FileManager* files = m_manager != nullptr ? m_manager->fileManager() : nullptr;
    if (files == nullptr)
        return false;
    files->currentDirectory().push(m_directory); // MA 0x00028f70 Path::PushDir
    return true;
}

void Sequencer::popDirectory() {
    if (vfs::FileManager* files = m_manager != nullptr ? m_manager->fileManager() : nullptr)
        files->currentDirectory().pop(); // MA 0x00028e00 Path::PopDir
}

// MA 0x0005d0d0 Sequencer::GetModel
engine::SceneNode* Sequencer::getModel(std::int32_t index, SceneMgr* scene) {
    if (index < 0 || static_cast<std::size_t>(index) >= m_models.size()) // OpenMA
        return nullptr;
    if (engine::SceneNode* cached = m_models[static_cast<std::size_t>(index)])
        return cached;
    const std::string& name = m_strings[static_cast<std::size_t>(index)];
    const bool pushed = pushDirectory();
    engine::SceneNode* model = nullptr;
    if (scene != nullptr)                     // OpenMA: the original has no test
        scene->loadNodeFile(name, &model, 1); // MA 0x0004b620
    if (pushed)
        popDirectory();
    m_models[static_cast<std::size_t>(index)] = model;
    return model;
}

// MA 0x0005d130 Sequencer::GetMaterial
mgMaterialBase* Sequencer::getMaterial(std::int32_t index, mgRenderer* renderer) {
    if (index < 0 || static_cast<std::size_t>(index) >= m_materials.size()) // OpenMA
        return nullptr;
    mgMaterialBase* material = m_materials[static_cast<std::size_t>(index)];
    if (material == nullptr) {
        const std::string& name = m_strings[static_cast<std::size_t>(index)];
        const bool pushed = pushDirectory();
        if (renderer == nullptr || !renderer->findMaterial(name.c_str(), &material)) // slot 14
            material = nullptr;
        if (pushed)
            popDirectory();
        m_materials[static_cast<std::size_t>(index)] = material;
    }
    if (material != nullptr)
        material->addRef(); // slot 13
    return material;
}

// MA 0x0005cf90 Sequencer::GetEmitter
Emitter* Sequencer::getEmitter(std::int32_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= m_emitters.size()) // OpenMA
        return nullptr;
    return m_emitters[static_cast<std::size_t>(index)];
}

// MA 0x0005cfa0 Sequencer::GetController
Controller* Sequencer::getController(std::int32_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= m_controllers.size()) // OpenMA
        return nullptr;
    return m_controllers[static_cast<std::size_t>(index)].controller;
}

// MA 0x0005cfb0 Sequencer::GetMaxEmitterRadius
float Sequencer::maxEmitterRadius() const {
    float largest = 0.0f;
    for (Emitter* emitter : m_emitters) {
        // The original reads the radius (slot 3, a plain getter) once and
        // drops it, once to compare and once more to store: one read here.
        if (emitter == nullptr) // OpenMA: see ~Sequencer
            continue;
        const X87 radius = emitter->boundingRadius();
        if (!(radius <= static_cast<X87>(largest)))
            largest = static_cast<float>(radius);
    }
    return largest;
}

} // namespace ma::engine::mgfx
