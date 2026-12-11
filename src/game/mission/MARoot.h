#pragma once

// MARoot, the root of every level (MoeClassInfo 0x0034c394, 0x11c bytes,
// primary vtable 0x002ff3f8 with 24 slots, property interface 0x002ff3ec at
// +0x20, message receiver 0x002ff3e4 at +0x24; unit G27, local/re/maps/ai.md
// 3.1, gameobj.md 4.2, objects.md appendix B): the mission's header (number,
// texts, images, movie, briefing sounds, the mechs the player may choose)
// and, through its keys, the mission's scripting state (MissionState: the
// variables' initial states and names, the objectives).
//
// Slots it keeps: 0, 5, 6, 12, 13, 15, 19 MoeEntity's; 7 (MAEntity::Update),
// 21-23 MAEntity's; 9 is MA 0x000fdcc0 (named MARoot::Activate), a jump to
// MAEntity::Activate (MA 0x00103500); 10 MA 0x00124670 and 11 MA 0x00011690
// are the no-op and "true" MAEntity has; the receiver's slot 0 MA 0x00127bf0
// (G43) is MoeEntity's HandleMessage. Slots 16-18 (MA 0x000fdcd0
// DeclareAttributes, 0x000fe9a0 SetAttribute, 0x000fe230 GetAttribute) are
// the editor's.

#include "game/entity/MAEntity.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::game {

// OpenMA: an MARoot's header fields as one value, as Game::LoadLevelFile,
// Game::LoadMissionHeader and the mech selection copy them (MA 0x000ce460,
// 0x000ce2c0, 0x000c8440).
struct MissionHeader {
    std::uint32_t missionNumber = 0;         // +0x10c
    std::uint32_t feObjectiveCount = 0;      // +0x110
    std::uint32_t briefingText = 0;          // +0x104
    std::uint32_t titleText = 0;             // +0x108
    std::string missionImage;                // +0xa4
    std::string mapImage;                    // +0xb0
    std::string briefingMovie;               // +0xbc
    std::string briefingSounds[5];           // +0xc8 + 12 * i
    std::vector<std::uint32_t> allowedMechs; // +0x98
};

class MARoot : public MAEntity {
public:
    static constexpr int kBriefingSoundCount = 5;

    // MA 0x000fe5c0 MARoot::MARoot: no mechs, empty strings, both texts -1,
    // mission 0, one front-end objective, mission and music type 0; flags
    // 0x400, 0x80 and 0x20 cleared, 0x100 set.
    MARoot();
    // MA 0x000fed20 MARoot::Create (0x11c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x002ff3f8 --------------------------------------------
    // slot 1 (+0x04) MA 0x000fe4f0 MARoot::ScalarDeletingDtor, MA 0x000fe440
    // (the destructor).
    ~MARoot() override;
    // slot 2 (+0x08) MA 0x000fe6f0 (named maybe_MARoot::PostLoad): MAEntity's
    // check, then the root must have no parent ("MARoot can only be the root
    // node"), be the only MARoot of its library ("Only one MARoot can exist in
    // the database"), the library must hold an MAPlayer ("There are no players
    // in this database!  There should be at least one."), the mission image,
    // map image and briefing movie, when named, must exist ("Mission image
    // file is not found '%s'", "Mission map image file ...", "Briefing movie
    // file ...") and, with a template library, every selectable mech must be
    // in it ("Selectable mech '%d' does not exist in the global database").
    // Each failure replaces the error text and answers false.
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x0021cca0 (an ICF "false"): an MARoot has no parent.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x000fdea0: "Root".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x000febe0 MARoot::CopyFrom: without keepIdentity the
    // strings, the mechs and the six header numbers; then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000fdcb0 MARoot::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x002ff3ec) -----------------------
    // slot 0 MA 0x000fedd0 MARoot::SaveProperties: the header keys, the
    // mission variables (mf%d, mfname%d), the objectives (their object lists
    // rebuilt first from the library's MAObjectiveType entities, MA
    // 0x000fe510), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x001007c0 MARoot::LoadProperties: the header keys, then
    // into MissionState the variables and the objectives the root names,
    // then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x000fe510 (unnamed; OpenMA: MARoot::CollectObjectiveTypeCB): an
    // MAObjectiveType (by class name, MA 0x0006ddb0) adds its parent's UID
    // (0 without a parent) to the objects of objective ObjectiveNumber when
    // that is 0-9. Always answers true.
    static bool collectObjectiveTypeCB(engine::MoeEntity& entity);

    // The entity as an MARoot, null when it is none.
    static MARoot* from(engine::MoeEntity* entity);
    // OpenMA: the header fields of `root`; all zero and empty when it is no
    // MARoot (the original reads the fields whatever the root is).
    static MissionHeader headerOf(engine::MoeEntity* root);

    const std::vector<std::uint32_t>& allowedMechs() const { return m_allowedMechs; }
    // The editor's mode of MA 0x000b7830 MAComponentCycleMechs::Initialize
    // (unit G35) writes the list (an STLport assignment, MA 0x000e99c0).
    void setAllowedMechs(const std::vector<std::uint32_t>& mechs) { m_allowedMechs = mechs; }
    const std::string& missionImage() const { return m_missionImage; }
    const std::string& mapImage() const { return m_mapImage; }
    const std::string& briefingMovie() const { return m_briefingMovie; }
    const std::string& briefingSound(int i) const { return m_briefingSounds[static_cast<std::size_t>(i)]; }
    std::uint32_t briefingText() const { return m_briefingText; }
    std::uint32_t titleText() const { return m_titleText; }
    std::uint32_t missionNumber() const { return m_missionNumber; }
    std::uint32_t feObjectiveCount() const { return m_feObjectiveCount; }
    std::int32_t missionType() const { return m_missionType; }
    std::int32_t musicType() const { return m_musicType; }

protected:
    std::vector<std::uint32_t> m_allowedMechs;                     // +0x98 AllowableMechs, am%d
    std::string m_missionImage;                                    // +0xa4 MissionImage
    std::string m_mapImage;                                        // +0xb0 MissionMapImage
    std::string m_briefingMovie;                                   // +0xbc BriefingMovie
    std::array<std::string, kBriefingSoundCount> m_briefingSounds; // +0xc8 BriefingSound%d
    std::uint32_t m_briefingText = 0xffffffff;                     // +0x104 BriefingText
    std::uint32_t m_titleText = 0xffffffff;                        // +0x108 TitleText
    std::uint32_t m_missionNumber = 0;                             // +0x10c MissionNumber
    std::uint32_t m_feObjectiveCount = 1;                          // +0x110 NumberFEMissionObjectives
    std::int32_t m_missionType = 0;                                // +0x114 MissionType
    std::int32_t m_musicType = 0;                                  // +0x118 MusicType
};

} // namespace ma::game
