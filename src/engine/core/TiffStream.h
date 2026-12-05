#pragma once

// The helpers of mgCore's TIFF reader (MA 0x001ff720-0x001ff9bf; the reader
// itself, MA 0x001ff9c0 TiffReader::Load, belongs to the fmt foundation and
// is not ported): detection, the first image file directory, the strips, and
// the red/blue swap of the decoded bitmap.
//
// The texture loader (E04, 0x0003f920) asks isTiffStream of every texture
// before reading it as a PIC chunk file. No retail file is a TIFF: the
// archives' .tif members are MGIc PIC files (census map 1), so retail never
// gets past that question.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ma::vfs {
class StreamIO;
}

namespace ma::engine {

namespace mem {
struct Heap;
}

namespace tiff {

// MA 0x001ff720 IsTIFFStream: a little-endian TIFF header ("II", 42) whose
// first directory's offset lies inside the stream. The stream's position is
// kept.
bool isTiffStream(vfs::StreamIO& stream);

// MA 0x001ff790: the heap the TIFF data is charged to, the bitmaps' heap
// ("mgCore\Graphics\Bitmap", which mgBitmap's constructor, MA 0x001fb900,
// makes), looked up once.
mem::Heap* tiffHeap();

// A 12-byte directory entry.
struct DirectoryEntry {
    std::uint16_t tag = 0;
    std::uint16_t type = 0;
    std::uint32_t count = 0;
    std::uint32_t value = 0; // or the offset of the values
};

// MA 0x001ff880: the entries of the first image file directory. False when
// the header is not a little-endian TIFF's, the count cannot be read, or the
// entries cannot. A header shorter than 8 bytes skips the check in the
// original, which then seeks to an offset it never read; the port seeks to
// 0. The original reads the entries into a block of tiffHeap() its caller
// frees; the port returns them. A count above 0x7fff (negative as the
// original's short) fails.
bool readFirstDirectory(vfs::StreamIO& stream, std::vector<DirectoryEntry>& entries);

// MA 0x001ff950: each strip read from its offset into `destination`, one
// after another. False when an argument is empty or a strip is short.
bool readStrips(vfs::StreamIO& stream, std::span<const std::uint32_t> offsets,
                std::span<const std::uint32_t> byteCounts, std::byte* destination);

// MA 0x001ff800: bytes 0 and 2 (red and blue) of every pixel swapped, row
// by row from the top, through the bitmap's GetPixel and SetPixel
// (MA 0x001fbb60, MA 0x001fbbe0). `Bitmap` provides width(), height(),
// pixel(x, y) and setPixel(x, y, value) on 32-bit pixels.
template <class Bitmap>
void swapRedBlue(Bitmap& bitmap) {
    for (int y = 0; y < bitmap.height(); ++y) {
        for (int x = 0; x < bitmap.width(); ++x) {
            const std::uint32_t p = bitmap.pixel(x, y);
            bitmap.setPixel(x, y, (p & 0xff00ff00u) | ((p & 0xffu) << 16) | ((p >> 16) & 0xffu));
        }
    }
}

} // namespace tiff
} // namespace ma::engine
