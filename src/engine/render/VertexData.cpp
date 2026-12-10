#include "engine/render/VertexData.h"

#include "engine/core/Memory.h"
#include "engine/render/MeshManager.h"
#include "engine/render/mgVertexShader.h"
#include "fmt/ChunkIO.h"
#include "fmt/IniFile.h"
#include "fmt/Scan.h"
#include "vfs/StreamIO.h"
#include "xgfx/Device.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace ma::engine {

namespace {

mem::Heap* g_vertexGroupHeap = nullptr; // 0x367914 (0x367910 keeps the heap of the last allocation)

// The 'info' chunk of a .geomVert file (36 bytes).
struct VertexInfo {
    std::uint32_t version = 0;
    std::int32_t count = 0;
    std::uint32_t flags = 0;
    float min[3] = {};
    float max[3] = {};
};
static_assert(sizeof(VertexInfo) == 36);

// One " %f, %f, %f" (or " %f, %f") line per vertex of the section after the
// cursor, written `stride` bytes apart.
bool parseFloatLines(fmt::IniFile& ini, std::int32_t count, std::byte* out, std::int32_t stride,
                     int components) {
    for (std::int32_t i = 0; i < count; ++i) {
        const auto line = ini.nextKey(std::nullopt); // IniFile::NextKey(0)
        if (!line)                                   // OpenMA: the original hands sscanf a null string
            return false;
        float v[3] = {};
        const int read = components == 3 ? fmt::scan(*line, " %f, %f, %f", &v[0], &v[1], &v[2])
                                         : fmt::scan(*line, " %f, %f", &v[0], &v[1]);
        if (read != components)
            return false;
        std::memcpy(out, v, sizeof(float) * static_cast<std::size_t>(components));
        out += stride;
    }
    return true;
}

std::vector<std::byte> readWhole(vfs::StreamIO& stream) {
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    return bytes;
}

} // namespace

mem::Heap* vertexGroupHeap() {
    mem::createHeapOnce(g_vertexGroupHeap, 0x7fffffff, "GraphRend\\Geometry\\Vertices\\VertexGroup",
                        mem::kHeapUsePools);
    return g_vertexGroupHeap;
}

void* VertexData::operator new(std::size_t size) {
    vertexGroupHeap();
    return ::operator new(size);
}

void VertexData::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x000406e0 (the list push MA 0x00039fd0)
VertexData::VertexData(MeshManager* owner) : CachedResource(owner) {
    if (owner != nullptr) // OpenMA: a vertex group made without a manager (tests)
        m_node = owner->add(this);
}

// MA 0x000403e0 (MA 0x00040770 deleting)
VertexData::~VertexData() {
    if (MeshManager* owner = manager())
        owner->remove(m_node); // MA 0x00039e10
    if (m_created) {
        if (m_locked) {
            VertexBufferPool::instance().unlock(m_buffer); // MA 0x00045a40
            m_locked = false;
        }
        VertexBufferPool::instance().free(m_buffer, static_cast<std::uint32_t>(m_stride) *
                                                        static_cast<std::uint32_t>(m_count)); // MA 0x00046680
    }
}

MeshManager* VertexData::manager() const {
    return static_cast<MeshManager*>(owner());
}

// MA 0x00040380 VertexData::GetStride (fmt::vertexStride is the same rule)
std::int32_t VertexData::strideOf(std::uint32_t flags) {
    std::int32_t stride = 0;
    if ((flags & 0x1) != 0)
        stride = 12;
    if ((flags & 0x2) != 0)
        stride += 12;
    if ((flags & 0x8) != 0)
        stride += 4;
    if ((flags & 0x10) != 0)
        stride += 4;
    if ((flags & 0x20) != 0)
        stride += 4;
    if ((flags & 0x1000) != 0)
        stride += 8;
    if ((flags & 0x2000) != 0)
        stride += 16;
    if ((flags & 0x4000) != 0)
        stride += 24;
    if ((flags & 0x8000) != 0)
        stride += 32;
    if ((flags & 0x4) != 0)
        stride += 4;
    return stride;
}

// MA 0x00040790 VertexData::Create
bool VertexData::create(std::uint32_t flags, std::int32_t count, const void* data, xgfx::Device* device) {
    (void)device; // passed by the callers, not read
    if (m_created)
        return false;
    m_flags = flags;
    m_d3dFvf = fvfFlagsToD3DFvf(flags); // the renderer's (Renderer::Instance first)
    m_stride = strideOf(flags);
    m_count = count;
    m_buffer = VertexBufferPool::instance().alloc(static_cast<std::uint32_t>(m_stride) *
                                                  static_cast<std::uint32_t>(count)); // MA 0x00046780 (IMUL)
    if (data != nullptr)
        setData(data); // slot 1
    m_created = true;
    return true;
}

// MA 0x00040300
bool VertexData::setData(const void* data) {
    void* memory = lock(2); // slot 2
    if (memory != nullptr)  // OpenMA: no memory (none could be allocated)
        std::memcpy(memory, data, static_cast<std::size_t>(m_stride) * static_cast<std::size_t>(m_count));
    unlock(); // slot 3
    return true;
}

// MA 0x000402a0
void* VertexData::lock(std::uint32_t flags) {
    if (m_locked)
        return nullptr;
    void* memory = VertexBufferPool::instance().lock(m_buffer, flags); // MA 0x00045ac0
    m_locked = true;
    return memory;
}

// MA 0x000402d0
bool VertexData::unlock() {
    if (!m_locked)
        return false;
    VertexBufferPool::instance().unlock(m_buffer); // MA 0x00045a40
    m_locked = false;
    return true;
}

// MA 0x00040180 VertexData::BuildBuffer. The comparisons keep the
// original's polarity, so a NaN behaves the same: the minimum is kept only
// when it is less than the vertex's value (FCOMP, `test ah,5; jp`), the
// maximum only when it is greater (`test ah,0x41; jnz`); otherwise, an
// unordered pair included, the vertex's value is taken.
bool VertexData::buildBuffer() {
    if (!m_created)
        return false;
    const auto* p = static_cast<const std::byte*>(lock(1)); // slot 2
    if (p != nullptr) {                                     // OpenMA: no memory (none could be allocated)
        for (std::int32_t i = 0; i < m_count; ++i) {
            float v[3];
            std::memcpy(v, p, sizeof(v));
            if (i == 0) {
                m_min = {v[0], v[1], v[2]};
                m_max = {v[0], v[1], v[2]};
            } else {
                m_min.x = m_min.x < v[0] ? m_min.x : v[0];
                m_min.y = m_min.y < v[1] ? m_min.y : v[1];
                m_min.z = m_min.z < v[2] ? m_min.z : v[2];
                m_max.x = m_max.x > v[0] ? m_max.x : v[0];
                m_max.y = m_max.y > v[1] ? m_max.y : v[1];
                m_max.z = m_max.z > v[2] ? m_max.z : v[2];
            }
            p += m_stride;
        }
    }
    unlock(); // slot 3
    return true;
}

// MA 0x00040340
bool VertexData::bounds(Vec3* min, Vec3* max) const {
    *min = m_min;
    *max = m_max;
    return true;
}

// MA 0x000404a0
bool VertexData::setStream(xgfx::Device* device) {
    if (device != nullptr) // OpenMA: the original's D3D device is global
        device->SetStreamSource(0, VertexBufferPool::instance().d3dBuffer(m_buffer),
                                static_cast<std::uint32_t>(m_stride));
    return true;
}

// MA 0x00040800 VertexData::LoadBinary
bool VertexData::loadBinary(fmt::ChunkReader& reader, xgfx::Device* device) {
    if (!reader.openChunk(fmt::fourcc("VERS")) || !reader.findChunk(fmt::fourcc("info"), true))
        return false;
    VertexInfo info;
    if (!reader.readValue(info) || info.version != 3)
        return false;
    m_min = {info.min[0], info.min[1], info.min[2]};
    m_max = {info.max[0], info.max[1], info.max[2]};
    if (!reader.findChunk(fmt::fourcc("data"), false))
        return false;
    create(info.flags, info.count, nullptr, device);
    auto* memory = static_cast<std::byte*>(lock(2)); // slot 2
    bool read = false;
    const auto data = reader.chunkData();
    if (memory != nullptr && data) { // ReadChunkData fails for a null destination
        const std::size_t size = std::min(data->size(), static_cast<std::size_t>(m_stride) *
                                                            static_cast<std::size_t>(std::max(m_count, 0)));
        std::memcpy(memory, data->data(), size);
        read = true;
    }
    unlock(); // slot 3
    return read;
}

// MA 0x000404c0 VertexData::ParseFlags
bool VertexData::parseFlags(fmt::IniFile& ini, std::uint32_t* flags) {
    const auto value = ini.findKey("flags");
    if (!value)
        return false;
    *flags = parseFvfFlagsString(*value); // through Renderer::Instance
    return true;
}

// MA 0x00040500 VertexData::ParsePoints
bool VertexData::parsePoints(fmt::IniFile& ini, std::int32_t count, std::byte* out, std::int32_t stride) {
    if (!ini.findSection("[points]"))
        return false;
    return parseFloatLines(ini, count, out, stride, 3);
}

// MA 0x000405a0 VertexData::ParseNormals
bool VertexData::parseNormals(fmt::IniFile& ini, std::int32_t count, std::byte* out, std::int32_t stride) {
    if (!ini.findSection("[normals]"))
        return false;
    return parseFloatLines(ini, count, out, stride, 3);
}

// MA 0x00040640 VertexData::ParseUVs
bool VertexData::parseUvs(fmt::IniFile& ini, std::int32_t set, std::int32_t count, std::byte* out,
                          std::int32_t stride) {
    if (!ini.findSection("[uv" + std::to_string(set) + "]"))
        return false;
    return parseFloatLines(ini, count, out, stride, 2);
}

// MA 0x000408e0 VertexData::Load. Each part found advances the write
// position by its own size (12, 12, 8, 8), whatever the flags' layout.
bool VertexData::loadText(std::span<const std::byte> file, xgfx::Device* device) {
    fmt::IniFile ini;
    ini.parse(file);
    std::int32_t count = 0;
    if (!ini.findSection("[vertex info]") || ini.scan("num_verts", " %i", &count) == 0)
        return true;
    std::uint32_t flags = 0;
    if (!parseFlags(ini, &flags))
        return true;
    create(flags, count, nullptr, device);
    auto* p = static_cast<std::byte*>(lock(2)); // slot 2
    bool ok = p != nullptr;                     // OpenMA: no memory (none could be allocated)
    if (ok && (flags & 0x1) != 0) {
        ok = parsePoints(ini, count, p, m_stride);
        p += 12;
    }
    if (ok && (flags & 0x2) != 0) {
        ok = parseNormals(ini, count, p, m_stride);
        p += 12;
    }
    if (ok && (flags & 0x3000) != 0) {
        ok = parseUvs(ini, 1, count, p, m_stride);
        p += 8;
    }
    if (ok && (flags & 0x2000) != 0) {
        ok = parseUvs(ini, 2, count, p, m_stride);
        p += 8;
    }
    if (ok) {
        unlock(); // slot 3
        if (buildBuffer())
            return true;
    }
    if (p != nullptr)
        unlock(); // slot 3 (a second unlock after BuildBuffer fails, as the original)
    return true;
}

// MA 0x00040a80 VertexData::LoadFile (the resource interface's slot 4; Ghidra's
// function MA 0x00040a7c starts at the four nops before it)
bool VertexData::loadResource(const char* name) {
    MeshManager* owner = manager();
    xgfx::Device* device = owner != nullptr ? owner->device() : nullptr;
    vfs::StreamIO stream;
    if (!stream.open(owner != nullptr ? owner->fileManager() : nullptr, name,
                     vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile))
        return false;
    const std::vector<std::byte> bytes = readWhole(stream);
    fmt::ChunkReader reader;
    if (!reader.open(bytes))
        return loadText(bytes, device); // the stream read again from the start
    return loadBinary(reader, device);
}

} // namespace ma::engine
