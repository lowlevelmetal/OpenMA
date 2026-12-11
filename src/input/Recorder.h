#pragma once

// The original's input recorder (MA 0x0001c5f0 FrameClock::Now and
// 0x0001cdf0 Input::ReadPlaybackRecords): a debug feature that records port 0's channels and the
// frame clock to a file (the /So<file> switch) and plays them back (/Si),
// replacing the pads and the clock. OpenMA keeps it as a parity tool; the
// files are set with OPENMA_DEBUG_INPUT_PLAYBACK / OPENMA_DEBUG_INPUT_RECORD
// (Pads.h), and docs/parity/input.md describes the format:
//
//   per frame: double frameClock (8 bytes, little-endian), its low dword
//              raised to at least 20 so it cannot read as a record;
//              then {int32 channel; float value} for every channel of
//              device 1 that differs from the last snapshot.
//
// A reader tells the two apart by the first dword: below 20 it is a
// channel record, otherwise the next frame's clock.
//
// OpenMA extension (direct mouse aim, MouseAim.h): a recording whose port 0
// had mouse aim goes on, from the first frame with aim, after the 8-byte tag
// "OpenMA01" (kExtensionTag, a dword of 0x6e65704f, so the original's reader
// would take it for a clock), and from there on
//
//   a frame's clock has its low dword raised to at least 32 (not 20);
//   a dword 0-19 is a channel record as before, 20-31 an OpenMA record
//   {int32 id; float value}: 20 the aim's yaw, 21 its pitch (degrees), 22
//   its flags (the AimDelta flags as a float), each written when non-zero;
//   ids 23-31 are reserved (skipped).
//
// A recording without mouse aim is the original's format byte for byte.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::input {

class ChannelTable;
struct AimDelta;

// The mode at 0x355c68.
enum class RecordMode : std::uint8_t { Undecided = 0, Off = 1, Recording = 2, Playing = 3 };

class InputRecorder {
public:
    InputRecorder() = default;
    ~InputRecorder();
    InputRecorder(const InputRecorder&) = delete;
    InputRecorder& operator=(const InputRecorder&) = delete;

    // The files FrameClock::Now looks for on its first call: playback
    // first ("rb", the original's /Si), then recording ("wb", /So). Empty
    // paths are skipped. Only while the mode is still undecided. OpenMA
    // reads the playback file here already (playbackActive); the mode is
    // still decided by the first FrameClock::Now.
    void setFiles(std::filesystem::path playback, std::filesystem::path record);

    // Plays back a recording held in memory, or records into memory
    // (recorded() returns the bytes): for tests and tools.
    void startPlayback(std::vector<std::byte> stream);
    void startRecording();
    // Live input, recording nothing.
    void stop();

    RecordMode mode() const { return m_mode; }
    // MA 0x0001c5e0 FrameClock::IsPlayback.
    bool isPlayback() const { return m_mode == RecordMode::Playing; }
    // OpenMA: a recording plays back, or will from the first
    // FrameClock::Now (a playback file was read by setFiles). Pads (Pads.h)
    // keeps the live devices out of the game meanwhile: the game polls the
    // pads before the first FrameClock::Now and in its Input::Update(0)
    // calls, which a playback does not replace.
    bool playbackActive() const {
        return m_mode == RecordMode::Playing ||
               (m_mode == RecordMode::Undecided && m_pendingPlayback.has_value());
    }

    // MA 0x0001c5f0 FrameClock::Now: decides the mode on first use, then
    // returns `realSeconds` (the real clock, which it caches) or, playing
    // back, the recorded clock. Playback reads a clock from the stream
    // only while the cached one is 0.0 (the first frame); afterwards the
    // clock the last Input::Update read ends each frame's records.
    double now(double realSeconds);
    // The cached frame clock (0x355c70), which Input::Update stamps with.
    double frameTime() const { return m_frameTime; }

    // MA 0x0001cdf0 Input::ReadPlaybackRecords, called by Input::Update
    // after the pads (which it skips while playing back). OpenMA: `aim` is
    // port 0's mouse aim: recorded when recording, the frame's recorded aim
    // (or none) when playing back.
    void recordOrPlayback(ChannelTable& table, AimDelta& aim);
    void recordOrPlayback(ChannelTable& table);

    // The OpenMA extension's tag ("OpenMA01" little-endian), its record
    // limit (a dword below it is a record) and its record ids.
    static constexpr std::uint64_t kExtensionTag = 0x3130414d6e65704full;
    static constexpr std::uint32_t kExtendedRecordLimit = 32;
    static constexpr std::uint32_t kAimYawRecord = 20;
    static constexpr std::uint32_t kAimPitchRecord = 21;
    static constexpr std::uint32_t kAimFlagsRecord = 22;
    // The stream uses the OpenMA extension (wrote or read its tag).
    bool extended() const { return m_extended; }

    // The recording so far (in-memory recording only).
    std::span<const std::byte> recorded() const { return m_out; }
    // Writes what is buffered to the record file.
    void flush();

    // Inspects a recording: the number of frames (clock entries) and
    // channel records, or false with `error` when it is malformed (a
    // channel record before the first clock, a truncated entry). It never
    // throws or aborts.
    struct Summary {
        std::size_t frames = 0;
        std::size_t records = 0;    // channel records
        std::size_t aimRecords = 0; // OpenMA records (the extension's)
        bool extended = false;      // the extension's tag was found
    };
    static bool inspect(std::span<const std::byte> stream, Summary& out, std::string* error = nullptr);

private:
    void decide();
    bool read8(std::uint64_t& out);
    // read8, passing over the extension's tag (which turns the extension on).
    bool readEntry(std::uint64_t& out);
    std::uint32_t recordLimit() const;

    RecordMode m_mode = RecordMode::Undecided;
    double m_frameTime = 0.0; // 0x355c70
    std::filesystem::path m_playbackPath;
    std::filesystem::path m_recordPath;
    std::optional<std::vector<std::byte>> m_pendingPlayback; // the playback file, read by setFiles
    std::vector<std::byte> m_in;                             // playback stream
    std::size_t m_inPos = 0;
    bool m_eof = false;           // feof()
    bool m_extended = false;      // OpenMA: the stream is past the extension's tag
    std::vector<std::byte> m_out; // in-memory recording
    std::ofstream m_file;         // file recording
};

} // namespace ma::input
