#include "engine/render/mgMesh.h"

#include "core/Matrix.h"
#include "core/X87.h"
#include "engine/core/Memory.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/IndexData.h"
#include "engine/render/MeshManager.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/VertexData.h"
#include "engine/render/VertexShaderRef.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgVertexShader.h"
#include "fmt/IniFile.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"
#include "xgfx/Device.h"
#include "xgfx/XboxD3D.h"

#include <cstring>
#include <new>
#include <vector>

namespace ma::engine {

namespace {

mem::Heap* g_meshHeap = nullptr; // 0x3679c0 (0x3679bc keeps the heap of the last allocation)

// The indices DrawIndexedVertices reads: those SetIndices gave the device
// (the D3D global 0x2756a8), which Bind set to the mesh's own.
const std::uint16_t* drawIndices(IndexList* indices, std::int32_t first) {
    const auto* data = indices != nullptr ? static_cast<IndexData*>(indices)->indices() : nullptr;
    return data != nullptr ? data + first : nullptr;
}

} // namespace

mem::Heap* meshHeap() {
    mem::createHeapOnce(g_meshHeap, 0x7fffffff, "GraphRend\\Geometry\\Meshes", mem::kHeapUsePools);
    return g_meshHeap;
}

// MA 0x000396f0 MeshHeap::Alloc
void* mgMesh::operator new(std::size_t size) {
    meshHeap();
    return ::operator new(size);
}

void mgMesh::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// OpenMA (serial()).
std::uint64_t mgMesh::nextSerial() {
    static std::uint64_t made = 0;
    return ++made;
}

// MA 0x000416f0 (the list push MA 0x0003a050)
mgMesh::mgMesh(MeshManager* manager) : CachedResource(manager), m_manager(manager), m_serial(nextSerial()) {
    if (manager != nullptr) // OpenMA: a mesh made without a manager (tests)
        m_node = manager->add(this);
}

// MA 0x00041610 (MA 0x000416d0 deleting)
mgMesh::~mgMesh() {
    if (m_manager != nullptr)
        m_manager->remove(m_node); // MA 0x00039e10
    if (m_vertices != nullptr)
        m_vertices->release(); // slot 9
    if (m_indices != nullptr)
        m_indices->release(); // slot 7
    if (m_material != nullptr)
        m_material->release(); // slot 14
    if (m_shader != nullptr)
        m_shader->release(); // slot 3
}

// MA 0x000411c0
bool mgMesh::init(VertexGroup* vertices, IndexList* indices, mgMaterialBase* material) {
    setVertexData(vertices); // slot 4
    setIndexData(indices);   // slot 5
    setMaterial(material);   // slot 6
    return true;
}

// MA 0x00041260
bool mgMesh::clone(mgMesh** out) {
    if (m_manager != nullptr &&
        m_manager->createMesh(type(), nullptr, nullptr, nullptr, out)) { // MA 0x00039d10
        if ((*out)->copyFrom(*this))                                     // slot 2
            return true;
        (*out)->release(); // slot 29
    }
    *out = nullptr;
    return false;
}

// MA 0x000417a0
bool mgMesh::copyFrom(const mgMesh& other) {
    if (&other == this)
        return true;
    m_manager = other.m_manager;
    if (&other.m_name != &m_name)
        m_name = other.m_name;
    setVertexData(other.m_vertices); // slot 4
    setIndexData(other.m_indices);   // slot 5
    if (other.m_material != nullptr && other.m_material->isUniqueResource()) {
        mgMaterialBase* copy = nullptr;
        other.m_material->clone(&copy); // the material's slot 2
        setMaterial(copy);              // slot 6
        if (copy != nullptr)            // OpenMA: the original releases it unchecked
            copy->release();            // the material's slot 14
    } else {
        setMaterial(other.m_material); // slot 6
    }
    if (other.m_shader != nullptr && other.m_shader->slot6()) {
        VertexShaderRef* copy = nullptr;
        other.m_shader->clone(&copy); // the reference's slot 4
        setVertexShader(copy);        // slot 7
    } else {
        setVertexShader(other.m_shader); // slot 7
    }
    if (other.isUnique()) // slot 30
        setUnique(true);  // MA 0x00026920 on the resource interface
    return true;
}

// MA 0x000412b0
bool mgMesh::setVertexData(VertexGroup* vertices) {
    if (m_vertices != nullptr)
        m_vertices->release(); // slot 9
    m_vertices = vertices;
    m_firstVertex = 0;
    m_drawnVertices = 0;
    if (vertices != nullptr) {
        vertices->addRef();                    // slot 8
        m_drawnVertices = m_vertices->count(); // slot 5
    }
    return true;
}

// MA 0x000412f0
bool mgMesh::setIndexData(IndexList* indices) {
    if (m_indices != nullptr)
        m_indices->release(); // slot 7
    m_indices = indices;
    m_firstIndex = 0;
    m_drawnIndices = 0;
    if (indices != nullptr) {
        indices->addRef();                   // slot 6
        m_drawnIndices = m_indices->count(); // slot 1
    }
    return true;
}

// MA 0x00041330
bool mgMesh::setMaterial(mgMaterialBase* material) {
    if (m_material != nullptr)
        m_material->release(); // slot 14
    m_material = material;
    if (material != nullptr)
        material->addRef(); // slot 13
    return true;
}

// MA 0x000415a0. The original asks the new reference for its shader
// (MA 0x000359c0, which leaves the out value alone when there is none, so
// the reference itself would then be called as a shader); OpenMA skips the
// check when there is no shader. The FVF comparison's result is not used.
bool mgMesh::setVertexShader(VertexShaderRef* shader) {
    if (m_shader == shader)
        return true;
    if (m_shader != nullptr)
        m_shader->release(); // slot 3
    m_shader = shader;
    if (shader == nullptr)
        return true;
    mgVertexShader* program = nullptr;
    shader->getShader(&program);
    if (program != nullptr) {
        if (program->fvf() != 0 && m_vertices != nullptr) { // slot 4 of both, compared by an assertion
            (void)m_vertices->fvf();
            (void)program->fvf();
        }
        program->release(); // the shader's slot 2
    }
    m_shader->addRef(); // slot 2
    return true;
}

// MA 0x00041360
void mgMesh::vertexData(VertexGroup** out) const {
    if (m_vertices != nullptr)
        m_vertices->addRef(); // slot 8
    *out = m_vertices;
}

// MA 0x00041390
void mgMesh::indexData(IndexList** out) const {
    if (m_indices != nullptr)
        m_indices->addRef(); // slot 6
    *out = m_indices;
}

// MA 0x000413c0
void mgMesh::material(mgMaterialBase** out) const {
    if (m_material != nullptr)
        m_material->addRef(); // slot 13
    *out = m_material;
}

// MA 0x00041500
bool mgMesh::vertexShader(VertexShaderRef** out) const {
    if (m_shader != nullptr)
        m_shader->addRef(); // slot 2
    *out = m_shader;
    return true;
}

// MA 0x000413f0
void mgMesh::cacheStats(float* out) const {
    out[0] = 0.0f;
    out[1] = 0.0f;
}

// MA 0x00041410 (BuildBuffer called directly: the group is vertex data)
bool mgMesh::updateBounds() {
    if (m_vertices == nullptr)
        return false;
    static_cast<VertexData*>(m_vertices)->buildBuffer();
    return true;
}

// MA 0x00041430 (MA 0x00040340 called directly)
bool mgMesh::bounds(Vec3* min, Vec3* max) const {
    if (m_vertices == nullptr)
        return false;
    static_cast<const VertexData*>(m_vertices)->bounds(min, max);
    return true;
}

// MA 0x00041450
std::int32_t mgMesh::vertexCount() const {
    return m_vertices != nullptr ? m_vertices->count() : 0;
}

// MA 0x00041460
bool mgMesh::setVertexRange(std::int32_t first, std::int32_t count) {
    if (first >= 0 && first + count <= vertexCount()) { // slot 17
        m_firstVertex = first;
        m_drawnVertices = count;
        return true;
    }
    return false;
}

// MA 0x000414a0
std::int32_t mgMesh::indexCount() const {
    return m_indices != nullptr ? m_indices->count() : 0;
}

// MA 0x000414b0
bool mgMesh::setIndexRange(std::int32_t first, std::int32_t count) {
    if (first >= 0 && first + count <= indexCount()) { // slot 21
        m_firstIndex = first;
        m_drawnIndices = count;
        return true;
    }
    return false;
}

// MA 0x000411f0
bool mgMesh::isUnique() const {
    if (m_material == nullptr)
        return CachedResource::isUnique(); // MA 0x00026910
    if (m_shader == nullptr && !m_material->isUniqueResource())
        return CachedResource::isUnique();
    return true;
}

// MA 0x00041520. The vertex group's D3D FVF and the stream, and the index
// list's indices, are read from the vertex and index data directly.
bool mgMesh::bind(xgfx::Device* device) {
    auto* vertices = static_cast<VertexData*>(m_vertices);
    const std::uint32_t fvf =
        vertices != nullptr ? vertices->d3dFvf() : 0; // OpenMA: the original reads it unchecked
    const std::uint32_t current = device != nullptr ? device->GetVertexShader() : 0;
    if (m_shader == nullptr) {
        if (current != fvf && device != nullptr)
            device->SetVertexShader(fvf);
    } else {
        mgVertexShader* program = nullptr; // the original's is not initialised
        m_shader->getShader(&program);     // MA 0x000359c0
        if (program != nullptr) {
            program->release();                                          // slot 2
            if (!static_cast<mgD3DVertexShader*>(program)->set(current)) // slot 5
                return false;
        }
    }
    if (vertices != nullptr)
        vertices->setStream(device); // MA 0x000404a0
    if (m_indices != nullptr)
        static_cast<IndexData*>(m_indices)->setIndices(device); // MA 0x00040ca0
    return true;
}

// MA 0x00041ab0 mgMesh::LoadFile
bool mgMesh::loadResource(const char* name) {
    vfs::FileManager* files = m_manager != nullptr ? m_manager->fileManager() : nullptr;
    bool loaded = false;
    fmt::IniFile ini;
    const auto split = vfs::path::split(name); // Path::Split
    const std::string dir = split ? split->dir : std::string();
    const std::string file = split ? split->file : std::string();
    if (files != nullptr)
        files->currentDirectory().push(dir); // Path::PushDir
    vfs::StreamIO stream;
    if (stream.open(files, file, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile)) {
        stream.seek(0);
        std::vector<std::byte> bytes(stream.size());
        if (!bytes.empty())
            stream.read(bytes);
        ini.parse(bytes); // IniFile::Parse (never fails)
        loaded = parseIni(ini);
    }
    if (files != nullptr)
        files->currentDirectory().pop(); // Path::PopDir
    return loaded;
}

// MA 0x00041880 mgMesh::ParseIni
bool mgMesh::parseIni(fmt::IniFile& ini) {
    VertexData* vertices = nullptr;
    IndexData* indices = nullptr;
    mgMaterialBase* material = nullptr;
    std::string text, verticesName, facesName, materialName;
    bool found = false;
    if (ini.findSection("[mesh]")) {
        if (ini.scan("name", " \"%[^\"]", &text) != 0)
            m_name = text;
        found = ini.scan("vertices", " \"%[^\"]", &verticesName) != 0 &&
                ini.scan("faces", " \"%[^\"]", &facesName) != 0 &&
                ini.scan("material", " \"%[^\"]", &materialName) != 0;
    }
    if (found && m_manager != nullptr && m_manager->findVertexData(verticesName.c_str(), &vertices) &&
        m_manager->findIndexData(facesName.c_str(), &indices) &&
        mgD3DRenderer::instance()->findMaterial(materialName.c_str(), &material)) { // slot 14
        if (material->isUniqueResource())
            setUnique(true);     // MA 0x00026920
        setVertexData(vertices); // slot 4
        setIndexData(indices);   // slot 5
        setMaterial(material);   // slot 6
        std::string shaderName;
        if (ini.scan("shader", " \"%[^\"]", &shaderName) != 0) {
            VertexShaderRef* shader =
                mgD3DRenderer::instance()->loadVertexShader(shaderName.c_str()); // slot 72
            if (shader != nullptr) {
                setVertexShader(shader); // slot 7
                shader->release();       // slot 3
            }
        }
        vertices->release(); // slot 9
        indices->release();  // slot 7
        material->release(); // slot 14
        return true;
    }
    // (MA 0x00011a10, an /OPT:ICF getter whose result is dropped, when a key
    // is missing)
    if (vertices != nullptr)
        vertices->release();
    if (indices != nullptr)
        indices->release();
    if (material != nullptr)
        material->release();
    return false;
}

// MA 0x00041220
bool mgMesh::cloneResource(CachedResource** out) {
    mgMesh* copy = nullptr;
    const bool cloned = clone(&copy); // slot 1
    *out = copy != nullptr ? static_cast<CachedResource*>(copy) : nullptr;
    return cloned;
}

// --- IndexedTriangleListMesh --------------------------------------------------------------------

// MA 0x00041bf0
IndexedTriangleListMesh::IndexedTriangleListMesh(MeshManager* manager) : mgMesh(manager) {
    m_type = MeshManager::kIndexedTriangleList;
}

// MA 0x00041c40
std::int32_t IndexedTriangleListMesh::primitiveCount() const {
    if (m_indices == nullptr)
        return 0;
    return m_indices->count() / 3;
}

// MA 0x00041c70
std::int32_t IndexedTriangleListMesh::drawnPrimitiveCount() const {
    if (m_indices == nullptr)
        return 0;
    return m_drawnIndices / 3;
}

// MA 0x00041c90. The FIFO's entries are uninitialised stack in the
// original, and the 14-byte memmove never writes entries 5-14 or the high
// half of entry 4; OpenMA starts them all at 0xffffffff, which no 16-bit
// index matches (inferred: the original's garbage almost never does).
void IndexedTriangleListMesh::cacheStats(float* out) const {
    const std::int32_t triangles = primitiveCount(); // slot 25
    std::int32_t lruIndex[3] = {-1, -1, -1};
    std::int32_t lruAge[3] = {-1, -1, -1};
    std::int32_t lruHits[3] = {0, 0, 0};
    std::uint32_t fifo[15];
    std::memset(fifo, 0xff, sizeof(fifo));
    std::int32_t fifoCount = 0;
    std::int32_t hits = 0;
    const std::uint16_t* indices = m_indices != nullptr ? m_indices->lock() : nullptr; // slot 3
    for (std::int32_t t = 0; indices != nullptr && t < triangles; ++t) {
        for (std::int32_t corner = 0; corner < 3; ++corner) {
            const std::uint32_t index = indices[t * 3 + corner];
            std::int32_t k = 0;
            while (k < 3 && static_cast<std::uint32_t>(lruIndex[k]) != index)
                ++k;
            if (k < 3) {
                lruAge[k] = t;
                ++lruHits[k];
            } else {
                k = 0;
                if (lruAge[1] < lruAge[0])
                    k = 1;
                if (lruAge[2] < lruAge[k])
                    k = 2;
                lruAge[k] = t;
                lruIndex[k] = static_cast<std::int32_t>(index);
            }
            bool hit = false;
            for (std::int32_t j = 0; j < (fifoCount < 15 ? fifoCount : 15); ++j) {
                if (fifo[j] == index) {
                    hit = true;
                    break;
                }
            }
            if (hit) {
                ++hits;
            } else {
                std::memmove(reinterpret_cast<std::byte*>(fifo) + 4, fifo, 0xe); // 14 bytes
                fifo[0] = index;
                ++fifoCount;
            }
        }
    }
    if (m_indices != nullptr)
        m_indices->unlock(); // slot 4
    out[0] = static_cast<float>(static_cast<X87>(hits) / static_cast<X87>(triangles));
    out[1] = 0.0f;
}

// MA 0x00041e10
bool IndexedTriangleListMesh::draw(xgfx::Device* device) {
    if (m_shader != nullptr)
        m_shader->apply();                                // slot 7
    const std::int32_t triangles = drawnPrimitiveCount(); // slot 26
    const std::uint16_t* indices = drawIndices(m_indices, m_firstIndex);
    if (device != nullptr && indices != nullptr)
        device->DrawIndexedVertices(xgfx::D3DPT_TRIANGLELIST, static_cast<std::uint32_t>(triangles * 3),
                                    indices);
    return true;
}

// --- IndexedTriangleStripMesh -------------------------------------------------------------------

// MA 0x00042260
IndexedTriangleStripMesh::IndexedTriangleStripMesh(MeshManager* manager) : mgMesh(manager) {
    m_type = MeshManager::kIndexedTriangleStrip;
}

// MA 0x000422b0
std::int32_t IndexedTriangleStripMesh::primitiveCount() const {
    if (m_indices == nullptr)
        return 0;
    return m_indices->count() - 2;
}

// MA 0x000422d0
std::int32_t IndexedTriangleStripMesh::drawnPrimitiveCount() const {
    if (m_indices == nullptr)
        return 0;
    return m_drawnIndices - 2;
}

// MA 0x00042320
bool IndexedTriangleStripMesh::draw(xgfx::Device* device) {
    if (m_shader != nullptr)
        m_shader->apply();                                // slot 7
    const std::int32_t triangles = drawnPrimitiveCount(); // slot 26
    const std::uint16_t* indices = drawIndices(m_indices, m_firstIndex);
    if (device != nullptr && indices != nullptr)
        device->DrawIndexedVertices(xgfx::D3DPT_TRIANGLESTRIP, static_cast<std::uint32_t>(triangles + 2),
                                    indices);
    return true;
}

// --- LineMesh -----------------------------------------------------------------------------------

// MA 0x00042140
LineMesh::LineMesh(MeshManager* manager) : mgMesh(manager) {
    m_type = MeshManager::kLines;
}

// MA 0x00042190
std::int32_t LineMesh::primitiveCount() const {
    if (m_indices == nullptr)
        return 0;
    return m_indices->count() / 2;
}

// MA 0x000421b0
std::int32_t LineMesh::drawnPrimitiveCount() const {
    if (m_indices == nullptr)
        return m_drawnVertices - 1;
    return m_drawnIndices / 2;
}

// MA 0x00042200
bool LineMesh::draw(xgfx::Device* device) {
    if (m_shader != nullptr)
        m_shader->apply(); // slot 7
    if (m_indices == nullptr) {
        const std::int32_t lines = drawnPrimitiveCount(); // slot 26
        if (device != nullptr)
            device->DrawVertices(xgfx::D3DPT_LINESTRIP, static_cast<std::uint32_t>(m_firstVertex),
                                 static_cast<std::uint32_t>(lines + 1));
        return true;
    }
    const std::int32_t lines = drawnPrimitiveCount(); // slot 26
    const std::uint16_t* indices = drawIndices(m_indices, m_firstIndex);
    if (device != nullptr && indices != nullptr)
        device->DrawIndexedVertices(xgfx::D3DPT_LINELIST, static_cast<std::uint32_t>(lines * 2), indices);
    return true;
}

// --- PointMesh ----------------------------------------------------------------------------------

// MA 0x00042090
PointMesh::PointMesh(MeshManager* manager) : mgMesh(manager) {
    m_type = MeshManager::kPoints;
}

// MA 0x00042110
bool PointMesh::draw(xgfx::Device* device) {
    if (m_shader != nullptr)
        m_shader->apply(); // slot 7
    if (device != nullptr)
        device->DrawVertices(xgfx::D3DPT_POINTLIST, static_cast<std::uint32_t>(m_firstVertex),
                             static_cast<std::uint32_t>(m_drawnVertices));
    return true;
}

// --- PointSpriteMesh ----------------------------------------------------------------------------

// MA 0x00041e90
PointSpriteMesh::PointSpriteMesh(MeshManager* manager) : mgMesh(manager) {
    m_type = MeshManager::kPointSprites;
    m_shader = mgD3DRenderer::instance()->createVertexShaderRefFromDecl( // slot 71
        embeddedDeclaration(0x00345d54), embeddedVertexProgram(0x00345cb0));
}

// MA 0x00041e70
bool PointSpriteMesh::setParameter(const float* value) {
    m_parameter = *value;
    return true;
}

// MA 0x00041ff0
bool PointSpriteMesh::bind(xgfx::Device* device) {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    if (device != nullptr) {
        Mat44 transform;
        device->GetTransform(xgfx::D3DTS_WORLD, transform);
        if (const Mat44* viewProjection = renderer->activeViewProjectionMatrix()) // slot 70
            transform *= *viewProjection;                                         // MA 0x001f6460
        transform.transpose();                                                    // MA 0x001f6520
        device->SetVertexShaderConstant(0, &transform, 4); // the fast setter, register 0x60
        const float c80[4] = {0.5f, 1.0f, 0.0f, 0.0f};
        device->SetVertexShaderConstant(80, c80, 1); // register 0xb0
    }
    mgMesh::bind(device); // MA 0x00041520
    if (m_vertices != nullptr)
        static_cast<VertexData*>(m_vertices)->setStream(device); // MA 0x000404a0
    return true;
}

// MA 0x00041f30
bool PointSpriteMesh::draw(xgfx::Device* device) {
    RenderStateCache& cache = RenderStateCache::instance();
    cache.setRenderState(xgfx::D3DRS_LIGHTING, 0);
    cache.setRenderState(xgfx::D3DRS_POINTSPRITEENABLE, 1);
    cache.setRenderState(xgfx::D3DRS_POINTSCALEENABLE, 1);
    if (m_shader != nullptr)
        m_shader->apply();                               // slot 7
    DisplaySettings settings;                            // MA 0x000336b0
    mgD3DRenderer::get()->getDisplaySettings(&settings); // slot 3
    // The height as an unsigned value (FILD, plus 2^32 when negative).
    const float c4[4] = {static_cast<float>(static_cast<X87>(static_cast<std::uint32_t>(settings.height))),
                         0.0f, 0.0f, 1.0f};
    if (device != nullptr) {
        device->SetVertexShaderConstant(4, c4, 1); // the fast setter, register 0x64
        device->DrawVertices(xgfx::D3DPT_POINTLIST, static_cast<std::uint32_t>(m_firstVertex),
                             static_cast<std::uint32_t>(m_drawnVertices));
    }
    cache.setRenderState(xgfx::D3DRS_POINTSCALEENABLE, 0);
    cache.setRenderState(xgfx::D3DRS_POINTSPRITEENABLE, 0);
    return true;
}

} // namespace ma::engine
