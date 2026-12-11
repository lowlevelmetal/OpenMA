#include "game/world/terrain/TerrainLayer.h"

#include "core/StringUtil.h"
#include "core/X87.h"
#include "engine/terrain/Terrain.h"
#include "game/world/terrain/G17Pending.h"
#include "game/world/terrain/MATerrain.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

#include <cstddef>
#include <format>
#include <string>

namespace ma::game {

using moe::Variant;

namespace {

// A string key as the loaders assign it: Variant::AsString's characters up to
// the first NUL (assign(first, first + strlen)).
std::string cString(const Variant& value) {
    std::string s = value.asString();
    const std::size_t nul = s.find('\0');
    if (nul != std::string::npos)
        s.resize(nul);
    return s;
}

// MA 0x001fd8b0 mgBitmap::LoadFromVariant(variant, flags): a blob is read as
// a PIC chunk file (MA 0x001fd780: an empty blob fails; MA 0x001fd2c0
// ReadMGP, fmt::readPic). Null otherwise.
std::unique_ptr<fmt::PicImage> bitmapFromVariant(const Variant& value) {
    if (value.type() != moe::VariantType::Blob || value.blob().empty())
        return nullptr;
    auto image = fmt::readPic(value.blob(), 0);
    if (!image)
        return nullptr;
    return std::make_unique<fmt::PicImage>(std::move(*image));
}

} // namespace

// --- TerrainBitfield --------------------------------------------------------------------------

// MA 0x0019b300 (named MATerrainInfo::LoadBitfieldDescs)
bool TerrainBitfield::loadProperties(const moe::PropertyBag& bag, std::string_view layer,
                                     std::int32_t index) {
    name = cString(bag.get(std::format("{}BF{}Name", layer, index), Variant::makeString("")));
    nBits = bag.get(std::format("{}BF{}NBits", layer, index), Variant::makeInt32(1)).asInt32();
    mask = bag.get(std::format("{}BF{}Mask", layer, index), Variant::makeUInt32(0)).asUInt32();
    shift = bag.get(std::format("{}BF{}Shift", layer, index), Variant::makeInt32(0)).asInt32();
    spread = bag.get(std::format("{}BF{}Spread", layer, index), Variant::makeBool(false)).asBool();
    colours.clear();
    colours.push_back(bag.get(std::format("{}BF{}Color0", layer, index), Variant::makeColour(0)).asColour());
    colours.push_back(bag.get(std::format("{}BF{}Color1", layer, index), Variant::makeColour(0)).asColour());
    return true;
}

// MA 0x0019b9e0 (named MATerrainInfo::SaveBitfieldDescs). The colours are
// the first and the last (both exist: the constructor makes two and
// LoadProperties appends two).
bool TerrainBitfield::saveProperties(moe::PropertyBag& bag, std::string_view layer,
                                     std::int32_t index) const {
    bag.set(std::format("{}BF{}Name", layer, index), Variant::makeString(name));
    bag.set(std::format("{}BF{}NBits", layer, index), Variant::makeInt32(nBits));
    bag.set(std::format("{}BF{}Mask", layer, index), Variant::makeUInt32(mask));
    bag.set(std::format("{}BF{}Shift", layer, index), Variant::makeUInt32(static_cast<std::uint32_t>(shift)));
    bag.set(std::format("{}BF{}Spread", layer, index), Variant::makeBool(spread));
    // OpenMA: no colour without colours (the original reads before its
    // vector).
    if (!colours.empty()) {
        bag.set(std::format("{}BF{}Color0", layer, index), Variant::makeColour(colours.front()));
        bag.set(std::format("{}BF{}Color1", layer, index), Variant::makeColour(colours.back()));
    }
    return true;
}

// --- TerrainLayer ---------------------------------------------------------------------------------

// MA 0x00192570 TerrainLayer::TerrainLayer
TerrainLayer::TerrainLayer(std::string_view name)
    : m_name(name), m_bitmap(std::make_unique<fmt::PicImage>()) {
    // (MA 0x00192520: the bitfields erased, an empty range.)
}

// MA 0x00191fd0
TerrainLayer::TerrainLayer(const TerrainLayer& src, bool copyBits) : m_name(src.m_name) {
    m_bitmap = std::make_unique<fmt::PicImage>();
    // OpenMA: a source without a bitmap gives an empty one (the original
    // reads through its pointer).
    const fmt::PicImage empty;
    const fmt::PicImage& from = src.m_bitmap ? *src.m_bitmap : empty;
    // MA 0x001fbab0: the bytes per pixel; 2 makes A4R4G4B4 (3), anything
    // else A8R8G8B8 (0).
    const std::uint32_t format = from.bytesPerPixel == 2 ? fmt::pic::kA4R4G4B4 : fmt::pic::kA8R8G8B8;
    if (copyBits)
        *m_bitmap = from; // MA 0x001fd670 mgBitmap::CopyFrom
    else
        *m_bitmap =
            fmt::allocatePic(from.width, from.height, format, 1); // MA 0x001fcf90, cleared (0x001fcba0)
    m_usedBits = src.m_usedBits;
    m_byte20 = src.m_byte20;
    for (const TerrainBitfield& bitfield : src.m_bitfields)
        m_bitfields.push_back(bitfield); // MA 0x00191c50, 0x00191dd0 when the vector grows
}

// MA 0x00191670
TerrainLayer::~TerrainLayer() = default;

// MA 0x00191140 TerrainLayer::ReadBitfield
std::uint32_t TerrainLayer::readBitfield(const TerrainBitfield* bitfield, std::int32_t x,
                                         std::int32_t y) const {
    if (!m_bitmap)
        return 0;
    // MA 0x001fbbb0 mgBitmap::GetPixel16 (always succeeds).
    const std::int64_t offset = static_cast<std::int64_t>(m_bitmap->bytesPerPixel) * x +
                                static_cast<std::int64_t>(m_bitmap->pitch) * y;
    if (offset < 0 || static_cast<std::uint64_t>(offset) + 2 > m_bitmap->bits.size())
        return 0;
    const auto at = static_cast<std::size_t>(offset);
    const std::uint32_t pixel = static_cast<std::uint32_t>(m_bitmap->bits[at]) |
                                (static_cast<std::uint32_t>(m_bitmap->bits[at + 1]) << 8);
    if (bitfield == nullptr)
        return pixel;
    return (bitfield->mask & pixel) >> (static_cast<std::uint32_t>(bitfield->shift) & 0x1f);
}

// MA 0x00191180 TerrainLayer::SampleWorld (assembly read). Both world sizes
// are stored as floats before use; the bitmap's dimensions go through FILD
// and are stored as floats; each index is (dimension / size) * position in
// x87 precision, truncated by _ftol2.
std::uint32_t TerrainLayer::sampleWorld(const TerrainBitfield* bitfield, float x, float z) const {
    const engine::Terrain* terrain = MATerrain::terrain(); // MA 0x00387d38
    if (terrain == nullptr || !m_bitmap)
        return 0;
    const auto sizeX = static_cast<float>(terrain->worldSizeX()); // MA 0x00061280
    const auto sizeZ = static_cast<float>(terrain->worldSizeZ()); // MA 0x000612a0
    // MA 0x001fbb10 mgBitmap::Width, MA 0x001fbb20 mgBitmap::Height
    const auto width = static_cast<float>(static_cast<std::int32_t>(m_bitmap->width));
    const auto height = static_cast<float>(static_cast<std::int32_t>(m_bitmap->height));
    const std::int32_t px = ftol32(static_cast<X87>(width) / sizeX * x);
    const std::int32_t pz = ftol32(static_cast<X87>(height) / sizeZ * z);
    if (px >= 0 && static_cast<X87>(px) <= width && pz >= 0 && static_cast<X87>(pz) <= height)
        return readBitfield(bitfield, px, pz);
    return 0;
}

// MA 0x00191240 TerrainLayer::FindBitfield
const TerrainBitfield* TerrainLayer::findBitfield(std::string_view name) const {
    for (const TerrainBitfield& bitfield : m_bitfields)
        if (str::iequals(name, bitfield.name))
            return &bitfield;
    return nullptr;
}

// MA 0x00192180 (named MATerrainInfo::LoadLayerBitmap; assembly read)
bool TerrainLayer::loadProperties(const moe::PropertyBag& bag) {
    m_usedBits = bag.get(std::format("{}nUsedBits", m_name), Variant::makeInt32(0)).asInt32();
    m_bitmap.reset();
    const Variant none;
    const Variant& bits = bag.get(std::format("{}Bitmap", m_name), none);
    if (bits.type() == moe::VariantType::Blob) {
        // A new bitmap, loaded from the blob; a load that fails leaves it
        // empty (the answer is not read).
        m_bitmap = bitmapFromVariant(bits);
        if (!m_bitmap)
            m_bitmap = std::make_unique<fmt::PicImage>();
    }
    const std::int32_t count = bag.get(std::format("{}nBitfields", m_name), Variant::makeInt32(0)).asInt32();
    for (std::int32_t i = 0; i < count; ++i) {
        TerrainBitfield bitfield; // MA 0x0019b240
        bitfield.loadProperties(bag, m_name, i);
        m_bitfields.push_back(bitfield);
    }
    return true;
}

// MA 0x001916e0 (named MATerrainInfo::SaveLayerBitmap)
bool TerrainLayer::saveProperties(moe::PropertyBag& bag) const {
    const fmt::PicImage empty;
    const fmt::PicImage& bitmap = m_bitmap ? *m_bitmap : empty; // OpenMA: no bitmap saves an empty one
    bag.set(std::format("{}nUsedBits", m_name), Variant::makeInt32(m_usedBits));
    bag.set(std::format("{}nBits", m_name),
            Variant::makeInt32(static_cast<std::int32_t>(bitmap.bytesPerPixel << 3)));
    bag.set(std::format("{}Width", m_name), Variant::makeInt32(static_cast<std::int32_t>(bitmap.width)));
    bag.set(std::format("{}Height", m_name), Variant::makeInt32(static_cast<std::int32_t>(bitmap.height)));
    bag.set(std::format("{}Bitmap", m_name), g17_pending::mgBitmap_saveToVariant(bitmap));
    bag.set(std::format("{}nBitfields", m_name),
            Variant::makeInt32(static_cast<std::int32_t>(m_bitfields.size())));
    for (std::size_t i = 0; i < m_bitfields.size(); ++i)
        m_bitfields[i].saveProperties(bag, m_name, static_cast<std::int32_t>(i));
    return true;
}

} // namespace ma::game
