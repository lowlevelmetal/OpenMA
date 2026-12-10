#include "engine/render/mgVertexShader.h"

#include "core/Crc32.h"
#include "core/Matrix.h"
#include "engine/render/D3D.h"
#include "engine/render/E03Pending.h"
#include "engine/render/materials/VertexDeclaration.h"
#include "engine/render/mgD3DRenderer.h"
#include "fmt/IniFile.h"
#include "vfs/StreamIO.h"
#include "xgfx/Device.h"
#include "xgfx/XboxD3D.h"

#include <array>
#include <cstring>
#include <span>
#include <string>

namespace ma::engine {

// MA 0x00033b80 ParseFVFFlagsString
std::uint32_t parseFvfFlagsString(std::string_view text) {
    auto has = [&](std::string_view name) { return text.find(name) != std::string_view::npos; };
    std::uint32_t flags = has("FVF_POINT") ? fvf::kPoint : 0u;
    if (has("FVF_NORMAL"))
        flags |= fvf::kNormal;
    if (has("FVF_DIFFUSE"))
        flags |= fvf::kDiffuse;
    if (has("FVF_SPECULAR"))
        flags |= fvf::kSpecular;
    if (has("FVF_RHW"))
        flags |= fvf::kRhw;
    if (has("FVF_UV1"))
        flags |= fvf::kUv1;
    if (has("FVF_UV2"))
        flags |= fvf::kUv2;
    if (has("FVF_UV3"))
        flags |= fvf::kUv3;
    if (has("FVF_UV4"))
        flags |= fvf::kUv4;
    if (has("FVF_POINTSIZE"))
        flags |= fvf::kPointSize;
    return flags;
}

// MA 0x00033b20 FVFFlagsToD3DFVF
std::uint32_t fvfFlagsToD3DFvf(std::uint32_t flags) {
    std::uint32_t code = 0;
    if ((flags & fvf::kPoint) != 0)
        code = 0x2;
    if ((flags & fvf::kNormal) != 0)
        code |= 0x10;
    if ((flags & fvf::kDiffuse) != 0)
        code |= 0x40;
    if ((flags & fvf::kSpecular) != 0)
        code |= 0x80;
    if ((flags & fvf::kRhw) != 0)
        code = (code & ~0x2u) | 0x4;
    if ((flags & fvf::kUv1) != 0)
        code |= 0x100;
    if ((flags & fvf::kUv2) != 0)
        code |= 0x200;
    if ((flags & fvf::kUv3) != 0)
        code |= 0x300;
    if ((flags & fvf::kUv4) != 0)
        code |= 0x400;
    return code;
}

// --- mgD3DVertexShader ----------------------------------------------------------------------

// MA 0x0003e480 mgD3DVertexShader::mgD3DVertexShader
mgD3DVertexShader::mgD3DVertexShader(std::uint32_t fvfFlags) : m_fvf(fvfFlags) {}

// MA 0x0003e4d0 mgD3DVertexShader::~mgD3DVertexShader, MA 0x0003e680 (the
// deleting destructor of the resource interface)
mgD3DVertexShader::~mgD3DVertexShader() {
    mgD3DRenderer::instance();
    if (m_handle != 0) {
        if (xgfx::Device* d3d = d3dDevice())
            d3d->DeleteVertexShader(m_handle);
    }
}

// MA 0x0003e560 mgD3DVertexShader::SetData
void mgD3DVertexShader::setData(const std::uint32_t* declaration, const std::uint32_t* function) {
    std::size_t tokens = 0;
    while (declaration[tokens] != xgfx::D3DVSD_END)
        ++tokens;
    m_declaration.assign(declaration, declaration + tokens + 1);
    std::uint16_t instructions = 0;
    std::memcpy(&instructions, reinterpret_cast<const std::byte*>(function) + 2, sizeof(instructions));
    m_function.assign(function, function + std::size_t{instructions} * 4 + 1);
    m_hash = crc32::update(std::as_bytes(std::span(m_declaration)), crc32::kSeed);
    m_hash = crc32::update(std::as_bytes(std::span(m_function)), m_hash);
}

// MA 0x0003e610
bool mgD3DVertexShader::setDataChecked(const std::uint32_t* declaration, const std::uint32_t* function) {
    setData(declaration, function);
    return true;
}

// MA 0x0003e630 mgD3DVertexShader::Create
bool mgD3DVertexShader::create() {
    mgD3DRenderer::instance();
    xgfx::Device* d3d = d3dDevice();
    if (d3d == nullptr) // OpenMA: no device, no shader
        return false;
    return d3d->CreateVertexShader(m_declaration.data(), m_function.data(), &m_handle, 0);
}

// MA 0x0003e660 mgD3DVertexShader::Set
bool mgD3DVertexShader::set(std::uint32_t current) {
    mgD3DRenderer::instance();
    if (current != m_handle) {
        if (xgfx::Device* d3d = d3dDevice())
            d3d->SetVertexShader(m_handle);
    }
    return true;
}

// MA 0x0003e6b0 mgD3DVertexShader::SetTransformConstants. The Xbox's fast
// constant setters take the register plus 96 (0x60 for c0, 0x70 for c16).
bool mgD3DVertexShader::setTransformConstants() {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    Mat44 world = Mat44::identity();
    xgfx::Device* d3d = d3dDevice();
    if (d3d != nullptr)
        d3d->GetTransform(xgfx::D3DTS_WORLD, world);
    const Mat44* viewProjection = renderer->activeViewProjectionMatrix();
    // OpenMA: the original has no check (a camera is always active when
    // something draws).
    if (viewProjection != nullptr)
        world *= *viewProjection;
    world.transpose();
    if (d3d != nullptr) {
        d3d->SetVertexShaderConstant(0, &world, 4);
        const float c16[4] = {128.0f, 128.0f, 128.0f, 128.0f};
        d3d->SetVertexShaderConstant(16, c16, 1);
    }
    return true;
}

// --- VertexShaderCache ----------------------------------------------------------------------

// MA 0x00036520 (MA 0x002159e0 and 0x001b0050 free the table)
VertexShaderCache::~VertexShaderCache() {
    releaseAll();
    m_shaders.clear();
}

// MA 0x000365f0 VertexShaderCache::FindOrCreate
mgD3DVertexShader* VertexShaderCache::findOrCreate(const std::uint32_t* declaration,
                                                   const std::uint32_t* function, std::uint32_t fvfFlags) {
    const std::uint32_t key = hashVertexShader(declaration, function); // MA 0x0003e420
    mgD3DVertexShader* shader = nullptr;
    const auto found = m_shaders.find(key);
    if (found != m_shaders.end()) {
        shader = found->second;
    } else {
        shader = new mgD3DVertexShader(fvfFlags);
        shader->setDataChecked(declaration, function);
        shader->create();
        m_shaders[shader->hash()] = shader; // MA 0x00036580
        shader->addRef();
    }
    shader->addRef();
    return shader;
}

// MA 0x00036740 VertexShaderCache::CreateFromFVF
mgD3DVertexShader* VertexShaderCache::createFromFvf(std::uint32_t fvfFlags, const std::uint32_t* function) {
    std::array<std::uint32_t, 256> declaration{};         // 1024 bytes on the original's stack
    fvfToVertexDeclaration(fvfFlags, declaration.data()); // MA 0x0003e370
    return findOrCreate(declaration.data(), function, fvfFlags);
}

// MA 0x00036780 VertexShaderCache::CreateFromDecl
mgD3DVertexShader* VertexShaderCache::createFromDecl(const std::uint32_t* declaration,
                                                     const std::uint32_t* function) {
    return findOrCreate(declaration, function, 0);
}

namespace {

// The whole file through the engine's stream (IniFile::Load reads it the
// same way).
bool readWholeFile(vfs::FileManager* files, std::string_view path, std::uint32_t flags,
                   std::vector<std::byte>& out) {
    vfs::StreamIO stream;
    if (!stream.open(files, path, flags))
        return false;
    out.resize(stream.size());
    if (!out.empty() && stream.read(out) == 0)
        return false;
    stream.close();
    return true;
}

} // namespace

// MA 0x000367a0 VertexShaderCache::ParseShaderFile
mgD3DVertexShader* VertexShaderCache::parseShaderFile(vfs::FileManager* files, std::string_view path) {
    std::vector<std::byte> text;
    if (!readWholeFile(files, path, vfs::StreamIO::kRead, text))
        return nullptr;
    fmt::IniFile ini;
    ini.parse(text);
    if (!ini.findSection("[shader]"))
        return nullptr;
    const auto flagsText = ini.findKey("FVFflags");
    if (!flagsText)
        return nullptr;
    mgD3DRenderer::instance();
    const std::string flagsCopy(*flagsText);
    const std::uint32_t flags = parseFvfFlagsString(flagsCopy);
    std::string codePath;
    if (ini.scan("XCodeFile", " \"%[^\"]", &codePath) == 0)
        return nullptr;
    vfs::StreamIO stream;
    if (!stream.open(files, codePath, vfs::StreamIO::kRead))
        return nullptr;
    std::array<std::uint32_t, 256> program{};
    // OpenMA: at most the buffer's 1024 bytes (the original reads the whole
    // file into it).
    const std::uint32_t words = std::min<std::uint32_t>(stream.size() >> 2, 256);
    stream.read(std::as_writable_bytes(std::span(program.data(), words)));
    stream.close();
    return createFromFvf(flags, program.data());
}

// MA 0x00036210
bool VertexShaderCache::releaseAll() {
    for (auto& [key, shader] : m_shaders) {
        (void)key;
        // The cache's reference; one still held elsewhere is deleted anyway
        // through the resource interface's deleting destructor.
        if (shader->release() > 0)
            delete static_cast<RefCountedResource*>(shader);
    }
    // The entries stay (the destructor clears the table, MA 0x002159e0).
    return true;
}

} // namespace ma::engine
