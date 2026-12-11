#pragma once

// MATerrain (MoeClassInfo 0x0034bd88, 0x108 bytes, primary vtable 0x002fbad8
// with 25 slots, property interface 0x002fbad0 at +0x20, message receiver
// 0x002fbac8 at +0x24; unit G17; local/re/maps/world.md 2.2, 2.6): the
// level's terrain entity, a child of the level's root. It carries the
// heightfield and the terrain settings of the level file and, as it
// activates, makes the engine's Terrain (unit E13) and its scene node, which
// it keeps in two globals the gameplay samples:
//
//   MA 0x00387d38 the Terrain   (terrain(); the physics, decals, cameras)
//   MA 0x00387d34 the MATerrain (instance(); effects and wrecks attach here)
//
// Order of creation (world.md 2.2): LoadProperties keeps the settings and
// the height bitmap (nothing reaches the engine yet); Validate checks the
// parent, the count and the texture files; Activate makes the Terrain, its
// node, then applies the settings in a fixed order and initialises the
// terrain; OnRemove tears it down.
//
// Slots it keeps from MAEntity: 0, 5-8, 11-15, 19, 21-23. The receiver's
// slot 0 is MA 0x0011d190 (unit G13's, shared with MARoad): MoeEntity's
// HandleMessage (MA 0x00127bf0), then for an MADamageMsg (type 0x65) the
// primary slot 24 with the message. MATerrain's slot 24 is empty, so the
// port keeps MAEntity's receiver, which does the same here.
// Slots 16-18 (MA 0x000de350 DeclareAttributes, 0x000df080 SetAttribute,
// 0x000de6c0 GetAttribute) are the editor's and not ported; SetAttribute is
// the only caller of Terrain::SetSize.
//
// Frame rate (PLAN 4.11): the terrain does not move; nothing here is drawn
// state.

#include "core/Math.h"
#include "fmt/PicImage.h"
#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class Terrain;
class TerrainSceneNode;
} // namespace ma::engine

namespace ma::game {

class MATerrain : public MAEntity {
public:
    // MA 0x000debc0 MATerrain::MATerrain (assembly read): no node, terrain
    // or bitmap; spacing 4, heights -20..100, detail blend 0.33, detail
    // multiplier 32, no modulation, 32 quads per cell, empty names; MAEntity
    // +0x80 set; flags 0x80 and 0x20 cleared and the group flag 0x8 set; then
    // MoeEntity::SetCollidable(true) called directly.
    MATerrain();
    // MA 0x000deda0 MATerrain::Create (0x108 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x002fbad8 ------------------------------------------------
    // slot 1 (+0x04) MA 0x000dee50 (scalar deleting), MA 0x000decd0
    // MATerrain::~MATerrain: the bitmap deleted, the five names, then
    // MAEntity's. The terrain and its node are OnRemove's. OpenMA: what
    // OnRemove left (an entity destroyed without it) is freed too, and the
    // globals that name this entity or its terrain are cleared.
    ~MATerrain() override;
    // slot 2 (+0x08) MA 0x000dee70 MATerrain::Validate (assembly read):
    // MAEntity's; then the parent must be the library's root ("MATerrain
    // parent must be the root node"), the library may hold one MATerrain
    // (MoeEntityLibrary::CountOfClassName of the class name > 1: "Only one
    // MATerrain can exist in the database"), and each non-empty texture name
    // must exist (File::Exists: "'Base Texture' file is not found '%s'", then
    // 'Detail Texture', 'Detail Texture 1').
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x000de5e0 (named maybe_MATerrain::CanParent; the
    // IsValidParent slot): the parent must be its library's root and have no
    // child that is kind of MATerrain; then MAEntity's slot 3 (MA 0x00070d30,
    // true).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x000de5d0: "Terrain".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x000dea40 MATerrain::Activate (assembly read):
    // MAEntity's; then once (MA 0x00387d28): a new Terrain (MA 0x000662b0),
    // a TerrainSceneNode on the World's scene manager and renderer (from the
    // "SceneMgr\SceneNode" heap, MA 0x002136b0) added to the scene
    // (AddToScene(node, 0, false)) and owned by this entity, the two
    // globals, the terrain lit (SetLighting(true)), ApplySettings, and
    // Terrain::Initialize. True when MAEntity's is.
    bool activate() override;
    // slot 10 (+0x28) MA 0x000de640 (named MATerrain::Deactivate; the
    // OnRemove slot, assembly read): MAEntity's (MA 0x00070d20, a no-op);
    // then, with a terrain and while active: inactive, Terrain::Shutdown, the
    // terrain deleted, the World's scene manager asked for (the answer is
    // not used), the node's slot 4 (DestroyTree) and the terrain global
    // cleared. The entity global (0x00387d34) is not cleared.
    void onRemove() override;
    // slot 20 (+0x50) MA 0x000de340 MATerrain::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 24 (+0x60) MA 0x00011b30 (the no-op with one argument): the damage
    // hook MATerrain adds; the receiver's slot 0 (MA 0x0011d190, see above)
    // calls it with an MADamageMsg. Empty here.
    virtual void onDamageMessage(const engine::MoeMsg& /*msg*/) {}

    // --- property interface (+0x20, vtable 0x002fbad0) ---------------------------
    // slot 0 MA 0x000df550 MATerrain::SaveProperties: the settings and the
    // five names, then (with a terrain global) the terrain's height bitmap
    // as "TerrainHeight Field" (MA 0x001fd710), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x000dfc90 MATerrain::LoadProperties (assembly read): the
    // settings and names, the current values by default (TerrainDetailModulate
    // as int32, read as uint32 != 0); a blob "TerrainHeight Field" replaces
    // the bitmap (an mgBitmap loaded from it, MA 0x001fd8b0; on success
    // ApplyHeightBitmap, otherwise deleted); then ApplySettings. MAEntity's
    // keys are not read. Always true.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual ---------------------------------------------------------------
    // MA 0x000de500 MATerrain::ApplyHeightBitmap: with a terrain and a
    // bitmap, Terrain::SetHeightBitmap (a copy) and the bitmap deleted; then,
    // with a terrain, the cells (+0x100, +0x104) = the sample counts divided
    // by the cell size (integer division). OpenMA: a cell size of 0 (a
    // division by zero) gives 0 cells.
    void applyHeightBitmap();
    // MA 0x000de8a0 MATerrain::ApplySettings: with a terrain, in this order:
    // SetSampleSpacing, SetCellVerts, SetMinHeight, SetMaxHeight, the detail
    // multiplier (+0x888) and blend (+0x88c) written directly,
    // SetDetailModulate, SetBaseTexture, SetDetailTexture, SetDetailTexture1,
    // ApplyHeightBitmap.
    void applySettings();

    // MA 0x000de590 MATerrain::GetHeight(position): Terrain::GetHeight (MA
    // 0x000628a0) on a copy of the position; 0 without the terrain global.
    static X87 getHeight(const Vec3& position);
    // MA 0x000de970 MATerrain::GetHeightXZ(x, z): the same at (x, 0, z).
    static X87 getHeightXZ(float x, float z);
    // MA 0x000de9d0 MATerrain::GetNormal(out, position): the normal of
    // Terrain::GetHeightAndNormal (MA 0x00062ad0) on a copy of the position;
    // (0, 0, 0) without the terrain global. OpenMA: outside the heightfield,
    // where that function does not write its normal (the original copies an
    // uninitialised stack vector), (0, 0, 0) too.
    static void getNormal(Vec3& out, const Vec3& position);

    // MA 0x00387d38: the terrain Activate made, or null.
    static engine::Terrain* terrain();
    // MA 0x00387d34: the MATerrain that activated last, or null.
    static MATerrain* instance();

    engine::TerrainSceneNode* sceneNode() const { return m_node; }
    engine::Terrain* ownTerrain() const { return m_terrain.get(); }
    const fmt::PicImage* heightBitmap() const { return m_heightBitmap.get(); }
    float sampleSpacing() const { return m_spacing; }
    float minHeight() const { return m_minHeight; }
    float maxHeight() const { return m_maxHeight; }
    float detailBlend() const { return m_detailBlend; }
    float detailMultiplier() const { return m_detailMultiplier; }
    bool detailModulate() const { return m_detailModulate; }
    std::int32_t cellVerts() const { return m_cellVerts; }
    const std::string& heightMapName() const { return m_heightMapName; }
    const std::string& baseMapName() const { return m_baseMapName; }
    const std::string& detailMapName() const { return m_detailMapName; }
    const std::string& detailMap1Name() const { return m_detailMap1Name; }
    const std::string& curveName() const { return m_curveName; }
    std::int32_t cellsX() const { return m_cellsX; }
    std::int32_t cellsZ() const { return m_cellsZ; }

private:
    engine::TerrainSceneNode* m_node = nullptr;    // +0x98 (the scene's; DestroyTree deletes it)
    std::unique_ptr<engine::Terrain> m_terrain;    // +0x9c
    std::unique_ptr<fmt::PicImage> m_heightBitmap; // +0xa0 "TerrainHeight Field" until applied
    float m_spacing = 4.0f;                        // +0xa4 "TerrainWorldScale"
    float m_minHeight = -20.0f;                    // +0xa8 "TerrainMinHeight"
    float m_maxHeight = 100.0f;                    // +0xac "TerrainMaxHeight"
    // +0xb0: not written by the class.
    float m_detailBlend = 0.33f;      // +0xb4 "TerrainDetailBlend" (0x3ea8f5c3)
    float m_detailMultiplier = 32.0f; // +0xb8 "TerrainDetailMult"
    bool m_detailModulate = false;    // +0xbc "TerrainDetailModulate"
    std::int32_t m_cellVerts = 32;    // +0xc0 "TerrainCellSize"
    // The five names (world.md 2.2: the height map and the curve are loaded
    // and saved but never reach the engine; retail levels store empty ones).
    std::string m_heightMapName;  // +0xc4 "TerrainHeightMap"
    std::string m_baseMapName;    // +0xd0 "TerrainBaseMap"
    std::string m_detailMapName;  // +0xdc "TerrainDetailMap"
    std::string m_detailMap1Name; // +0xe8 "TerrainDetailMap 1"
    std::string m_curveName;      // +0xf4 "TerrainCurve"
    // +0x100, +0x104: the cells across and deep (the editor's "xCells" and
    // "zCells"); not initialised by the constructor (OpenMA: 0).
    std::int32_t m_cellsX = 0;
    std::int32_t m_cellsZ = 0;
};

} // namespace ma::game
