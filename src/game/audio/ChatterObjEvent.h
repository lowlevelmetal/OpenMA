#pragma once

// The sound events of the ChatterBox's database (audio map 4.1, objects map
// Appendix B): what gameplay plays by name (ChatterBox::playEvent). An event
// plays its waves (all of them, or one picked at random), starts its nested
// events, and gives every wave its priority, distances, volume and headroom.
//
//   ChatterObjEvent          (vtable 0x310ca8, 0x64 bytes) "Generic Sound Event"
//     ChatterObject2DEvent   (vtable 0x310a10, 0x7c bytes) "2D Sound": speaker levels
//     ChatterObject3DEvent   (vtable 0x3109a4, 0x78 bytes) "3D Sound": positioned
//     ChatterObject3DMixEvent (vtable 0x310780, 0x78 bytes) "3D Mix Buffer": a
//                            positioned submix per entity; no event of the
//                            retail data is one
//     ChatterObjectMusicEvent (vtable 0x310bc0, 0x6c bytes) "Music Event": fades
//
// The kind of voice a wave gets is decided by the class of the event the
// instance was started for (ChatterBox::voiceTypeForEvent). The cone angles,
// outside volume, distance and doppler factors of the 3D kinds and the
// music event's Interruptible are loaded and saved but read by nothing.

#include "game/audio/ChatterObj.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class EventInstance;

class ChatterObjEvent : public ChatterObj {
public:
    // The `Priority` attribute (the voice pools' priorities).
    static constexpr std::int32_t kPriorityLow = 0;
    static constexpr std::int32_t kPriorityMedium = 1;
    static constexpr std::int32_t kPriorityHigh = 2;
    static constexpr std::int32_t kPriorityDedicated = 3;

    // MA 0x00180800 ChatterObjEvent::ChatterObjEvent: ChatterObj's; not
    // random, no auto mute, no maximum duration; flags: bit 0 cleared, bit 4
    // set; priority Medium, distances 1e9 (max, 0x4e6e6b28) and 1 (min), the
    // volume 100, the headroom -6 dB.
    ChatterObjEvent();
    // MA 0x001805f0 ChatterObjEvent::~ChatterObjEvent, MA 0x00180860
    // (deleting; slot 3), and the thunks MA 0x001807e0 (+0xc) and
    // MA 0x001807f0 (+0x10).
    ~ChatterObjEvent() override = default;

    // MA 0x00180880 ChatterObjEvent::Create (heap "ChatterBox\ChatterObj")
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00389310).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x001805e0 ChatterObjEvent::GetRuntimeClass (descriptor 0x34da1c)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x00181090 ChatterObjEvent::LoadProperties:
    // "MaxDuration" (float), "RandomSelect", "Auto Mute" (int32, non-zero),
    // "Priority" (int32), "Max Distance", "Min Distance", "Max Volume",
    // "Headroom" (float), each defaulting to the current value; then DBNode's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x00180a80 ChatterObjEvent::SaveProperties: "Max
    // Distance", "Min Distance", "Max Volume", "Headroom", "MaxDuration"
    // (float), "RandomSelect", "Auto Mute" (their bytes as int32), "Priority"
    // (int32); then DBNode's.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18): MA 0x0008b690 (an /OPT:ICF body: ChatterObj's
    // Initialize, MA 0x00011690, as a bool), and in the four subclasses
    // MA 0x00180060 (ChatterObjEvent's, as a bool): true. Inherited.
    // slot 7 (+0x1c): MA 0x00070d20, and MA 0x00124670 in the subclasses:
    // no-ops. Inherited.
    // slot 8 MA 0x00180610 (unnamed)
    const char* typeDescription() const override { return "Generic Sound Event"; }
    // slot 10 (+0x28) MA 0x00180790 ChatterObjEvent::IsValidChild (all five
    // classes): an event, or a node of exactly class ChatterObj
    // (RuntimeObj::IsClass, MA 0x0001cfd0); none: false.
    bool isValidChild(engine::DBNode* child) override;
    // slot 12 (+0x30) MA 0x00203230 (an /OPT:ICF "return true", all five
    // classes): asked by EventInstance::update with (instance, 0, 1) for each
    // sample still playing. OpenMA name: onSampleUpdate.
    virtual bool onSampleUpdate(EventInstance* /*instance*/, std::int32_t /*a*/, bool /*b*/) { return true; }

    // MA 0x00180620 ChatterObjEvent::GetVolume: the Max Volume (0..100) as a
    // voice volume, ftol(maxVolume * 65535.0f * 0.01f).
    std::int32_t volume() const;

    std::int32_t priority() const { return m_priority; }
    void setPriority(std::int32_t priority) { m_priority = priority; }
    float maxDistance() const { return m_maxDistance; }
    void setMaxDistance(float d) { m_maxDistance = d; }
    float minDistance() const { return m_minDistance; }
    void setMinDistance(float d) { m_minDistance = d; }
    float maxVolume() const { return m_maxVolume; }
    void setMaxVolume(float v) { m_maxVolume = v; }
    float headroom() const { return m_headroom; }
    void setHeadroom(float decibels) { m_headroom = decibels; }
    bool randomSelect() const { return m_randomSelect; }
    void setRandomSelect(bool on) { m_randomSelect = on; }
    bool autoMute() const { return m_autoMute; }
    void setAutoMute(bool on) { m_autoMute = on; }
    float maxDuration() const { return m_maxDuration; }
    void setMaxDuration(float seconds) { m_maxDuration = seconds; }

protected:
    std::int32_t m_priority = kPriorityMedium; // +0x48 Priority
    float m_maxDistance = 1.0e9f;              // +0x4c Max Distance (m)
    float m_minDistance = 1.0f;                // +0x50 Min Distance (m)
    float m_maxVolume = 100.0f;                // +0x54 Max Volume (0..100)
    float m_headroom = -6.0f;                  // +0x58 Headroom (dB)
    bool m_randomSelect = false;               // +0x5c Random Select
    bool m_autoMute = false;                   // +0x5d Auto Mute (ducks every other sound while it plays)
    float m_maxDuration = 0.0f;                // +0x60 Maximum Duration (s, 0 = unlimited)
};

class ChatterObject2DEvent : public ChatterObjEvent {
public:
    // MA 0x0017f6e0 ChatterObject2DEvent::ChatterObject2DEvent: the event's;
    // the five levels 100; flags | 0x11.
    ChatterObject2DEvent();
    // MA 0x0017f540 ChatterObject2DEvent::~ChatterObject2DEvent, MA 0x0017f720
    // (deleting), thunks MA 0x0017f6c0 (+0xc) and MA 0x0017f6d0 (+0x10).
    ~ChatterObject2DEvent() override = default;
    // MA 0x0017f740 ChatterObject2DEvent::Create
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00389300).
    static std::uint32_t staticClassId();
    // slot 0 MA 0x0017f530 ChatterObject2DEvent::GetRuntimeClass (descriptor 0x34d9ec)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 MA 0x0017fda0 ChatterObject2DEvent::LoadProperties: "Left Level",
    // "Right Level", "Center Level", "Rear Left Level", "Rear Right Level"
    // (float), then the event's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 MA 0x0017f8f0 ChatterObject2DEvent::SaveProperties: the same,
    // then the event's.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 8 MA 0x0017f560 (unnamed)
    const char* typeDescription() const override { return "2D Sound"; }

    // The speaker levels as voice volumes (0..0xffff).
    struct MixLevels {
        std::int32_t left = 0;
        std::int32_t right = 0;
        std::int32_t center = 0;
        std::int32_t rearLeft = 0;
        std::int32_t rearRight = 0;
    };
    // MA 0x0017f570 ChatterObject2DEvent::GetMixLevels: each level (0..100)
    // as ftol(level * 65535.0f * 0.01f).
    MixLevels mixLevels() const;
    // The same conversion of five floats. EventInstance::PlayWav calls
    // GetMixLevels on whatever event a wave belongs to, so the floats at
    // +0x64..+0x74 of the other kinds are read as the levels too.
    static MixLevels mixLevelsOf(float left, float right, float center, float rearLeft, float rearRight);

    float leftLevel() const { return m_leftLevel; }
    float rightLevel() const { return m_rightLevel; }
    float centerLevel() const { return m_centerLevel; }
    float rearLeftLevel() const { return m_rearLeftLevel; }
    float rearRightLevel() const { return m_rearRightLevel; }
    void setLevels(float left, float right, float center, float rearLeft, float rearRight) {
        m_leftLevel = left;
        m_rightLevel = right;
        m_centerLevel = center;
        m_rearLeftLevel = rearLeft;
        m_rearRightLevel = rearRight;
    }

private:
    float m_leftLevel = 100.0f;      // +0x64 Left Level (0..100)
    float m_rightLevel = 100.0f;     // +0x68 Right Level
    float m_centerLevel = 100.0f;    // +0x6c Center Level
    float m_rearLeftLevel = 100.0f;  // +0x70 Rear Left Level
    float m_rearRightLevel = 100.0f; // +0x74 Rear Right Level
    // +0x78: not set by the constructor and read by nothing.
};

// The five fields the two positioned kinds share (their layouts and their
// Load/Save are identical, each class with its own copy of the code).
struct Chatter3DParameters {
    float insideCone = 360.0f;    // +0x64 Inside Cone (degrees)
    float outsideCone = 360.0f;   // +0x68 Outside Cone
    float outsideVolume = 100.0f; // +0x6c Outside Volume
    float distanceFactor = 1.0f;  // +0x70 Distance Factor
    float dopplerFactor = 1.0f;   // +0x74 Dopler Factor
};

class ChatterObject3DEvent : public ChatterObjEvent {
public:
    // MA 0x0017eef0 ChatterObject3DEvent::ChatterObject3DEvent: the event's;
    // cones 360, outside volume 100, both factors 1; flags | 0x11.
    ChatterObject3DEvent();
    // MA 0x0017eb90 ChatterObject3DEvent::~ChatterObject3DEvent, MA 0x0017ef40
    // (deleting), thunks MA 0x0017eed0 (+0xc) and MA 0x0017eee0 (+0x10).
    ~ChatterObject3DEvent() override = default;
    // MA 0x0017ef60 ChatterObject3DEvent::Create
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003892f8).
    static std::uint32_t staticClassId();
    // slot 0 MA 0x0017eb80 ChatterObject3DEvent::GetRuntimeClass (descriptor 0x34d9d4)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 MA 0x0017f2a0 ChatterObject3DEvent::LoadProperties: "Inside
    // Cone", "Outside Cone", "Outside Volume", "Distance Factor", "Dopler
    // Factor" (float), then the event's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 MA 0x0017f040 ChatterObject3DEvent::SaveProperties
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 8 MA 0x0017ebb0 (unnamed)
    const char* typeDescription() const override { return "3D Sound"; }

    const Chatter3DParameters& parameters() const { return m_3d; }
    Chatter3DParameters& parameters() { return m_3d; }

private:
    Chatter3DParameters m_3d; // +0x64..+0x74
};

class ChatterObject3DMixEvent : public ChatterObjEvent {
public:
    // MA 0x0017e460 ChatterObject3DMixEvent::ChatterObject3DMixEvent: as the
    // 3D event's.
    ChatterObject3DMixEvent();
    // MA 0x0017e410 ChatterObject3DMixEvent::~ChatterObject3DMixEvent,
    // MA 0x0017e4b0 (deleting), thunks MA 0x0017e440 (+0xc) and MA 0x0017e450
    // (+0x10).
    ~ChatterObject3DMixEvent() override = default;
    // MA 0x0017e4d0 ChatterObject3DMixEvent::Create
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003892f0).
    static std::uint32_t staticClassId();
    // slot 0 MA 0x0017e400 ChatterObject3DMixEvent::GetRuntimeClass (descriptor 0x34d9bc)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 MA 0x0017e8f0 ChatterObject3DMixEvent::LoadProperties (as the 3D event's)
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 MA 0x0017e690 ChatterObject3DMixEvent::SaveProperties
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 8 MA 0x0017e430 (unnamed)
    const char* typeDescription() const override { return "3D Mix Buffer"; }

    const Chatter3DParameters& parameters() const { return m_3d; }
    Chatter3DParameters& parameters() { return m_3d; }

private:
    Chatter3DParameters m_3d; // +0x64..+0x74
};

class ChatterObjectMusicEvent : public ChatterObjEvent {
public:
    // The `Fade Rate` attribute.
    static constexpr std::int32_t kFadeNone = 0;
    static constexpr std::int32_t kFadeSlow = 1;
    static constexpr std::int32_t kFadeMedium = 2;
    static constexpr std::int32_t kFadeFast = 3;

    // MA 0x00180180 ChatterObjectMusicEvent::ChatterObjectMusicEvent: the
    // event's; fade rate None, not interruptible; flags | 0x11.
    ChatterObjectMusicEvent();
    // MA 0x00180040 ChatterObjectMusicEvent::~ChatterObjectMusicEvent,
    // MA 0x001801b0 (deleting), thunks MA 0x00180160 (+0xc) and MA 0x00180170
    // (+0x10).
    ~ChatterObjectMusicEvent() override = default;
    // MA 0x001801d0 ChatterObjectMusicEvent::Create
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00389308).
    static std::uint32_t staticClassId();
    // slot 0 MA 0x00180030 ChatterObjectMusicEvent::GetRuntimeClass (descriptor 0x34da04)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 MA 0x001804a0 ChatterObjectMusicEvent::LoadProperties: "Fade
    // Rate" (int32), "Interruptible" (int32, non-zero), then the event's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 MA 0x00180310 ChatterObjectMusicEvent::SaveProperties: "Fade
    // Rate" (int32), "Interruptible" (bool), then the event's.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 8 MA 0x00180070 (unnamed)
    const char* typeDescription() const override { return "Music Event"; }

    // MA 0x00180080 ChatterObjectMusicEvent::GetFadeSeconds: Slow 5 s, Medium
    // 3 s, Fast 1 s, anything else 0.
    float fadeSeconds() const;

    std::int32_t fadeRate() const { return m_fadeRate; }
    void setFadeRate(std::int32_t rate) { m_fadeRate = rate; }
    bool interruptible() const { return m_interruptible; }
    void setInterruptible(bool on) { m_interruptible = on; }

private:
    std::int32_t m_fadeRate = kFadeNone; // +0x64 Fade Rate
    bool m_interruptible = false;        // +0x68 Interruptible (read by nothing)
};

} // namespace ma::game
