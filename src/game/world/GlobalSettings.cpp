#include "game/world/GlobalSettings.h"

#include "core/Crc32.h"

#include <cstring>

namespace ma::game {

namespace {

bool g_cached = false;          // 0x387aec
GlobalVolumes g_volumes;        // 0x3849c8..0x3849d0
GlobalSettings::Storage g_storage;
std::vector<std::byte> g_memoryFile; // OpenMA: without a storage
bool g_memoryFileWritten = false;

void putU32(std::vector<std::byte>& out, std::size_t at, std::uint32_t value) {
    for (int i = 0; i < 4; ++i)
        out[at + static_cast<std::size_t>(i)] = static_cast<std::byte>((value >> (8 * i)) & 0xffu);
}

std::uint32_t getU32(std::span<const std::byte> in, std::size_t at) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i)
        v |= static_cast<std::uint32_t>(in[at + static_cast<std::size_t>(i)]) << (8 * i);
    return v;
}

// OpenMA's stand-in for XCalculateSignatureBegin(1)/Update/End over the
// payload: the engine CRC-32 of the payload in the first dword, the others
// zero (the console's HMAC key is not available).
std::array<std::byte, 20> signature(std::span<const std::byte> payload) {
    std::array<std::byte, 20> sig{};
    const std::uint32_t crc = crc32::update(payload);
    for (int i = 0; i < 4; ++i)
        sig[static_cast<std::size_t>(i)] = static_cast<std::byte>((crc >> (8 * i)) & 0xffu);
    return sig;
}

} // namespace

std::vector<std::byte> GlobalSettings::encode(const GlobalVolumes& volumes) {
    std::vector<std::byte> file(kFileSize);
    putU32(file, 0x18, volumes.sfx);
    putU32(file, 0x1c, volumes.music);
    putU32(file, 0x20, volumes.speech);
    const auto sig = signature(std::span<const std::byte>(file).subspan(0x18, 12));
    std::memcpy(file.data(), sig.data(), sig.size());
    putU32(file, 0x14, static_cast<std::uint32_t>(kFileSize));
    return file;
}

std::optional<GlobalVolumes> GlobalSettings::decode(std::span<const std::byte> file) {
    // The original reads 0x18 bytes, then 0xc, and needs both whole.
    if (file.size() < kFileSize)
        return std::nullopt;
    if (getU32(file, 0x14) != kFileSize)
        return std::nullopt;
    const auto sig = signature(file.subspan(0x18, 12));
    if (std::memcmp(sig.data(), file.data(), sig.size()) != 0)
        return std::nullopt;
    return GlobalVolumes{getU32(file, 0x18), getU32(file, 0x1c), getU32(file, 0x20)};
}

// MA 0x000cbdd0 GlobalSettings::Read
bool GlobalSettings::read(GlobalVolumes& out) {
    std::vector<std::byte> data;
    if (g_storage.load != nullptr) {
        if (!g_storage.load(data))
            return false;
    } else {
        if (!g_memoryFileWritten)
            return false;
        data = g_memoryFile;
    }
    const auto volumes = decode(data);
    if (!volumes)
        return false;
    out = *volumes;
    return true;
}

// MA 0x000cbeb0 GlobalSettings::Write
bool GlobalSettings::write(const GlobalVolumes& volumes) {
    const std::vector<std::byte> file = encode(volumes);
    if (g_storage.save != nullptr)
        return g_storage.save(file);
    g_memoryFile = file;
    g_memoryFileWritten = true;
    return true;
}

// MA 0x000cbf60 GlobalSettings::GetVolumes
bool GlobalSettings::getVolumes(GlobalVolumes& out) {
    if (!g_cached) {
        g_cached = read(g_volumes);
        if (!g_cached)
            return false;
    }
    out = g_volumes;
    return g_cached;
}

// MA 0x000cbfb0 GlobalSettings::SetVolumes
void GlobalSettings::setVolumes(const GlobalVolumes& volumes) {
    g_cached = true;
    g_volumes = volumes;
    write(g_volumes);
}

void GlobalSettings::setStorage(Storage storage) {
    g_storage = storage;
}

void GlobalSettings::reset() {
    g_cached = false;
    g_volumes = {};
    g_memoryFile.clear();
    g_memoryFileWritten = false;
    g_storage = {};
}

} // namespace ma::game
