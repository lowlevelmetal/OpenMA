#pragma once

// Object3D, the scene's drawable mesh node (type 3, "3DOBJECT"; vtable
// 0x2ebfe0, 48 slots, 0x180 bytes, constructor MA 0x00054eb0;
// local/re/maps/scene.md 4.5, 4.6): a SceneNode with a list of meshes, an
// optional shadow-volume mesh (the "shadow/<mesh>" file beside the mesh) and
// a shadow type, and the render item the scene renderer draws (its
// secondary vtable 0x2ebfb0 at +0x160). FacingNode (unit E10) and some game
// classes derive from it.
//
// Its meshes are also gameplay: ray queries of type 3 (picking, the MA
// ground probes and projectiles) test their triangles.
//
// The meshes, materials and vertex shaders are other units' (E04, E05,
// E10); calls into them go through engine/scene/E08Pending.h until they land.

#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::fmt {
class IniFile;
}
namespace ma::vfs {
class FileManager;
}

namespace ma::engine {

class Object3D : public SceneNode, public RenderItem {
public:
    // The shadow types (+0x17c, slot 28): none, a projected (flat) shadow, a
    // stencil volume, and the lightmap-pass items (scene.md 6.2).
    static constexpr std::int32_t kShadowProjected = 2;
    static constexpr std::int32_t kShadowVolume = 3;
    static constexpr std::int32_t kShadowLightmapPass = 5;

    // MA 0x00054eb0 Object3D::Object3D: type 3, shadow type 2; the shared
    // shadow materials and vertex shaders made on first use, otherwise
    // AddRef'd.
    explicit Object3D(mgD3DRenderer* renderer);
    // MA 0x000550b0 Object3D::~Object3D (also through the jump thunk MA
    // 0x001a88f0), slot 0 MA 0x00055320 (the scalar deleting destructor; the
    // Subject's and the render item's thunks MA 0x00055090, 0x000550a0): the
    // meshes and the shadow mesh released, the shared materials and shaders
    // released (the last reference clears them).
    ~Object3D() override;

    // --- SceneNode slots ---------------------------------------------------------------------
    // slot 8 MA 0x00055270 Object3D::Clone: a new Object3D with the same
    // renderer, CopyFrom this.
    SceneNode* clone() override;
    // slot 9 MA 0x00055340 Object3D::CopyFrom
    bool copyFrom(const SceneNode& other) override;
    // slot 10 MA 0x0020e410 (an /OPT:ICF body): interface 1 is the render
    // item at +0x160.
    bool getInterface(std::int32_t id, void** out) override;
    // slot 24 MA 0x00054ca0 Object3D::ClearBoundingVolume: the node's, then
    // the box around the meshes.
    void clearBoundingVolume() override;
    // slot 27 MA 0x00053e20 Object3D::SetShadowType: kept, then passed to the
    // children.
    bool setShadowType(std::int32_t type) override;
    // slot 28 MA 0x00053e40 Object3D::GetShadowType
    std::int32_t shadowType() override { return m_shadowType; }
    // slot 39 MA 0x00053e00 Object3D::LoadExtra: LoadMeshes (slot 47).
    bool loadExtra(fmt::IniFile& ini, float version) override;
    // slot 42 MA 0x00054ce0 Object3D::PostLoad: a node without a volume of
    // its own (none set explicitly) gets the box around its meshes.
    bool postLoad() override;
    // slot 46 MA 0x00054ba0 (named Object3D::QueryType3): the bounding sphere
    // lets the query in, the volume and then the meshes' triangles are the
    // hit.
    bool queryType3(const SceneQuery& query, SceneQueryResult& result, bool* descend) override;
    // slot 47 MA 0x000554d0 Object3D::LoadMeshes: `num_meshes`, then that
    // many `mesh = "name"` lines, each mesh found through the renderer and
    // added; a "shadow/<name>" file beside it becomes the shadow-volume mesh
    // (shadow type 3).
    virtual bool loadMeshes(fmt::IniFile& ini);

    // --- render item slots (vtable 0x2ebfb0) ------------------------------------------------
    // slot 1 MA 0x00053ed0 Object3D::Render: the world matrix, then each mesh
    // drawn with the accumulated render state.
    bool render() override;
    // slot 2 MA 0x002134c0 (an /OPT:ICF "return true")
    bool prepare(const Frustum& frustum, const Vec3& eye) override {
        (void)frustum;
        (void)eye;
        return true;
    }
    // slot 3 MA 0x00054070 Object3D::RenderShadowVolume
    bool renderShadowVolume(const Vec3& lightDir, bool transparent, bool visible) override;
    // slot 4 MA 0x000541c0 Object3D::RenderProjectedShadow
    bool renderProjectedShadow(const Mat44& projection) override;
    // slot 5 MA 0x00053f10 Object3D::RenderLightmapPass (its loop continues
    // in MA 0x00053f40)
    bool renderLightmapPass() override;
    // slot 6 MA 0x00054280 Object3D::IsTransparent
    bool isTransparent() override;

    // --- non-virtual ------------------------------------------------------------------------
    // MA 0x00054310 Object3D::GetMesh: mesh `index` AddRef'd, or null past
    // the end.
    mgMesh* mesh(std::uint32_t index) const;
    // MA 0x00055450 Object3D::AddMesh: appended and AddRef'd; with
    // `updateBounds`, unless a volume was set explicitly (bit 11), the
    // volume becomes the box around the meshes.
    bool addMesh(mgMesh* mesh, bool updateBounds);
    // MA 0x00054bf0 (unnamed): the mesh removed and released, the volume as
    // AddMesh; false when it is not one of the node's.
    bool removeMesh(mgMesh* mesh, bool updateBounds);
    // MA 0x000548d0 Object3D::ComputeBoundsFromMeshes: the axis-aligned box
    // around the meshes' boxes as an OBBVolume (null when the allocation
    // fails).
    std::unique_ptr<BoundingVolume> computeBoundsFromMeshes() const;
    // MA 0x000545e0 (named Object3D::IntersectMeshes): the query's ray in the
    // node's space against the meshes (with more than one mesh, those whose
    // bounding sphere it hits); the nearest hit (or the first one) fills the
    // result in world space.
    bool intersectMeshes(const SceneQuery& query, SceneQueryResult& result);
    // MA 0x00054350 (named Object3D::Helper_54350): one mesh's triangles
    // against the query's ray (Math::RayMeshIntersect); a hit closer than the
    // query's length fills the result in the mesh's space.
    static bool intersectMesh(const SceneQuery& query, mgMesh* mesh, SceneQueryResult& result);
    // MA 0x00054000 (named Object3D::ShadowVolumeSide): the shadow shader's
    // extrusion: the height of the node's top (centre + 1.5 radii) over the
    // light's downward slope, 0 when not positive.
    void setShadowExtrusion(const Vec3& lightDir) const;
    // MA 0x00053e70 (named Object3D::CreateShadowVolumeMaterial; it makes the
    // projected shadows' material) and MA 0x00054530 (named
    // Object3D::CreateProjectedShadowMaterial; it makes the shadow volumes'
    // material, colour (1, 1, 1, 0x80)).
    mgMaterialBase* createProjectedShadowMaterial() const;
    mgMaterialBase* createShadowVolumeMaterial() const;

    mgD3DRenderer* renderer() const { return m_renderer; }
    const std::vector<mgMesh*>& meshes() const { return m_meshes; }
    mgMesh* shadowMesh() const { return m_shadowMesh; }
    bool isQuad() const { return m_isQuad; }

    // OpenMA: the file manager LoadMeshes looks for the shadow meshes with
    // (the original's File::Exists is global); the node factory gives it.
    void setFileManager(vfs::FileManager* files) { m_files = files; }
    vfs::FileManager* fileManager() const { return m_files; }

    // The shared resources (MA 0x003683cc, 0x003683d0, 0x003683d4,
    // 0x003683d8), for tests.
    static VertexShaderRef* shadowVolumeShader();
    static VertexShaderRef* lightmapPassShader();
    static mgMaterialBase* projectedShadowMaterial();
    static mgMaterialBase* shadowVolumeMaterial();

    // OpenMA, the soft relaunch (which stands in for XLaunchNewImage: the
    // original's process ends holding them). releaseSharedResources gives
    // back, while the renderer exists, the reference the lightmap-pass
    // shader holds on itself from its construction (MA 0x00058f40), the one
    // the last Object3D's release never reaches: the shader goes with the
    // last Object3D or mesh that uses it. forgetSharedResources, once the
    // World and its renderer are gone, drops the four pointers (their objects
    // went with their last holder or with the renderer), so that the next
    // boot's first Object3D makes them again.
    static void releaseSharedResources();
    static void forgetSharedResources();

private:
    // The box around the meshes as the volume (AddMesh, RemoveMesh,
    // ClearBoundingVolume and PostLoad inline it): SetBoundingVolume, then
    // bit 11 cleared again (a computed volume is not an explicit one).
    void setVolumeFromMeshes();

    mgD3DRenderer* m_renderer = nullptr;          // +0x164
    std::vector<mgMesh*> m_meshes;                // +0x168
    mgMesh* m_shadowMesh = nullptr;               // +0x174
    bool m_isQuad = false;                        // +0x178 one mesh of 4 vertices: casts no shadow
    std::int32_t m_shadowType = kShadowProjected; // +0x17c
    vfs::FileManager* m_files = nullptr;          // OpenMA
};

} // namespace ma::engine
