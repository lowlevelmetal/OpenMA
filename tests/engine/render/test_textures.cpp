// Unit E04: the texture manager (MA 0x0003ad90, 0x0003b0e0-0x0003b990), the
// texture (MA 0x0003e7d0-0x0003fa54) and its conversion helpers, against the
// rules read from the listing (docs/parity/E04-textures-meshes.md). Making
// a D3D texture needs a device: the retail test does that.
#include "engine/render/BaseTiling.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/TextureManager.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgD3DTexture.h"
#include "fmt/IniFile.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

std::vector<std::string>& printed() {
    static std::vector<std::string> lines;
    return lines;
}

void capture(const char* format, ...) {
    char buffer[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    printed().emplace_back(buffer);
}

} // namespace

// MA 0x0003f070 ParseTextureConversionOptions: the options, case-insensitive,
// with the original's masks.
TEST(Textures, ConversionOptions) {
    std::uint32_t flags = 0x100;
    std::uint32_t dither = 0;
    float version = 0.0f;
    bool mipmaps = false;
    EXPECT_FALSE(parseTextureConversionOptions("/BD:565  /dt:FLOYD /ser /mipmaps /ver:2.5", &flags, &version,
                                               &mipmaps, &dither));
    EXPECT_EQ(flags, 0x1u); // 0x100 & 0xfffff8f9 | 1
    EXPECT_EQ(dither, 0xau);
    EXPECT_EQ(version, 2.5f);
    EXPECT_TRUE(mipmaps);
    // The kernels' masks keep some of the bits before them.
    dither = 7;
    parseTextureConversionOptions("/dt:way", &flags, &version, &mipmaps, &dither);
    EXPECT_EQ(dither, 0x1u); // 7 & ~6 | 1
    dither = 0xf;
    parseTextureConversionOptions("/dt:floyd", &flags, &version, &mipmaps, &dither);
    EXPECT_EQ(dither, 0xau); // 0xf & ~5 | 2
    dither = 0xf;
    parseTextureConversionOptions("/dt:none", &flags, &version, &mipmaps, &dither);
    EXPECT_EQ(dither, 0x0u);
    flags = 0x7;
    parseTextureConversionOptions("/bd:dxt5", &flags, &version, &mipmaps, &dither);
    EXPECT_EQ(flags, 0x500u);
    flags = 0x307;
    parseTextureConversionOptions("/bd:dxt1", &flags, &version, &mipmaps, &dither);
    EXPECT_EQ(flags, 0x100u); // 0x307 & 0xfffff9f8 | 0x100
    // An unknown option is reported; the rest still apply.
    flags = 0;
    EXPECT_TRUE(parseTextureConversionOptions("/what /bd:4444", &flags, &version, &mipmaps, &dither));
    EXPECT_EQ(flags, 3u);
    EXPECT_TRUE(parseTextureConversionOptions(nullptr, &flags, &version, &mipmaps, &dither));
    // A bad version number leaves it.
    version = 1.0f;
    parseTextureConversionOptions("/ver:x", &flags, &version, &mipmaps, &dither);
    EXPECT_EQ(version, 1.0f);
}

// MA 0x0003ee00 BitmapFlagsToD3DFormat.
TEST(Textures, BitmapFlagsToD3DFormat) {
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x000, true), 0x06u);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x000, false), 0x12u);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x001, true), 0x05u);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x001, false), 0x11u);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x002, true), 0x02u);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x002, false), 0x10u);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x003, true), 0x04u);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x003, false), 0x1du);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x006, true), 0x07u);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x006, false), 0x1eu);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x004, true), 0xffffffffu);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x100, false), 0x0cu);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x200, false), 0x0eu);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x300, true), 0x0eu);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x400, false), 0x0fu);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x500, false), 0x0fu);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x600, false), 0xffffffffu);
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x110, true), 0x0cu); // bit 4 is not looked at
    EXPECT_EQ(bitmapFlagsToD3DFormat(0x101, true), 0xffffffffu);
}

// MA 0x0003f370 (the defaults), MA 0x0003ad90 (the manager makes them), MA
// 0x0003b860 (the list), MA 0x0003e790 (the name), MA 0x0003e8a0 (no
// texture without a device).
TEST(Textures, TheManagerAndItsTextures) {
    TextureManager manager(nullptr);
    CachedResource* resource = manager.createResource("a.tif", 0);
    ASSERT_NE(resource, nullptr);
    ASSERT_EQ(manager.textures().size(), 1u);
    mgD3DTexture* texture = manager.textures().front().texture;
    EXPECT_EQ(static_cast<CachedResource*>(texture), resource);
    EXPECT_EQ(texture->format(), 5);
    EXPECT_FALSE(texture->isLinear());
    EXPECT_EQ(texture->name(), nullptr);
    EXPECT_EQ(texture->levelCount(), 0);
    EXPECT_EQ(texture->dataSize(), 0);
    std::int32_t w = -1, h = -1;
    EXPECT_FALSE(texture->getSize(&w, &h));
    void* bits = nullptr;
    std::int32_t pitch = 0;
    EXPECT_FALSE(texture->lockRect(&bits, &pitch, 0));
    EXPECT_FALSE(texture->unlockRect(0));
    EXPECT_FALSE(texture->setName("\\textures\\a.tif"));
    EXPECT_STREQ(texture->name(), "\\textures\\a.tif");
    EXPECT_FALSE(texture->create(64, 64, 1, 0, 0, 0)); // no device
    EXPECT_FALSE(texture->create(64, 64, 1, 19, 0, 0));
    EXPECT_TRUE(texture->beforeReset());
    EXPECT_TRUE(texture->unload()); // the name freed
    EXPECT_EQ(texture->name(), nullptr);
    EXPECT_EQ(texture->owner(), &manager);
    texture->addRef();
    EXPECT_EQ(texture->release(), 0); // deleted: out of the list
    EXPECT_TRUE(manager.textures().empty());
}

// MA 0x0003b0e0 Find, 0x0003b300 CreateTexture, 0x0003b3b0
// CreateRenderTarget, 0x0003b210 (before the reset) and 0x0003b240 (the
// memory) without a device or files: an empty name is found and leaves `out`
// alone; nothing else loads; a texture that cannot be made is deleted; a
// texture without memory counts 0x20 bytes.
TEST(Textures, TheManagerWithoutADevice) {
    TextureManager manager(nullptr);
    mgTexture* out = nullptr;
    EXPECT_TRUE(manager.find("", &out));
    EXPECT_EQ(out, nullptr);
    EXPECT_FALSE(manager.find("\\Textures\\a.tif", &out));
    EXPECT_FALSE(manager.find("\\Textures\\a.mgp", &out));
    EXPECT_FALSE(manager.find("\\Textures\\a.dds", &out));
    EXPECT_EQ(out, nullptr);
    EXPECT_FALSE(manager.createTexture(64, 64, 4, 0, 0, &out));
    EXPECT_FALSE(manager.createRenderTarget(64, 64, true, &out)); // asks the renderer for its settings
    EXPECT_EQ(out, nullptr);
    EXPECT_TRUE(manager.textures().empty());
    EXPECT_EQ(manager.memoryUsed(), 0);
    EXPECT_TRUE(manager.beforeReset());
    manager.createResource("a", 0);
    manager.createResource("b", 0);
    EXPECT_EQ(manager.memoryUsed(), 0x40);
    EXPECT_TRUE(manager.beforeReset()); // slot 11 of each: true
    manager.deleteAll();
    delete mgD3DRenderer::current();
    RenderStateCache::destroyInstance();
}

// MA 0x0003b420 TextureManager::DumpStats on an empty manager: the heading,
// the totals and the histogram; false (no memory used).
TEST(Textures, DumpStatsOfNoTextures) {
    TextureManager manager(nullptr);
    printed().clear();
    EXPECT_FALSE(manager.dumpStats(&capture));
    const std::vector<std::string> expected = {
        "Name, Format, WidthxHeight, Mip levels, Size in bytes, Ref count\n",
        "Summary:\n",
        "     Total Textures: 0, 0 KB\n",
        "    Textures Shared: 0, 0 KB\n",
        "           0-32 Bit: 0 KB\n",
        "           0-16 Bit: 0 KB\n",
        "           0-15 Bit: 0 KB\n",
        "           0-12 Bit: 0 KB\n",
        "           0-DXT'd : 0 KB\n",
        "           0-Other : 0 KB\n",
        "Textures with reference count:\n",
        "      Ref count 1: 0 textures\n",
        "      Ref count 2: 0 textures\n",
        "      Ref count 3: 0 textures\n",
        "      Ref count 4: 0 textures\n",
        "      Ref count 5: 0 textures\n",
        "      Ref count 6: 0 textures\n",
        "      Ref count 7: 0 textures\n",
        "      Ref count 8: 0 textures\n",
        "      Ref count 9: 0 textures\n",
        "      Ref count >=10: 0 textures\n"};
    EXPECT_EQ(printed(), expected);
    // A texture without memory is listed with its reference count.
    CachedResource* resource = manager.createResource("b", 0);
    mgD3DTexture* texture = manager.textures().front().texture;
    texture->setName("b.tif");
    texture->addRef();
    texture->addRef();
    printed().clear();
    EXPECT_FALSE(manager.dumpStats(&capture));
    ASSERT_GE(printed().size(), 2u);
    // The format of a texture without memory reads 0, which the XDK names
    // D3DFMT_L8 (MA 0x0003ae00).
    EXPECT_EQ(printed()[1], "b.tif, D3DFMT_L8, 0x0, 0, 0, 2\n");
    EXPECT_EQ(printed()[3], "     Total Textures: 1, 0 KB\n");
    EXPECT_EQ(printed()[4], "    Textures Shared: 1, 0 KB\n");
    EXPECT_EQ(printed()[10], "           1-Other : 0 KB\n");
    EXPECT_EQ(printed()[13], "      Ref count 2: 1 textures\n");
    (void)resource;
    texture->release();
    texture->release();
}

// MA 0x00042370: the "base_tiling" key's words, the last of each axis
// winning.
TEST(Textures, BaseTiling) {
    fmt::IniFile ini;
    ini.parse(std::string_view("[material]\r\nbase_tiling = U_MIRROR | V_CLAMP | U_WRAP\r\n"));
    ini.findSection("[material]");
    std::int32_t u = 0, v = 0;
    EXPECT_TRUE(parseBaseTiling(ini, &u, &v));
    EXPECT_EQ(u, kTilingMirror); // MIRROR is looked for after WRAP
    EXPECT_EQ(v, kTilingClamp);
    fmt::IniFile only;
    only.parse(std::string_view("[material]\r\nbase_tiling = V_WRAP\r\n"));
    only.findSection("[material]");
    u = 7;
    EXPECT_TRUE(parseBaseTiling(only, &u, &v));
    EXPECT_EQ(u, 7);
    EXPECT_EQ(v, kTilingWrap);
    fmt::IniFile none;
    none.parse(std::string_view("[material]\r\n"));
    none.findSection("[material]");
    EXPECT_FALSE(parseBaseTiling(none, &u, &v));
}
