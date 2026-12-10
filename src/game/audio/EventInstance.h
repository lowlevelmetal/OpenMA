#pragma once

// EventInstance (vtable 0x311088, 1 slot, 0x34 bytes; audio map 4.3-4.5): a
// sound event playing, made by the ChatterBox for each PlayEvent and kept in
// its list until it ends. Its constructor plays the event's waves at once
// (StartChildren: all of them, or one picked with the C runtime's rand());
// each wave becomes a ChatterSample on a pooled voice or a stream. Every game
// frame (ChatterBox::update) the instance starts the samples whose start time
// has come, follows its owner entity with the 3D voices, and drops the
// samples that ended, starting their waves' own children; it ends when no
// sample is left or its maximum duration has passed.
//
// The instance follows an entity by its UID, looked up in the level library
// every frame: an entity gone (or no longer a corporal) stops the samples.
// Allocated from the heap "ChatterBox\Event" by the ChatterBox.

#include "core/Vector.h"

#include <cstdint>
#include <vector>

namespace ma::engine {
class DBNode;
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class ChatterObjEvent;
class ChatterObjWav;
class ChatterSample;

class EventInstance {
public:
    // MA 0x00183cc0 EventInstance::EventInstance(event, owner): the owner's
    // UID (none without an owner), no position, not listener-relative; the
    // start time is the game time as a float, the maximum duration the
    // event's; then StartChildren(event, its Random Select).
    EventInstance(ChatterObjEvent* event, engine::MoeEntity* owner);
    // MA 0x00183c20 EventInstance::EventInstance(event, position): as above
    // at a fixed position, without an owner.
    EventInstance(ChatterObjEvent* event, const Vec3& position);
    // slot 0: MA 0x00183280 (deleting), MA 0x001831f0 (the body): the samples
    // cleared (MA 0x00182ff0).
    virtual ~EventInstance();
    EventInstance(const EventInstance&) = delete;
    EventInstance& operator=(const EventInstance&) = delete;

    // MA 0x00182e50 EventInstance::SetVolumeScale: each sample's.
    void setVolumeScale(float scale);
    // MA 0x00182e80 EventInstance::Stop: each voice stopped; each stream
    // stopped, or faded out over the sample's fade and then stopped. The
    // samples stay until they report the end (update).
    void stop();
    // MA 0x00182f70 (unnamed; OpenMA: RemoveSample): the first entry of the
    // sample taken out of the list; false when it is not there.
    bool removeSample(ChatterSample* sample);
    // MA 0x00182ff0 (unnamed; OpenMA: ClearSamples): each sample detached from
    // its voice and stream (their slot 2) and deleted; the list emptied.
    void clearSamples();
    // MA 0x00183240 EventInstance::AddSample (the list's push_back)
    void addSample(ChatterSample* sample);
    // MA 0x001832a0 EventInstance::PlayWav: a sample for the wave (audio map
    // 4.4). False when nothing plays, and also for a streamed wave that does
    // (original quirk).
    bool playWav(ChatterObjWav* wav);
    // MA 0x00183750 EventInstance::StartChildren(node, randomSelect): every
    // wave child played and every event child started with its own Random
    // Select; or, random, one wave-or-event child picked with rand() % count
    // (a picked event with Random Select picks again among its children).
    void startChildren(engine::DBNode* node, bool randomSelect);
    // MA 0x00183880 EventInstance::Update: true when the instance is over.
    bool update();

    ChatterObjEvent* event() const { return m_event; }
    std::uint32_t handle() const { return m_handle; }
    void setHandle(std::uint32_t handle) { m_handle = handle; }
    std::uint32_t ownerUid() const { return m_ownerUid; }
    const Vec3& position() const { return m_position; }
    bool listenerRelative() const { return m_listenerRelative; }
    float maxDuration() const { return m_maxDuration; }
    float startTime() const { return m_startTime; }
    const std::vector<ChatterSample*>& samples() const { return m_samples; }

private:
    std::vector<ChatterSample*> m_samples; // +0x04..+0x0c (owned)
    ChatterObjEvent* m_event = nullptr;    // +0x10
    std::uint32_t m_handle = 0;            // +0x14 (set by the ChatterBox)
    std::uint32_t m_ownerUid = 0;          // +0x18 the owner entity's UID (0: none)
    Vec3 m_position;                       // +0x1c the fixed position
    bool m_listenerRelative = false;       // +0x28 (positioned on the listener; nothing sets it)
    float m_maxDuration = 0.0f;            // +0x2c the event's Maximum Duration
    float m_startTime = 0.0f;              // +0x30 the game time at the start (s)
};

} // namespace ma::game
