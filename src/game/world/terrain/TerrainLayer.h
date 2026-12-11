#pragma once

// A zone layer of MATerrainInfo (0x24 bytes, constructor MA 0x00192570;
// local/re/maps/world.md 3): a named 16-bit bitmap laid over the terrain and
// the bitfields that cut it into zones ("Impassable - All", "Shallow Water",
// ...). Every retail level has one layer, "Impassable", whose bitmap is
// 512 x 512 A4R4G4B4 pixels used as plain 16-bit words, linear, pitch 1024.
// A pixel row is a world z row (no flip, unlike the heightfield).
//
// TerrainBitfield is one bitfield's record (0x2c bytes, constructor MA
// 0x0019b240). Its colours and "spread" flag are the editor's; the game reads
// the mask and the shift.
//
// The layer, its bitfields and their (de)serialisation are only reached
// through MATerrainInfo (unit G17); the zone tests of the movers and 'Mechs
// (units G05, G07, G09) read them through MATerrainInfo's accessors.

#include "fmt/PicImage.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::moe {
class PropertyBag;
}

namespace ma::game {

struct TerrainBitfield {
    // MA 0x0019b240 (unnamed; in unit G14's address range, the record's
    // constructor): one bit at shift 0, spread on, two editor colours. The
    // two colours are value-initialised elements of a resize(2); the
    // original passes an uninitialised stack word as their value (OpenMA: 0;
    // LoadProperties replaces both, and only the editor reads them).
    std::int32_t nBits = 1;                                                 // +0x00 "%sBF%dNBits"
    std::string name;                                                       // +0x04 "%sBF%dName"
    std::uint32_t mask = 1;                                                 // +0x10 "%sBF%dMask"
    std::int32_t shift = 0;                                                 // +0x14 "%sBF%dShift"
    std::int32_t unknown18 = 0;                                             // +0x18 (0; copied only)
    bool spread = true;                                                     // +0x1c "%sBF%dSpread"
    std::vector<std::uint32_t> colours = std::vector<std::uint32_t>(2, 0u); // +0x20 Color0, Color1

    // MA 0x0019b300 (named MATerrainInfo::LoadBitfieldDescs; it is the
    // record's LoadProperties): the keys "<layer>BF<index><Key>", each with a
    // fixed default (Name "", NBits 1, Mask 0, Shift 0, Spread false), and
    // the colours emptied, then Color0 and Color1 (colour 0 by default)
    // appended. Always true.
    bool loadProperties(const moe::PropertyBag& bag, std::string_view layer, std::int32_t index);
    // MA 0x0019b9e0 (named MATerrainInfo::SaveBitfieldDescs; the record's
    // SaveProperties): Name, NBits (int32), Mask and Shift (uint32), Spread,
    // Color0 the first colour and Color1 the last. Always true.
    bool saveProperties(moe::PropertyBag& bag, std::string_view layer, std::int32_t index) const;
};

class TerrainLayer {
public:
    // MA 0x00192570 TerrainLayer::TerrainLayer(name): the name, no
    // bitfields, no bits used, an empty bitmap (mgBitmap from the
    // "mgCore\Graphics\Bitmap" heap, MA 0x001fc6e0 and 0x001fb900).
    explicit TerrainLayer(std::string_view name);
    // MA 0x00191fd0 (unnamed; OpenMA: the copy constructor with copyBits):
    // the name, a new bitmap that is a copy of the source's (copyBits, MA
    // 0x001fd670 mgBitmap::CopyFrom) or else a cleared bitmap of the source's
    // size in A4R4G4B4 when the source has 2 bytes per pixel, A8R8G8B8
    // otherwise (MA 0x001fcf90 Allocate, one level, then MA 0x001fcba0 cleared
    // to 0); the bits used, the byte +0x20, then each bitfield copied (MA
    // 0x00191c50) in order.
    TerrainLayer(const TerrainLayer& src, bool copyBits);
    // MA 0x00191670 (unnamed; the destructor): the bitmap deleted, the
    // bitfields (MA 0x0019b1f0 each) and the name destroyed.
    ~TerrainLayer();
    TerrainLayer(const TerrainLayer&) = delete;
    TerrainLayer& operator=(const TerrainLayer&) = delete;

    // MA 0x00191140 TerrainLayer::ReadBitfield(bitfield, x, y): the 16-bit
    // pixel (MA 0x001fbbb0 mgBitmap::GetPixel16, no bounds check: bits +
    // x * bytes per pixel + y * pitch); without a bitfield the pixel itself,
    // else (pixel & mask) >> (shift & 31). OpenMA: a pixel outside the
    // bitmap's memory (the original reads whatever follows it) or without a
    // bitmap reads as 0.
    std::uint32_t readBitfield(const TerrainBitfield* bitfield, std::int32_t x, std::int32_t y) const;
    // MA 0x00191180 TerrainLayer::SampleWorld(bitfield, x, z): the pixel
    // under the world position, px = ftol(width / worldSizeX * x), pz =
    // ftol(height / worldSizeZ * z), the sizes of the terrain global (MA
    // 0x00387d38) stored as floats and the bitmap's width and height
    // converted to floats; accepted when px >= 0 and px <= width (so px =
    // width reads the next row's first pixel), likewise pz; otherwise 0.
    // OpenMA: 0 without a terrain (the original reads through a null
    // pointer).
    std::uint32_t sampleWorld(const TerrainBitfield* bitfield, float x, float z) const;
    // MA 0x00191240 TerrainLayer::FindBitfield(name): the first bitfield
    // whose name equals `name` without regard to case (_stricmp), or null.
    const TerrainBitfield* findBitfield(std::string_view name) const;

    // MA 0x00192180 (named MATerrainInfo::LoadLayerBitmap; it is the
    // layer's LoadProperties): "<name>nUsedBits" (int32, 0 by default); the
    // bitmap deleted; "<name>Bitmap" read as a blob into a new bitmap (MA
    // 0x001fd8b0 mgBitmap::LoadFromVariant, flags 0, its answer ignored);
    // "<name>nBitfields" (int32, 0 by default) records loaded (MA 0x0019b300)
    // and appended. Always true. OpenMA: without a blob the layer has no
    // bitmap (the original keeps the deleted pointer).
    bool loadProperties(const moe::PropertyBag& bag);
    // MA 0x001916e0 (named MATerrainInfo::SaveLayerBitmap; the layer's
    // SaveProperties): nUsedBits, nBits (bytes per pixel * 8), Width, Height
    // (int32), the bitmap as a blob (MA 0x001fd710), nBitfields, then each
    // bitfield (MA 0x0019b9e0). Always true.
    bool saveProperties(moe::PropertyBag& bag) const;

    const std::string& name() const { return m_name; }
    const fmt::PicImage* bitmap() const { return m_bitmap.get(); }
    void setBitmap(std::unique_ptr<fmt::PicImage> bitmap) { m_bitmap = std::move(bitmap); }
    const std::vector<TerrainBitfield>& bitfields() const { return m_bitfields; }
    std::vector<TerrainBitfield>& bitfields() { return m_bitfields; }
    std::int32_t usedBits() const { return m_usedBits; }

private:
    std::string m_name;                      // +0x00
    std::unique_ptr<fmt::PicImage> m_bitmap; // +0x0c (an owned mgBitmap, 0x54 bytes)
    // +0x10: STLport's vector of the records (and each record's vector of
    // colours) is std::vector here: its instantiations MA 0x001912c0 (a
    // range destroyed), 0x001912f0 (allocate and copy), 0x0019137c (unwind),
    // 0x00191410 (assignment), 0x001915f0 (copy), 0x00191cd0, 0x00191d50,
    // 0x00191dd0, 0x00191f04 (grow, copy, fill, unwind), 0x00191f30 (a range
    // copy-assigned) and 0x00192520 (a range erased).
    std::vector<TerrainBitfield> m_bitfields;
    std::int32_t m_usedBits = 0; // +0x1c "%snUsedBits"
    // +0x20: not set by the constructor, copied by MA 0x00191fd0; no reader
    // found.
    std::uint8_t m_byte20 = 0;
};

} // namespace ma::game
