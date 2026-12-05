// MA 0x000343d0 LoadCubeTextureFromFile and its D3DX replacement
// (engine/render/mgD3DRenderer.h).
#include "core/Log.h"
#include "engine/render/mgD3DRenderer.h"
#include "fmt/DdsImage.h"
#include "vfs/StreamIO.h"
#include "xgfx/Device.h"
#include "xgfx/Resources.h"
#include "xgfx/Swizzle.h"
#include "xgfx/XboxD3D.h"

#include <span>
#include <string>
#include <vector>

namespace ma::engine {

namespace {

std::uint32_t dxtFormat(fmt::DdsFormat format) {
    switch (format) {
    case fmt::DdsFormat::Dxt1:
        return xgfx::D3DFMT_DXT1;
    case fmt::DdsFormat::Dxt2:
    case fmt::DdsFormat::Dxt3:
        return xgfx::D3DFMT_DXT3;
    case fmt::DdsFormat::Dxt4:
    case fmt::DdsFormat::Dxt5:
        return xgfx::D3DFMT_DXT5;
    default:
        return xgfx::D3DFMT_UNKNOWN;
    }
}

// OpenMA (the D3DX replacement): a cube texture from a DDS image, inferred
// from D3DXCreateCubeTextureFromFileInMemoryEx's documented behaviour with
// D3DX_DEFAULT size, format and filters: the file's width as the edge, its
// format, its levels. Square DXT faces are copied as blocks; anything else
// is decoded and stored as swizzled A8R8G8B8, a face of another height
// scaled to the edge by nearest texels.
std::unique_ptr<xgfx::Texture> cubeFromDds(xgfx::Device& device, const fmt::DdsImage& image,
                                           std::string* error) {
    if (!image.cube || image.faces != 6) {
        *error = "not a cube map";
        return nullptr;
    }
    const std::uint32_t edge = image.width;
    const bool square = image.width == image.height;
    const std::uint32_t blockFormat = square ? dxtFormat(image.format) : xgfx::D3DFMT_UNKNOWN;
    const std::uint32_t format = blockFormat != xgfx::D3DFMT_UNKNOWN ? blockFormat : xgfx::D3DFMT_A8R8G8B8;
    auto cube = device.CreateCubeTexture(edge, image.levels, 0, format);
    if (!cube) {
        *error = device.lastError();
        return nullptr;
    }
    for (std::uint32_t face = 0; face < 6; ++face) {
        for (std::uint32_t level = 0; level < image.levels; ++level) {
            const fmt::DdsSurface* surface = image.surface(face, level);
            if (surface == nullptr) {
                *error = "a face or level is missing";
                return nullptr;
            }
            if (blockFormat != xgfx::D3DFMT_UNKNOWN) {
                cube->SetLevelData(level, face,
                                   std::span(image.data).subspan(surface->offset, surface->size));
                continue;
            }
            std::vector<std::uint8_t> rgba;
            if (!fmt::decodeDdsSurface(image, face, level, rgba, error))
                return nullptr;
            const std::uint32_t side = std::max<std::uint32_t>(edge >> level, 1);
            std::vector<std::uint8_t> bgra(std::size_t{side} * side * 4);
            for (std::uint32_t y = 0; y < side; ++y) {
                const std::uint32_t sy = std::min(surface->height - 1, y * surface->height / side);
                for (std::uint32_t x = 0; x < side; ++x) {
                    const std::uint32_t sx = std::min(surface->width - 1, x * surface->width / side);
                    const std::uint8_t* in = &rgba[(std::size_t{sy} * surface->width + sx) * 4];
                    std::uint8_t* out = &bgra[(std::size_t{y} * side + x) * 4];
                    out[0] = in[2];
                    out[1] = in[1];
                    out[2] = in[0];
                    out[3] = in[3];
                }
            }
            std::vector<std::uint8_t> swizzled(bgra.size());
            xgfx::swizzle(bgra.data(), side, side, 4, swizzled.data());
            cube->SetLevelData(level, face, std::as_bytes(std::span(swizzled)));
        }
    }
    return cube;
}

} // namespace

// MA 0x000343d0 LoadCubeTextureFromFile: the file opened with flags 9 (read,
// whole), its bytes handed to the D3DX loader; true when it succeeded.
bool loadCubeTextureFromFile(xgfx::Device* device, vfs::FileManager* files, const char* path,
                             std::unique_ptr<xgfx::Texture>* out) {
    vfs::StreamIO stream;
    if (!stream.open(files, path, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile))
        return false;
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    stream.close();
    if (device == nullptr) // OpenMA: no device, no texture
        return false;
    std::string error;
    const auto image = fmt::readDds(bytes, &error);
    if (image)
        *out = cubeFromDds(*device, *image, &error);
    if (!image || *out == nullptr) {
        log::warn("render: cannot load the cube map {}: {}", path, error);
        return false;
    }
    return true;
}

} // namespace ma::engine
