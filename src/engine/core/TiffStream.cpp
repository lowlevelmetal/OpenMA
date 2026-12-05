#include "engine/core/TiffStream.h"

#include "engine/core/Memory.h"
#include "vfs/StreamIO.h"

#include <array>
#include <string_view>

namespace ma::engine::tiff {

namespace {

std::uint16_t u16(std::span<const std::byte> b, std::size_t at) {
    return static_cast<std::uint16_t>(std::to_integer<unsigned>(b[at]) |
                                      (std::to_integer<unsigned>(b[at + 1]) << 8));
}

std::uint32_t u32(std::span<const std::byte> b, std::size_t at) {
    return static_cast<std::uint32_t>(u16(b, at)) | (static_cast<std::uint32_t>(u16(b, at + 2)) << 16);
}

constexpr std::uint16_t kLittleEndian = 0x4949; // "II"
constexpr std::uint16_t kMagic = 42;

mem::Heap* s_heap = nullptr; // 0x004f8418

} // namespace

// MA 0x001ff720 IsTIFFStream
bool isTiffStream(vfs::StreamIO& stream) {
    bool result = false;
    const std::uint32_t position = stream.tell();
    stream.seek(0);
    std::array<std::byte, 8> header{};
    if (stream.read(header) == header.size() && u16(header, 0) == kLittleEndian && u16(header, 2) == kMagic) {
        if (u32(header, 4) < stream.size())
            result = true;
    }
    stream.seek(static_cast<std::int32_t>(position));
    return result;
}

// MA 0x001ff790
mem::Heap* tiffHeap() {
    // OpenMA: looked up again after mem::shutdown made the table anew.
    if (s_heap && (!mem::isValidHeap(s_heap) || std::string_view(s_heap->name) != "Bitmap"))
        s_heap = nullptr;
    if (!s_heap) {
        // What a temporary mgBitmap's constructor (MA 0x001fb900) leaves as
        // the bitmaps' heap (MA 0x001fbce0): "mgCore\Graphics\Bitmap".
        if (!mem::findHeap("mgCore\\Graphics\\Bitmap", &s_heap))
            mem::createHeap(0x7fffffff, "mgCore\\Graphics\\Bitmap", &s_heap);
    }
    return s_heap;
}

// MA 0x001ff880
bool readFirstDirectory(vfs::StreamIO& stream, std::vector<DirectoryEntry>& entries) {
    stream.seek(0);
    std::array<std::byte, 8> header{};
    if (stream.read(header) == header.size()) {
        if (u16(header, 0) != kLittleEndian || u16(header, 2) != kMagic)
            return false;
    }
    stream.seek(static_cast<std::int32_t>(u32(header, 4)));
    std::array<std::byte, 2> countBytes{};
    if (stream.read(countBytes) != countBytes.size())
        return false;
    const auto count = static_cast<std::int16_t>(u16(countBytes, 0));
    if (count < 0)
        return false; // OpenMA: the original asks mgAlloc for a negative size
    std::vector<std::byte> raw(static_cast<std::size_t>(count) * 12);
    if (stream.read(raw) != raw.size())
        return false;
    entries.clear();
    for (std::size_t i = 0; i < static_cast<std::size_t>(count); ++i) {
        const std::size_t at = 12 * i;
        entries.push_back({u16(raw, at), u16(raw, at + 2), u32(raw, at + 4), u32(raw, at + 8)});
    }
    return true;
}

// MA 0x001ff950
bool readStrips(vfs::StreamIO& stream, std::span<const std::uint32_t> offsets,
                std::span<const std::uint32_t> byteCounts, std::byte* destination) {
    if (offsets.empty() || byteCounts.size() < offsets.size() || !destination)
        return false;
    for (std::size_t i = 0; i < offsets.size(); ++i) {
        stream.seek(static_cast<std::int32_t>(offsets[i]));
        const std::uint32_t n = byteCounts[i];
        if (stream.read(std::span<std::byte>(destination, n)) != n)
            return false;
        destination += n;
    }
    return true;
}

} // namespace ma::engine::tiff
