#pragma once

// MARoad (MoeClassInfo 0x0034c7cc, 0x170 bytes, primary vtable 0x003032b8
// with 25 slots, property interface 0x003032b0, message receiver 0x003032a8;
// unit G13, local/re/maps/world.md 9.2): a placed road piece. Its
// RoadDefinition names a .road file, read once per path into a cache; the
// definition's model is instantiated at RoadPosition and RoadRotation when
// the piece activates, and its attachment rays are placed in the world so
// that LinkRoads can join neighbouring pieces. The AI does not use the
// pieces: it drives on the level's compiled road graph (*_Traffic.map).
//
// Slots it keeps from MAEntity: 0, 5, 6, 8, 11-13, 15, 19, 21-23; 7 MA
// 0x00124720 is MAEntity's Update. Slots 16-18 (MA 0x0011d100
// DeclareAttributes, 0x0011ead0 SetAttribute, 0x0011d3d0 GetAttribute) are
// the editor's.

#include "core/Transform.h"
#include "core/Vector.h"
#include "game/entity/MAEntity.h"
#include "game/world/roads/RoadDef.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class SceneNode;
}

namespace ma::game {

class MARoad : public MAEntity {
public:
    // MA 0x0011ee30 MARoad::MARoad: no model, an empty definition, position
    // zero, rotation SetEuler(0, 0, 0); flag 0x80 cleared, length and width
    // 0, +0x80 = 1, ShadowReceiverType 1.
    MARoad();
    // MA 0x0011f110 MARoad::Create (0x170 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x003032b8 ----------------------------------------------
    // slot 1 (+0x04) MA 0x0011f920 MARoad::ScalarDeletingDtor, MA 0x0011f1c0
    // (the destructor: Deactivate's body, then the members and MAEntity's).
    ~MARoad() override;
    // slot 2 (+0x08) MA 0x0011ea60 (named maybe_MARoad::PostLoad; OpenMA:
    // MARoad::Validate): MAEntity's, then a parent that is kind of
    // MARoadGroup; otherwise "MARoad requires a 'MARoadGroup' parent".
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x0021cca0 (the ICF "return false", unit E06's):
    // a road piece is no valid parent of anything moved under it.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x0011d1d0: "Road Piece".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x001203f0 (named maybe_MARoad::Activate):
    // MAEntity's; outside the editor the environment's UID is looked up
    // (MAEntity::FindEnvironmentUID); then the model (CreateModel), made not
    // collidable outside the editor. When the model fails, Deactivate (slot
    // 10) runs and the answer is false.
    bool activate() override;
    // slot 10 (+0x28) MA 0x0011ef10 (named maybe_MARoad::Deactivate):
    // MoeEntity's no-op (MA 0x00070d20), the attachments and the nodes
    // dropped, the model destroyed (its slot 4).
    void onRemove() override;
    // slot 14 (+0x38) MA 0x0011eb30 MARoad::CopyFrom: the definition path,
    // position and rotation always; length and width without keepIdentity;
    // then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0011d0f0 MARoad::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 24 (+0x60) MA 0x00011b30 (no-op): the damage message (0x65)
    // handler the receiver calls; MATerrain overrides it.
    virtual void onDamageMessage(engine::MoeMsg& /*msg*/) {}

    // --- property interface (+0x20, vtable 0x003032b0) -----------------------
    // slot 0 MA 0x0011f240 MARoad::SaveProperties: RoadDefinition (string),
    // RoadPosition (vec3), RoadRotation (type 14), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0011f400 MARoad::LoadProperties: RoadDefinition ("" by
    // default); RoadOrientation (a Double Variant, -1000000, by default): when present,
    // the rotation is SetEuler(it, 0, 0), otherwise RoadRotation (the
    // current rotation by default); RoadPosition (the current position by
    // default); then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- message receiver (+0x24, vtable 0x003032a8) -------------------------
    // slot 0 MA 0x0011d190 (unnamed; shared with MATerrain): MoeEntity's,
    // then a damage message (type 0x65) goes to slot 24.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00120330 MARoad::CreateModel(path): true at once for an empty
    // path. The cached definition (GetCached) into +0x98; the first
    // attachment remembered (+0x160); the definition's model instantiated
    // through the World's ResourceCache, added to the scene (dynamic), owned
    // by this piece, placed (slots 12, 13), casting no shadow; then the rays
    // placed (MA 0x0011d360). False when the definition or the model fails.
    bool createModel(const std::string& path);
    // MA 0x00120270 RoadDef::GetCached(path, def), on this piece: the
    // definition cached under the path's CRC-32 without case is copied into
    // `def` and its attachments made this piece's, unlinked (their world
    // rays stay the cached ones until placed). Otherwise the file is loaded
    // (Load) into `def`, which then fills the cache. False when it does not
    // load.
    bool getCachedDefinition(const std::string& path, RoadDef& def);
    // MA 0x0011ff30 RoadDef::Load(path, def), the game part on this piece
    // over the format's (fmt::readRoadFile): the .road file read through the
    // file layer (false when it cannot be); [params] fLength and fWidth
    // into `def` when present; each attachment appended as a ray of this
    // piece (Ray::Set twice, so the direction is normalized), unlinked and
    // placed (RoadRay::PlaceByOwner); the model path (ReadModelPath); the
    // [boundary] corners; the [Roads] nodes (ParseRoadsSection, owner 0).
    bool loadDefinition(const std::string& path, RoadDef& def);
    // MA 0x0011e890 RoadDef::ReadModelPath, the game part: whether the model
    // path gets the "Rainy_" prefix, i.e. whether the piece's environment
    // (+0x164, found in its library) has a precipitation effect and the
    // RainEffect global is set.
    bool rainy() const;
    // MA 0x0011d360 (unnamed; OpenMA: MARoad::PlaceRays): every attachment's
    // and every node's ray placed at the piece's position and rotation
    // (RoadRay::Transform).
    void placeRays();

    // MA 0x0011d1c0 (unnamed): the model node (+0xdc).
    engine::SceneNode* modelNode() const { return m_node; }
    const RoadDef& definition() const { return m_def; }
    RoadDef& definition() { return m_def; }
    const std::string& definitionPath() const { return m_definitionPath; }
    const Vec3& roadPosition() const { return m_position; }
    void setRoadPosition(const Vec3& p) { m_position = p; }
    Transform& roadRotation() { return m_rotation; }
    const Transform& roadRotation() const { return m_rotation; }
    std::uint32_t environmentUid() const { return m_environmentUid; }

    // OpenMA: empties the definition cache (the original keeps it for the
    // whole run; tests start from an empty one).
    static void clearDefinitionCache();
    // OpenMA: the number of cached definitions.
    static std::size_t cachedDefinitionCount();

private:
    RoadDef m_def;                              // +0x98 (0x44 bytes)
    engine::SceneNode* m_node = nullptr;        // +0xdc the model
    std::string m_definitionPath;               // +0xe0 RoadDefinition
    Vec3 m_position;                            // +0xec RoadPosition
    Transform m_rotation;                       // +0x100 RoadRotation (0x60 bytes)
    const RoadRay* m_firstAttachment = nullptr; // +0x160 (written by CreateModel; no reader found)
    std::uint32_t m_environmentUid = 0;         // +0x164 the MAEnvironment's UID
};

// The entity as an MARoad: null when it is none (OpenMA: a stand-in of a
// class not ported yet is a plain MoeEntity, and is none).
MARoad* asRoad(engine::MoeEntity* entity);

} // namespace ma::game
