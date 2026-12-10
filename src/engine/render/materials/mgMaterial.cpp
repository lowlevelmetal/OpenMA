#include "engine/render/materials/mgMaterial.h"

#include "core/StringUtil.h"
#include "core/X87.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/Memory.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgTexture.h"
#include "engine/render/materials/MaterialManager.h"
#include "engine/render/mgD3DRenderer.h"
#include "fmt/IniFile.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"
#include "xgfx/Device.h"

#include <bit>
#include <cstring>
#include <string>
#include <vector>

namespace ma::engine {

namespace {

namespace x = xgfx;

mem::Heap* g_materialHeap = nullptr; // 0x367900

// The colour setters' constants: 1/255 (0x002e97f4) and 1/510.
const float kInv255 = std::bit_cast<float>(0x3b808081u);
const float kInv510 = std::bit_cast<float>(0x3b008081u);

float scaled(std::uint8_t byte, float k) {
    return static_cast<float>(static_cast<X87>(byte) * static_cast<X87>(k));
}

// MA 0x001ff510 IniFile::Load (the fmt module's reader has no file layer):
// the file opened with flags 9 and parsed whole.
bool loadIni(fmt::IniFile& ini, vfs::FileManager* files, std::string_view path) {
    FrameHashTable::get();
    vfs::StreamIO stream;
    if (!stream.open(files, path, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile)) {
        FrameHashTable::get();
        return false;
    }
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    ini.parse(bytes);
    stream.close();
    FrameHashTable::get();
    return true;
}

} // namespace

// MA 0x0003a550 MaterialHeap::Alloc (the heap only; OpenMA allocates with
// the C++ allocator)
mem::Heap* materialHeap() {
    mem::createHeapOnce(g_materialHeap, 0x7fffffff, "GraphRend\\Materials", 0x1000);
    return g_materialHeap;
}

void* mgMaterial::operator new(std::size_t size) {
    materialHeap();
    return ::operator new(size);
}

void mgMaterial::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// mgD3DTexture +0x20 (unit E04; made by MA 0x0003e8a0). OpenMA: null for
// no texture.
xgfx::Texture* d3dTextureOf(mgTexture* texture) {
    return texture != nullptr ? texture->d3dTexture() : nullptr;
}

std::uint32_t rendererFogColor() {
    std::uint8_t color[4] = {};
    float start = 0.0f;
    float end = 0.0f;
    mgD3DRenderer::instance()->getFog(color, &start, &end); // slot 51
    std::uint32_t word = 0;
    std::memcpy(&word, color, sizeof(word));
    return word;
}

// MA 0x0003fbe0 BaseMaterial::ParseTiling (MA 0x000433d0, MA 0x00042370)
bool parseTiling(fmt::IniFile& ini, std::uint32_t* addressU, std::uint32_t* addressV) {
    const auto value = ini.findKey("base_tiling");
    if (!value)
        return false;
    const auto has = [&](std::string_view name) { return value->find(name) != std::string_view::npos; };
    if (has("U_WRAP"))
        *addressU = x::D3DTADDRESS_WRAP;
    if (has("U_MIRROR"))
        *addressU = x::D3DTADDRESS_MIRROR;
    if (has("U_CLAMP"))
        *addressU = x::D3DTADDRESS_CLAMP;
    if (has("V_WRAP"))
        *addressV = x::D3DTADDRESS_WRAP;
    if (has("V_MIRROR"))
        *addressV = x::D3DTADDRESS_MIRROR;
    if (has("V_CLAMP"))
        *addressV = x::D3DTADDRESS_CLAMP;
    return true;
}

// --- Construction ----------------------------------------------------------------------------

// MA 0x0003cdb0 mgMaterial::mgMaterial (MA 0x0003d0f0 constructs each state)
mgMaterial::mgMaterial(MaterialManager* owner) : CachedResource(owner) {
    m_state.construct();
    m_instance.construct();
    m_passCount = 1;
    m_correctShading = false;
    m_d3dMaterial = {};
    m_d3dMaterial.Diffuse = {1.0f, 1.0f, 1.0f, 0.5f};
    m_d3dMaterial.Ambient = {1.0f, 1.0f, 1.0f, 0.5f};
    m_d3dMaterial.Specular.a = 1.0f;
    m_baseDiffuse = {1.0f, 1.0f, 1.0f, 0.5f};
    m_state.setDefaults();
    m_instance.setDefaults();
    // MA 0x0003ad50. OpenMA: a material without a manager (tests) is in no
    // list.
    if (owner != nullptr)
        owner->link(this);
}

// MA 0x0003c3a0 mgMaterial::~mgMaterial: the resource interface's
// destructor removes it from its manager.
mgMaterial::~mgMaterial() = default;

MaterialManager* mgMaterial::manager() const {
    return static_cast<MaterialManager*>(owner());
}

// --- mgMaterialBase's slots ------------------------------------------------------------------

// MA 0x0003c3f0 mgMaterial::Clone
bool mgMaterial::clone(mgMaterialBase** out) {
    MaterialManager* owner = manager();
    // OpenMA: the original calls its owner unchecked.
    if (owner != nullptr && owner->createByType(type(), out)) {
        if ((*out)->copyFrom(*this)) // slot 3
            return true;
        (*out)->release(); // slot 14
    }
    *out = nullptr;
    return false;
}

// MA 0x0003c440 mgMaterial::CopyFrom
bool mgMaterial::copyFrom(const mgMaterialBase& other) {
    const auto& from = static_cast<const mgMaterial&>(other);
    if (this != &from) {
        m_d3dMaterial = from.m_d3dMaterial;
        m_baseDiffuse = from.m_baseDiffuse;
        m_state = from.m_state;
        m_instance = from.m_instance;
        m_passCount = from.m_passCount;
        if (from.isUnique()) // resource slot 7
            setUnique(true); // MA 0x00026920
    }
    return true;
}

// MA 0x0003c720
bool mgMaterial::setRenderState(const MaterialRenderState& state) {
    mgD3DRenderer::instance()->flushCachedMaterial(this); // MA 0x00034ac0
    if (&state != &m_state)                               // MA 0x0003d130
        m_state = state;
    postLoad(); // slot 22
    return true;
}

// MA 0x0003c5c0
bool mgMaterial::setDiffuse(const std::uint8_t* bgr) {
    m_baseDiffuse.r = scaled(bgr[2], kInv255);
    m_baseDiffuse.g = scaled(bgr[1], kInv255);
    m_baseDiffuse.b = scaled(bgr[0], kInv255);
    return true;
}

// MA 0x0003c610
bool mgMaterial::setSelfIllumination(const std::uint8_t* bgr) {
    m_d3dMaterial.Emissive.r = scaled(bgr[2], kInv510);
    m_d3dMaterial.Emissive.g = scaled(bgr[1], kInv510);
    m_d3dMaterial.Emissive.b = scaled(bgr[0], kInv510);
    return true;
}

// MA 0x0003c660
bool mgMaterial::setSpecular(float power, float strength, const std::uint8_t* bgr) {
    const X87 s = strength;
    m_d3dMaterial.Specular.r = static_cast<float>(static_cast<X87>(bgr[2]) * s * static_cast<X87>(kInv255));
    m_d3dMaterial.Specular.g = static_cast<float>(static_cast<X87>(bgr[1]) * s * static_cast<X87>(kInv255));
    m_d3dMaterial.Power = power;
    m_d3dMaterial.Specular.b = static_cast<float>(static_cast<X87>(bgr[0]) * s * static_cast<X87>(kInv255));
    return true;
}

// MA 0x0003c840 (the scale 255.0f at 0x002e8518)
void mgMaterial::diffuse(std::uint8_t* bgra) const {
    const X87 k = 255.0f;
    const auto blue = static_cast<std::uint8_t>(ftol32(static_cast<X87>(m_baseDiffuse.b) * k));
    const auto green = static_cast<std::uint8_t>(ftol32(static_cast<X87>(m_baseDiffuse.g) * k));
    const auto red = static_cast<std::uint8_t>(ftol32(static_cast<X87>(m_baseDiffuse.r) * k));
    bgra[2] = red;
    bgra[0] = blue;
    bgra[1] = green;
    bgra[3] = 0xff;
}

// --- mgMaterial's slots ----------------------------------------------------------------------

// MA 0x0003cea0 mgMaterial::SetupPass
bool mgMaterial::setupPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) {
    std::int32_t passes = m_passCount;
    const std::uint32_t wireframe = (m_instance.bits >> 5) & 3;
    if (wireframe == 3)
        passes = passes + 1;
    else if (wireframe == 2)
        passes = 1;
    if (wireframe == 2 || (wireframe == 3 && pass == passes - 1)) {
        setupLighting(pass, m_instance, device); // slot 23
        return setupWireframePass(device);
    }
    if (pass == 0) {
        setupLighting(0, m_instance, device); // slot 23
        applyMaterial(0, device);             // slot 24
    }
    return setupClassPass(pass, stage, device); // slot 25
}

// MA 0x002134c0
bool mgMaterial::endPass(std::int32_t stage, xgfx::Device* device) {
    (void)stage;
    (void)device;
    return true;
}

// MA 0x0003c560
bool mgMaterial::setInstanceState(const MaterialRenderState& state) {
    m_instance = state;
    return true;
}

// MA 0x0003c5a0
bool mgMaterial::resetInstanceState() {
    m_instance = m_state;
    return true;
}

// MA 0x00071750
bool mgMaterial::parseParams(fmt::IniFile& ini) {
    (void)ini;
    return true;
}

// MA 0x0003c750 mgMaterial::SetupLighting (the constants 0.0f, 1.0f and
// 0.5f at 0x002e83ac, 0x002e8dc0, 0x002e9e64)
bool mgMaterial::setupLighting(std::int32_t pass, const MaterialRenderState& instance, xgfx::Device* device) {
    (void)pass;
    (void)device;
    RenderStateCache::instance().setRenderState(x::D3DRS_SPECULARENABLE,
                                                m_d3dMaterial.Power > 0.0f ? 1u : 0u);
    // The scale counts when the instance sets one other than 1 (a NaN scales).
    if ((instance.mask & MaterialRenderState::kScaleSet) != 0 && !(instance.scale == 1.0f)) {
        const X87 s = instance.scale;
        m_d3dMaterial.Diffuse.r = static_cast<float>(s * m_baseDiffuse.r);
        m_d3dMaterial.Diffuse.g = static_cast<float>(s * m_baseDiffuse.g);
        m_d3dMaterial.Diffuse.b = static_cast<float>(s * m_baseDiffuse.b);
    } else {
        m_d3dMaterial.Diffuse = m_baseDiffuse;
    }
    const std::uint32_t blend = instance.blend();
    if (blend == 2 || blend == 4 || blend == 3)
        m_d3dMaterial.Diffuse.a = static_cast<float>(static_cast<X87>(instance.alpha) * 0.5f);
    else
        m_d3dMaterial.Diffuse.a = 0.5f;
    m_d3dMaterial.Ambient = m_d3dMaterial.Diffuse;
    return instance.apply();
}

// MA 0x0003c830
bool mgMaterial::applyMaterial(std::int32_t pass, xgfx::Device* device) {
    (void)pass;
    (void)device;
    if (x::Device* d3d = d3dDevice())
        d3d->SetMaterial(m_d3dMaterial);
    return true;
}

// --- The resource interface ------------------------------------------------------------------

// MA 0x0003d030 mgMaterial::LoadFile
bool mgMaterial::loadResource(const char* path) {
    bool loaded = false;
    fmt::IniFile ini;
    vfs::FileManager* files = manager() != nullptr ? manager()->fileManager() : nullptr;
    std::string folder;
    std::string file;
    if (auto parts = vfs::path::split(path != nullptr ? path : "")) {
        folder = std::move(parts->dir);
        file = std::move(parts->file);
    }
    vfs::CurrentDirectory* cwd = files != nullptr ? &files->currentDirectory() : nullptr;
    if (cwd != nullptr)
        cwd->push(folder);
    FrameHashTable::get();
    if (loadIni(ini, files, file)) {
        FrameHashTable::get();
        loaded = load(ini);
    }
    if (cwd != nullptr)
        cwd->pop();
    return loaded;
}

// MA 0x0003c510
bool mgMaterial::cloneResource(CachedResource** out) {
    mgMaterialBase* copy = nullptr;
    clone(&copy); // primary slot 2
    *out = copy != nullptr ? static_cast<mgMaterial*>(copy) : nullptr;
    return *out != nullptr;
}

// --- Loading ---------------------------------------------------------------------------------

// MA 0x0003cf40 mgMaterial::Load
bool mgMaterial::load(fmt::IniFile& ini) {
    FrameHashTable::get();
    const float version = ini.getFileVersion();
    if (version == 0.0f)
        return false;
    if (ini.findSection("[fileinfo]")) {
        bool unique = false;
        ini.getBool("unique", unique);
        if (unique)
            setUnique(true); // MA 0x00026920
    }
    if (!ini.findSection("[material]"))
        return false;
    if (!parseDiffuse(ini))
        return false;
    if (2.0f <= version) {
        if (!parseSpecular(ini))
            return false;
        if (!parseTwoSided(ini))
            return false;
    }
    if (!parseShading(ini) || !parseBlending(ini))
        return false;
    FrameHashTable::get();
    if (!parseParams(ini)) // slot 21
        return false;
    postLoad(); // slot 22
    return true;
}

// MA 0x0003c970 mgMaterial::ParseDiffuse
bool mgMaterial::parseDiffuse(fmt::IniFile& ini) {
    int r = 0;
    int g = 0;
    int b = 0;
    if (ini.scan("diff_color", " %i, %i, %i", &r, &g, &b) != 3)
        return false;
    const std::uint8_t diffuseBytes[3] = {static_cast<std::uint8_t>(b), static_cast<std::uint8_t>(g),
                                          static_cast<std::uint8_t>(r)};
    setDiffuse(diffuseBytes); // slot 6
    if (ini.scan("selfillum_color", " %i, %i, %i", &r, &g, &b) == 3) {
        const std::uint8_t selfBytes[3] = {static_cast<std::uint8_t>(b), static_cast<std::uint8_t>(g),
                                           static_cast<std::uint8_t>(r)};
        setSelfIllumination(selfBytes); // slot 7
    }
    return true;
}

// MA 0x0003ca30 mgMaterial::ParseSpecular
bool mgMaterial::parseSpecular(fmt::IniFile& ini) {
    float shininess = 0.0f;
    if (ini.scan("shininess", " %f", &shininess) != 0) {
        if (shininess <= 0.0f)
            return true;
        float strength = 0.0f;
        int r = 0;
        int g = 0;
        int b = 0;
        if (ini.scan("shin_strength", " %f", &strength) != 0 &&
            ini.scan("spec_color", " %i, %i, %i", &r, &g, &b) == 3) {
            const std::uint8_t bytes[3] = {static_cast<std::uint8_t>(b), static_cast<std::uint8_t>(g),
                                           static_cast<std::uint8_t>(r)};
            setSpecular(shininess, strength, bytes); // slot 8
            return true;
        }
    }
    return false;
}

// MA 0x0003cb00 mgMaterial::ParseTwoSided
bool mgMaterial::parseTwoSided(fmt::IniFile& ini) {
    bool twoSided = false;
    if (!ini.getBool("two_sided", twoSided))
        return false;
    m_state.bits ^= ((twoSided ? 1u : 0u) << 9 ^ m_state.bits) & MaterialRenderState::kTwoSided;
    m_state.mask |= MaterialRenderState::kTwoSidedSet;
    return true;
}

// MA 0x0003cb60 mgMaterial::ParseShading
bool mgMaterial::parseShading(fmt::IniFile& ini) {
    bool found = false;
    std::string word;
    if (ini.scan("shading", " %s", &word) != 0) {
        found = true;
        if (str::iequals(word, "gouraud")) {
            m_state.bits |= 3;
            m_state.mask |= MaterialRenderState::kShadingSet;
        } else if (str::iequals(word, "flat")) {
            m_state.bits = (m_state.bits & ~1u) | 2;
            m_state.mask |= MaterialRenderState::kShadingSet;
        } else if (str::iequals(word, "none")) {
            m_state.bits = (m_state.bits & ~2u) | 1;
            m_state.mask |= MaterialRenderState::kShadingSet;
        }
    }
    ini.getBool("correct_shading", m_correctShading);
    return found;
}

// MA 0x0003cc40 mgMaterial::ParseBlending
bool mgMaterial::parseBlending(fmt::IniFile& ini) {
    std::string word;
    if (ini.scan("blending", " %s", &word) == 0)
        return false;
    if (str::iequals(word, "normal")) {
        m_state.bits = (m_state.bits & 0xffffffe7u) | 0x404;
        m_state.mask |= 0x102;
    } else if (str::iequals(word, "alpha")) {
        m_state.bits = (m_state.bits & 0xfffffbebu) | 0x8;
        m_state.mask |= 0x102;
    } else if (str::iequals(word, "additive")) {
        m_state.bits = (m_state.bits & 0xfffffbefu) | 0xc;
        m_state.mask |= 0x102;
    } else if (str::iequals(word, "subtractive")) {
        m_state.bits = (m_state.bits & 0xfffffbf3u) | 0x10;
        m_state.mask |= 0x102;
    }
    float opacity = 0.0f;
    if (ini.scan("opacity", " %f", &opacity) == 0)
        return false;
    // Taken in [0, 1] (ordered comparisons: a NaN is not taken).
    if (opacity >= 0.0f && (opacity < 1.0f || opacity == 1.0f)) {
        m_state.alpha = opacity;
        m_state.mask |= MaterialRenderState::kAlphaSet;
    }
    return true;
}

// --- Not virtual -----------------------------------------------------------------------------

// MA 0x0003c6c0 mgMaterial::GetPassCount
std::int32_t mgMaterial::passCount() const {
    const std::int32_t passes = m_passCount;
    const std::uint32_t wireframe = (m_instance.bits >> 5) & 3;
    if (wireframe == 3)
        return passes + 1;
    if (wireframe == 2)
        return 1;
    return passes;
}

// MA 0x0003c8a0 mgMaterial::SetupWireframePass
bool mgMaterial::setupWireframePass(xgfx::Device* device) {
    (void)device;
    x::D3DMATERIAL8 white{};
    white.Diffuse = {1.0f, 1.0f, 1.0f, 1.0f};
    white.Ambient = {1.0f, 1.0f, 1.0f, 1.0f};
    if (x::Device* d3d = d3dDevice())
        d3d->SetMaterial(white);
    RenderStateCache& cache = RenderStateCache::instance();
    cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    cache.setRenderState(x::D3DRS_SRCBLEND, x::D3DBLEND_ONE);
    cache.setRenderState(x::D3DRS_DESTBLEND, x::D3DBLEND_ZERO);
    cache.setRenderState(x::D3DRS_LIGHTING, 0);
    cache.setRenderState(x::D3DRS_FILLMODE, x::D3DFILL_WIREFRAME);
    cache.setRenderState(x::D3DRS_ZBIAS, 2);
    return true;
}

// MA 0x0003fd20 (and MA 0x00043640 after its own test)
void mgMaterial::switchToAlphaBlending() {
    m_state.bits = (m_state.bits & 0xfffffbebu) | 0x8;
    m_state.mask |= 0x102;
    m_state.setAlpha(1.0f); // MA 0x0003c330
    m_state.bits |= MaterialRenderState::kZWrite;
    m_state.mask |= MaterialRenderState::kZWriteSet;
}

} // namespace ma::engine
