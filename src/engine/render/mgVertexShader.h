#pragma once

// Vertex shaders (render map 8.2; vtables map 7.4): the abstract vertex
// shader (vtable 0x2eab54, 5 slots), mgD3DVertexShader (vtable 0x2eab68 and
// its resource interface at +4, vtable 0x2eab80; 0x28 bytes), the renderer's
// cache of them (VertexShaderCache, 0x14 bytes at mgD3DRenderer +0x2c) and
// the engine's FVF flag helpers.
//
// A shader is a D3DVSD declaration and an NV2A program (an XVU header: the
// type 0x2078 and the instruction count, then 16 bytes an instruction). The
// cache keys them by the CRC of both; the game creates its 14 embedded
// programs through it (census map 4.12; EmbeddedPrograms.h).

#include "engine/core/RefCountedResource.h"

#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

// The engine's FVF flags (ParseFVFFlagsString).
namespace fvf {
inline constexpr std::uint32_t kPoint = 0x1;
inline constexpr std::uint32_t kNormal = 0x2;
inline constexpr std::uint32_t kPointSize = 0x4;
inline constexpr std::uint32_t kDiffuse = 0x8;
inline constexpr std::uint32_t kSpecular = 0x10;
inline constexpr std::uint32_t kRhw = 0x20;
inline constexpr std::uint32_t kUv1 = 0x1000;
inline constexpr std::uint32_t kUv2 = 0x2000;
inline constexpr std::uint32_t kUv3 = 0x4000;
inline constexpr std::uint32_t kUv4 = 0x8000;
} // namespace fvf

// MA 0x00033b80 ParseFVFFlagsString: the flags whose names the text holds
// ("FVF_POINT", "FVF_NORMAL", "FVF_DIFFUSE", "FVF_SPECULAR", "FVF_RHW",
// "FVF_UV1".."FVF_UV4", "FVF_POINTSIZE"; substrings, so "FVF_POINTSIZE"
// sets FVF_POINT too).
std::uint32_t parseFvfFlagsString(std::string_view text);
// MA 0x00033b20 FVFFlagsToD3DFVF: the D3DFVF code (XYZ 2, NORMAL 0x10,
// DIFFUSE 0x40, SPECULAR 0x80, XYZRHW 4 in place of XYZ, TEX1-4 0x100-0x400;
// the point size has none).
std::uint32_t fvfFlagsToD3DFvf(std::uint32_t flags);

// The abstract vertex shader, vtable 0x2eab54. Objects are deleted through
// their resource interface (mgD3DVertexShader's RefCountedResource at +4).
class mgVertexShader {
public:
    virtual int refCount() const = 0;         // slot 0
    virtual void addRef() = 0;                // slot 1
    virtual int release() = 0;                // slot 2
    virtual bool setTransformConstants() = 0; // slot 3
    virtual std::uint32_t fvf() const = 0;    // slot 4

protected:
    mgVertexShader() = default;
    ~mgVertexShader() = default;
    mgVertexShader(const mgVertexShader&) = delete;
    mgVertexShader& operator=(const mgVertexShader&) = delete;
};

class mgD3DVertexShader : public mgVertexShader, public RefCountedResource {
public:
    // MA 0x0003e480 mgD3DVertexShader::mgD3DVertexShader(fvf): no handle, no
    // data.
    explicit mgD3DVertexShader(std::uint32_t fvf);
    // MA 0x0003e4d0 mgD3DVertexShader::~mgD3DVertexShader (the resource
    // interface's slot 0, MA 0x0003e680, deletes): the device's shader
    // deleted, the copies freed.
    ~mgD3DVertexShader() override;

    // slots 0-2: MA 0x0003c4e0, 0x0003c4f0, 0x0003c500, the resource
    // interface's count (thunks to +4).
    int refCount() const override { return RefCountedResource::refCount(); }
    void addRef() override { RefCountedResource::addRef(); }
    int release() override { return RefCountedResource::release(); }
    // slot 3 MA 0x0003e6b0 mgD3DVertexShader::SetTransformConstants:
    // c0-c3 = transpose(world * the active camera's view * projection)
    // (renderer slot 70), c16 = (128, 128, 128, 128). Returns true.
    bool setTransformConstants() override;
    // slot 4 MA 0x00071680 (an /OPT:ICF getter of +0x10)
    std::uint32_t fvf() const override { return m_fvf; }
    // slot 5 MA 0x0003e660 mgD3DVertexShader::Set(current): SetVertexShader
    // of this one unless `current` is its handle already. Returns true.
    virtual bool set(std::uint32_t current);

    // MA 0x0003e560 mgD3DVertexShader::SetData(declaration, function): copies
    // of the declaration (up to its D3DVSD_END, included) and of the program
    // (the header and count * 16 bytes), the hash = CRC(declaration) then
    // CRC(program) from it.
    void setData(const std::uint32_t* declaration, const std::uint32_t* function);
    // MA 0x0003e610: setData, true.
    bool setDataChecked(const std::uint32_t* declaration, const std::uint32_t* function);
    // MA 0x0003e630 mgD3DVertexShader::Create: D3DDevice_CreateVertexShader
    // of the copies.
    bool create();

    std::uint32_t handle() const { return m_handle; }
    std::uint32_t hash() const { return m_hash; }
    const std::vector<std::uint32_t>& declaration() const { return m_declaration; }
    const std::vector<std::uint32_t>& function() const { return m_function; }

private:
    std::uint32_t m_handle = 0;               // +0x0c
    std::uint32_t m_fvf = 0;                  // +0x10
    std::uint32_t m_hash = 0;                 // +0x14
    std::vector<std::uint32_t> m_declaration; // +0x18 (+0x20 its size in bytes)
    std::vector<std::uint32_t> m_function;    // +0x1c (+0x24 its size in bytes)
};

class VertexShaderCache {
public:
    // MA 0x00036930 VertexShaderCache::VertexShaderCache: an empty hash map
    // (STLport's, 256 buckets asked for; MA 0x000366d0).
    VertexShaderCache() = default;
    // MA 0x00036520: releaseAll, then the map's storage.
    ~VertexShaderCache();
    VertexShaderCache(const VertexShaderCache&) = delete;
    VertexShaderCache& operator=(const VertexShaderCache&) = delete;

    // MA 0x000365f0 VertexShaderCache::FindOrCreate(declaration, function,
    // fvf): the shader of HashVertexShader(declaration, function) when the
    // map has it; otherwise a new one (SetData, Create) filed under its own
    // hash with the cache's reference. The caller gets a new reference.
    mgD3DVertexShader* findOrCreate(const std::uint32_t* declaration, const std::uint32_t* function,
                                    std::uint32_t fvf);
    // MA 0x00036740 VertexShaderCache::CreateFromFVF(fvf, function): the
    // declaration made from the FVF flags (FVFToVertexDeclaration).
    mgD3DVertexShader* createFromFvf(std::uint32_t fvf, const std::uint32_t* function);
    // MA 0x00036780 VertexShaderCache::CreateFromDecl: with fvf 0.
    mgD3DVertexShader* createFromDecl(const std::uint32_t* declaration, const std::uint32_t* function);
    // MA 0x000367a0 VertexShaderCache::ParseShaderFile(path): the "[shader]"
    // section's FVFflags and the XCodeFile it names, read whole (the
    // original reads the file's size / 4 dwords into a 1024-byte buffer;
    // OpenMA stops at the buffer) and made with CreateFromFVF. Null when
    // anything is missing. No retail file has the section (census 4.12).
    mgD3DVertexShader* parseShaderFile(vfs::FileManager* files, std::string_view path);
    // MA 0x00036210: every shader's cache reference released; a shader
    // still referenced elsewhere is deleted anyway.
    bool releaseAll();

    std::size_t size() const { return m_shaders.size(); }

private:
    // MA 0x00036580: the map's operator[] (STLport's hashtable; nothing
    // iterates it but releaseAll, whose order is not observable).
    std::unordered_map<std::uint32_t, mgD3DVertexShader*> m_shaders; // +0x00
};

} // namespace ma::engine
