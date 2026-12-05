#pragma once

// T:\GlobalSettings.dat (local/re/maps/files.md 8.2): the three master
// volumes, SFX, Music and Speech, as engine volumes 0..0xffff, cached in
// 0x3849c8..0x3849d0 once read (0x387aec).
//
// The file is a 20-byte signature (XCalculateSignature with flag 1, a
// non-roamable signature keyed by the console), the size 0x24 as a dword,
// then the 12-byte payload. The console's key is not available, so OpenMA
// signs with its own checksum (encode/decode below; a console's file is
// rejected, which the original also does with a bad signature: the defaults
// are then written back). OpenMA keeps the volumes in openma.ini's [Audio]
// (docs/parity/settings.md); the app connects that storage with
// setStorage(). Without a storage the file is kept in memory.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace ma::game {

struct GlobalVolumes {
    std::uint32_t sfx = 0;    // SoundMgr channel 0
    std::uint32_t music = 0;  // channel 2
    std::uint32_t speech = 0; // channel 1
};

class GlobalSettings {
public:
    // The defaults Game::Init writes back when the file cannot be read.
    static constexpr GlobalVolumes kDefaults{0xcf3c, 0xe79d, 0xcf3c};
    static constexpr std::size_t kFileSize = 0x24;

    // MA 0x000cbdd0 GlobalSettings::Read: the file's payload when its size
    // field is 0x24 and its signature matches.
    static bool read(GlobalVolumes& out);
    // MA 0x000cbeb0 GlobalSettings::Write
    static bool write(const GlobalVolumes& volumes);
    // MA 0x000cbf60 GlobalSettings::GetVolumes: the cached values, reading the
    // file the first time; false when it could not be read.
    static bool getVolumes(GlobalVolumes& out);
    // MA 0x000cbfb0 GlobalSettings::SetVolumes: cached, then written.
    static void setVolumes(const GlobalVolumes& volumes);

    // The file's bytes (signature, size, payload) and their check.
    static std::vector<std::byte> encode(const GlobalVolumes& volumes);
    static std::optional<GlobalVolumes> decode(std::span<const std::byte> file);

    // OpenMA: where the file lives. `load` fills the bytes and answers
    // whether there were any; `save` stores them.
    struct Storage {
        bool (*load)(std::vector<std::byte>& out) = nullptr;
        bool (*save)(std::span<const std::byte> data) = nullptr;
    };
    static void setStorage(Storage storage);
    // Forgets the cache and the in-memory file (tests).
    static void reset();
};

} // namespace ma::game
