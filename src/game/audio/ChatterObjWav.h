#pragma once

// ChatterObjWav (RuntimeClass, parent ChatterObj; vtable 0x3106e4, 12 slots,
// 0x64 bytes; the editor's "WAVE Audio File"; audio map 4.1, objects map
// Appendix B): one wave of a sound event. Its path names a wave of the loaded
// .d1Bank banks (or a loose file), played from memory on a pooled voice or
// streamed from disc (EventInstance::playWav). A wave's own children (waves)
// start when it ends (EventInstance::update), which is how events sequence
// their waves.

#include "game/audio/ChatterObj.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class ChatterObjWav : public ChatterObj {
public:
    // The `Source` attribute.
    static constexpr std::int32_t kResidentInMemory = 0;
    static constexpr std::int32_t kStreamFromDisk = 1;

    // MA 0x0017d820 ChatterObjWav::ChatterObjWav: ChatterObj's; flags | 0x11;
    // no path, resident (0), volume type 0 (SFX), not looping, no LFE, not
    // localized, start time 0.
    ChatterObjWav();
    // MA 0x0017d8c0 ChatterObjWav::~ChatterObjWav (the path freed, then
    // ChatterObj's), MA 0x0017d9c0 (deleting; slot 3), and the thunks
    // MA 0x0017d8a0 (+0xc) and MA 0x0017d8b0 (+0x10).
    ~ChatterObjWav() override = default;

    // MA 0x0017d920 ChatterObjWav::Create (heap "ChatterBox\ChatterObj")
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003892e8).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x0017d650 ChatterObjWav::GetRuntimeClass (descriptor 0x34d9a4)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x0017dd90 ChatterObjWav::LoadProperties: "WavFile"
    // (the string up to its first NUL), "SoundSource", "VolumeType",
    // "SoundLooping" (int32, non-zero), "Start Time" (float), "LFE Effect",
    // "Localized" (bool), each defaulting to the current value; then
    // DBNode's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x0017e100 ChatterObjWav::SaveProperties: the same
    // keys and types in the same order (the looping byte as an int32), then
    // DBNode's.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slots 6, 7, 9, 11: DBNode's (MA 0x00011690, 0x000117e0, 0x0002c7f0,
    // 0x00071750).
    // slot 8 MA 0x0017d660 (unnamed)
    const char* typeDescription() const override { return "WAVE Audio File"; }
    // slot 10 (+0x28) MA 0x0017d7d0 ChatterObjWav::IsValidChild: an event or
    // a wave (none: false).
    bool isValidChild(engine::DBNode* child) override;

    const std::string& path() const { return m_path; }
    void setPath(std::string path) { m_path = std::move(path); }
    std::int32_t source() const { return m_source; }
    void setSource(std::int32_t source) { m_source = source; }
    std::int32_t volumeType() const { return m_volumeType; }
    void setVolumeType(std::int32_t type) { m_volumeType = type; }
    bool looping() const { return m_looping; }
    void setLooping(bool on) { m_looping = on; }
    bool lfe() const { return m_lfe; }
    void setLfe(bool on) { m_lfe = on; }
    bool localized() const { return m_localized; }
    void setLocalized(bool on) { m_localized = on; }
    float startTime() const { return m_startTime; }
    void setStartTime(float seconds) { m_startTime = seconds; }

private:
    std::string m_path;            // +0x48 Wav
    std::int32_t m_source = 0;     // +0x54 Source: 0 resident in memory, 1 streamed from disk
    std::int32_t m_volumeType = 0; // +0x58 Volume Type: 0 SFX, 1 Speech, 2 Music
    bool m_looping = false;        // +0x5c Looping
    bool m_lfe = false;            // +0x5d LFE Effect
    bool m_localized = false;      // +0x5e Localized (the path names the English voice)
    float m_startTime = 0.0f;      // +0x60 Start Time (seconds after the event starts)
};

} // namespace ma::game
