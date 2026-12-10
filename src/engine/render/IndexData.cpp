#include "engine/render/IndexData.h"

#include "engine/core/Memory.h"
#include "engine/render/MeshManager.h"
#include "fmt/ChunkIO.h"
#include "fmt/IniFile.h"
#include "fmt/Scan.h"
#include "vfs/StreamIO.h"
#include "xgfx/Device.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <vector>

namespace ma::engine {

namespace {

mem::Heap* g_indexListHeap = nullptr; // 0x3679b4 (0x3679b0 keeps the heap of the last allocation)
mem::Heap* g_indexDataHeap = nullptr; // 0x3679b8

} // namespace

mem::Heap* indexListHeap() {
    mem::createHeapOnce(g_indexListHeap, 0x7fffffff, "GraphRend\\Geometry\\Indices\\IndexList",
                        mem::kHeapUsePools);
    return g_indexListHeap;
}

mem::Heap* indexDataHeap() {
    mem::createHeapOnce(g_indexDataHeap, 0x7fffffff, "GraphRend\\Geometry\\Indices\\IndexData");
    return g_indexDataHeap;
}

void* IndexData::operator new(std::size_t size) {
    indexListHeap();
    return ::operator new(size);
}

void IndexData::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x00040e30 IndexData::IndexData (the list push MA 0x0003a010)
IndexData::IndexData(MeshManager* owner) : CachedResource(owner) {
    indexDataHeap();
    if (owner != nullptr) // OpenMA: an index list made without a manager (tests)
        m_node = owner->add(this);
}

// MA 0x00040ee0 (MA 0x00041060 deleting)
IndexData::~IndexData() {
    if (MeshManager* owner = manager())
        owner->remove(m_node); // MA 0x00039df0
    if (m_created) {
        if (m_locked)
            m_locked = false;
        mem::removeUsage(g_indexDataHeap, static_cast<std::uint32_t>(m_count) << 1);
        m_buffer.reset(); // D3DResource_Release
    }
}

MeshManager* IndexData::manager() const {
    return static_cast<MeshManager*>(owner());
}

const std::uint16_t* IndexData::indices() const {
    return m_buffer != nullptr ? m_buffer->data() : nullptr;
}

// MA 0x00040bd0 IndexData::Create
bool IndexData::create(std::int32_t count, const std::uint16_t* indices, xgfx::Device* device) {
    if (m_created)
        return false;
    m_count = count;
    if (device != nullptr) // OpenMA: the original's D3D device is global
        m_buffer = device->CreateIndexBuffer(static_cast<std::uint32_t>(count) * 2);
    if (m_buffer == nullptr)
        return false;
    if (indices != nullptr)
        setData(indices); // slot 2
    mem::addUsage(g_indexDataHeap, static_cast<std::uint32_t>(m_count) << 1);
    m_created = true;
    return true;
}

// MA 0x00040c30
bool IndexData::setData(const std::uint16_t* indices) {
    if (m_buffer != nullptr) // OpenMA: the original copies into the buffer unchecked
        std::memcpy(m_buffer->Lock(), indices, static_cast<std::size_t>(m_count) * 2);
    return true;
}

// MA 0x00040c60
std::uint16_t* IndexData::lock() {
    if (m_locked)
        return nullptr;
    m_locked = true;
    return m_buffer != nullptr ? m_buffer->Lock() : nullptr;
}

// MA 0x00040c80
bool IndexData::unlock() {
    if (!m_locked)
        return false;
    m_locked = false;
    return true;
}

// MA 0x00040ca0
bool IndexData::setIndices(xgfx::Device* device) {
    if (device != nullptr)
        device->SetIndices(m_buffer.get(), 0);
    return true;
}

// MA 0x00040cb0 IndexData::LoadBinary
bool IndexData::loadBinary(fmt::ChunkReader& reader, xgfx::Device* device) {
    if (!reader.openChunk(fmt::fourcc("INDX")) || !reader.findChunk(fmt::fourcc("vidx"), true))
        return false;
    std::uint8_t version = 0;
    if (!reader.readValue(version) || version != 1)
        return false;
    std::int32_t count = 0;
    if (!reader.findChunk(fmt::fourcc("nidx"), false) || !reader.readValue(count))
        return false;
    if (!reader.findChunk(fmt::fourcc("data"), false))
        return false;
    create(count, nullptr, device);
    std::uint16_t* memory = lock(); // slot 3
    bool read = false;
    const auto data = reader.chunkData();
    if (memory != nullptr && data) { // ReadChunkData fails for a null destination
        const std::size_t size =
            std::min(data->size(), static_cast<std::size_t>(std::max(m_count, 0)) * sizeof(std::uint16_t));
        std::memcpy(memory, data->data(), size);
        read = true;
    }
    unlock(); // slot 4
    return read;
}

// MA 0x00040d80 IndexData::ParseFaces
bool IndexData::parseFaces(fmt::IniFile& ini, std::int32_t count, std::uint16_t* out) {
    if (!ini.findSection("[faces]"))
        return false;
    const std::int32_t faces = count / 3;
    for (std::int32_t i = 0; i < faces; ++i) {
        const auto line = ini.nextKey(std::nullopt); // IniFile::NextKey(0)
        if (!line)                                   // OpenMA: the original hands sscanf a null string
            return false;
        int a = 0, b = 0, c = 0; // the original scans into 16-bit locals
        if (fmt::scan(*line, " %i, %i, %i", &a, &b, &c) != 3)
            return false;
        out[0] = static_cast<std::uint16_t>(a);
        out[1] = static_cast<std::uint16_t>(b);
        out[2] = static_cast<std::uint16_t>(c);
        out += 3;
    }
    return true;
}

// MA 0x00040f80 IndexData::Load
bool IndexData::loadText(std::span<const std::byte> file, xgfx::Device* device) {
    fmt::IniFile ini;
    ini.parse(file); // IniFile::Load(name): the file opened again and parsed
    std::int32_t faces = 0;
    if (!ini.findSection("[face info]") || ini.scan("num_faces", " %i", &faces) == 0)
        return false;
    create(faces * 3, nullptr, device);
    std::uint16_t* memory = lock(); // slot 3
    if (memory != nullptr)          // OpenMA: no buffer without a device
        parseFaces(ini, faces * 3, memory);
    unlock(); // slot 4
    return true;
}

// MA 0x00041080 IndexData::LoadFile (the resource interface's slot 4)
bool IndexData::loadResource(const char* name) {
    MeshManager* owner = manager();
    xgfx::Device* device = owner != nullptr ? owner->device() : nullptr;
    vfs::StreamIO stream;
    if (!stream.open(owner != nullptr ? owner->fileManager() : nullptr, name,
                     vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile))
        return false;
    std::vector<std::byte> bytes(stream.size());
    if (!bytes.empty())
        stream.read(bytes);
    fmt::ChunkReader reader;
    if (!reader.open(bytes))
        return loadText(bytes, device);
    return loadBinary(reader, device);
}

} // namespace ma::engine
