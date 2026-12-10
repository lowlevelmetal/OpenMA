#pragma once

// MAObjectiveType (MoeClassInfo 0x0034d82c, 0xa0 bytes, primary vtable
// 0x0030f818 with 24 slots, property interface 0x0030f810, message receiver
// 0x0030f808; unit G27, local/re/maps/ai.md 3.1): a tag under an entity
// marking it as one of the mission's objectives (Objective Type <Unknown> 0,
// Primary 1, Secondary 2, Mission Target 3, and the objective's number).
// Active tags are listed (0x00389238, StaticInit 0x002363b0) for the nation
// statistic "Nation Objectives".
//
// Slots it keeps: 2 MA 0x00133f70 (G18, a forward to MAEntity's Validate), 7
// MA 0x00124720 (G13, MAEntity's Update), 11 MA 0x001433e0 ("true"), the
// receiver's slot 0 MA 0x00126890 (MoeEntity's HandleMessage): what it
// inherits. Slots 16-18 (MA 0x00177b80, 0x00177c30, 0x00177ca0) and the
// editor's choice list MA 0x00177a80 ("<Unknown>", "Primary", "Secondary",
// "Mission Target") are the editor's.

#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::game {

class MAObjectiveType : public MAEntity {
public:
    // MA 0x00177b20 (unnamed; the constructor, inlined in Create): number and
    // type 0; flag 0x400 cleared, 0x108 set.
    MAObjectiveType();
    // MA 0x00177d80 MAObjectiveType::Create (0xa0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00177b60 MAObjectiveType::ScalarDeletingDtor, MA
    // 0x001779f0 (the destructor).
    ~MAObjectiveType() override;
    // slot 3 (+0x0c) MA 0x00177a20 MAObjectiveType::IsValidParent: a parent
    // that is kind of MAGroup, MACorporal or MADummyObj.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00177a10: "Objective Type".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00177ed0 (named maybe_MAObjectiveType::Activate):
    // MAEntity's, then the UID is listed.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00177e70 (named maybe_MAObjectiveType::Deactivate):
    // the first entry of the UID leaves the list; then MoeEntity's (MA
    // 0x00070d20, nothing).
    void onRemove() override;
    // slot 14 (+0x38) MA 0x00177ad0 MAObjectiveType::CopyFrom: the type and
    // the number, whatever keepIdentity says; then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001779e0 MAObjectiveType::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0 MA 0x00177f40 MAObjectiveType::SaveProperties: ObjectiveType,
    // ObjectiveNumber (int32), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1 MA 0x001780c0 MAObjectiveType::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00177d00 (unnamed; OpenMA: MAObjectiveType::CountForNation): the
    // listed tags the level's library (World +0x98) resolves that are exactly
    // MAObjectiveType and belong to `nation`; 0 without a level library.
    static std::int32_t countForNation(std::int32_t nation);
    // The active tags' UIDs (0x00389238..0x00389240).
    static std::vector<std::uint32_t>& activeList();

    std::int32_t objectiveNumber() const { return m_objectiveNumber; }
    void setObjectiveNumber(std::int32_t n) { m_objectiveNumber = n; }
    std::int32_t objectiveType() const { return m_objectiveType; }
    void setObjectiveType(std::int32_t t) { m_objectiveType = t; }

protected:
    std::int32_t m_objectiveNumber = 0; // +0x98 ObjectiveNumber
    std::int32_t m_objectiveType = 0;   // +0x9c ObjectiveType
};

} // namespace ma::game
