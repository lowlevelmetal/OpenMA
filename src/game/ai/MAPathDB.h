#pragma once

// MAPathDB, the level's path database (MoeClassInfo 0x0034cb90, 0xb8 bytes,
// primary vtable 0x003060b8 with 24 slots, property interface 0x003060b0 at
// +0x20, message receiver 0x003060a8 at +0x24; unit G11, local/re/maps/
// ai.md 2.7): the entity that names the level's two path graphs, the mech
// map and the road map (\Pathfinding\<Level>_Mech.map and _Traffic.map,
// docs/formats/road-map.md), and loads them when it activates. The brains
// and the AI states look the graphs up through the current database (the
// global 0x00387ae8, which Activate sets). One per level.
//
// Slots it keeps: 0 MoeTreeNode's, 5 and 6 MoeEntity's, 7 MA 0x00124720
// (MAEntity's Update copy), 8 the no-op, 11 MA 0x00011690 (true), 12, 13, 15
// and 19 MoeEntity's, 14 MAEntity's CopyFrom (MA 0x00103380), 21-23
// MAEntity's; the receiver's slot 0 MA 0x00120500 (MoeEntity's
// HandleMessage, unit E15). Slots 16-18 (MA 0x00132a00 DeclareAttributes,
// 0x00132f80 SetAttribute, 0x00132b80 GetAttribute) are the editor's and
// not ported. Parity record: docs/parity/G11-ai-brains.md.

#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class MoePathGraph;
} // namespace ma::engine

namespace ma::game {

class MAPathGraph;

class MAPathDB : public MAEntity {
public:
    // The graphs GetGraph hands out.
    static constexpr std::int32_t kMechMap = 0; // +0xa4
    static constexpr std::int32_t kRoadMap = 1; // +0xb4

    // MA 0x00132c10 MAPathDB::MAPathDB: MAEntity's, both names empty, no
    // graphs, MoeEntity flag 0x8 set, and the static 0x00388e10 (written,
    // never read) pointed at it.
    MAPathDB();
    // MA 0x00132de0 MAPathDB::Create (0xb8 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x003060b8 --------------------------------------------
    // slot 1 (+0x04) MA 0x00132e90 MAPathDB::ScalarDeletingDtor, MA 0x00132cc0
    // (the destructor: the names freed, then MAEntity's). The graphs are not
    // freed here: Deactivate does that.
    ~MAPathDB() override;
    // slot 2 (+0x08) MA 0x00132eb0 (named maybe_MAPathDB::PostLoad;
    // OpenMA: MAPathDB::Validate): MAEntity's check, then at most one
    // MAPathDB in the library ("Only one MAPathDB can exist in the
    // database").
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x00132d40 MAPathDB::IsValidParent: refused while
    // this entity's library already holds an MAPathDB, MoeEntity's answer
    // (MA 0x00070d30, true) otherwise.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00132a70: "Pathfinding Data".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00132a80 (named maybe_MAPathDB::Activate):
    // MAEntity's activation, then two new graphs (MAPathGraph); each named
    // map is loaded into its graph (slot 2) and a failed load fails the
    // activation. Then this database becomes the current one (0x00387ae8).
    bool activate() override;
    // slot 10 (+0x28) MA 0x001329a0 (named maybe_MAPathDB::Deactivate):
    // MoeEntity's no-op (MA 0x00070d20), then each graph cleared
    // (MoePathGraph::Clear, MA 0x0021a720) and deleted.
    void onRemove() override;
    // slot 20 (+0x50) MA 0x00132990 MAPathDB::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x003060b0) -----------------------
    // slot 0 MA 0x00133020 MAPathDB::SaveProperties: "Mech Map" and "Road
    // Map" (strings), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00133150 MAPathDB::LoadProperties: "Mech Map" and "Road
    // Map", the current names by default (the characters up to the first
    // NUL), then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00132be0 MAPathDB::GetGraph(i): the mech map (0) or the road map
    // (1); null for any other index and before the activation.
    engine::MoePathGraph* graph(std::int32_t index) const;

    // 0x00387ae8: the database that activated last (null between levels).
    static MAPathDB* current();

    const std::string& mechMap() const { return m_mechMap; }
    void setMechMap(std::string name) { m_mechMap = std::move(name); }
    const std::string& roadMap() const { return m_roadMap; }
    void setRoadMap(std::string name) { m_roadMap = std::move(name); }

private:
    std::string m_mechMap;                    // +0x98 "Mech Map"
    std::unique_ptr<MAPathGraph> m_mechGraph; // +0xa4
    std::string m_roadMap;                    // +0xa8 "Road Map"
    std::unique_ptr<MAPathGraph> m_roadGraph; // +0xb4
};

} // namespace ma::game
