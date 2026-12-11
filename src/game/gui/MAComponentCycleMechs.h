#pragma once

// MAComponentCycleMechs (RuntimeClass, parent MAComponentCycle; vtable
// 0x2f7700, 22 slots, 0x1d8 bytes, descriptor 0x34bb48; frontend map 5:
// "Barrel ('Mech Selection)") and MAComponentCycleMission (vtable 0x2f7828,
// 0x1d8 bytes, descriptor 0x34bb60: "Barrel (Mission Selection)"): the
// barrels whose items Initialize fills, the 'Mechs a mission allows
// (MAMenuMechSelect) and the missions MissionList.ini and D:\Missions list
// (MAMenuNewMission). Neither adds a field.
//
// Their other slots are MAComponentCycle's through stubs the two classes
// share: slot 4 MA 0x000b7680 (a jump to MAComponentCycle::LoadProperties),
// slot 5 MA 0x000b7690 (to WriteAttributes), slot 7 MA 0x000b75f0 (to
// Release), slot 13 MA 0x000b7600 and slot 14 MA 0x000b7610 (calls of
// Render and Update), slot 21 MA 0x000b8aa0 (the barrel's own). The port
// inherits them.

#include "game/gui/MAComponentCycle.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class MAComponentCycleMechs : public MAComponentCycle {
public:
    // The frames of a sprite are split among this many 'Mech types (23,
    // the divisions by 0xb21642c9).
    static constexpr std::int32_t kMechTypes = 23;
    // The text id of 'Mech type 0's name; type t's is kMechNameText + t.
    static constexpr std::uint32_t kMechNameText = 0x42;

    // MA 0x000b76c0 MAComponentCycleMechs::ctor: the barrel's; DBNode flags
    // |= 0x11.
    MAComponentCycleMechs();
    // MA 0x000b75d0 MAComponentCycleMechs::dtor, MA 0x000b76f0 (deleting).
    ~MAComponentCycleMechs() override;

    // MA 0x000b7710 MAComponentCycleMechs::Create (0x1d8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845dc).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b75c0 MAComponentCycleMechs::GetRuntimeClass (descriptor 0x34bb48)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 6 (+0x18) MA 0x000b7830 MAComponentCycleMechs::Initialize: the
    // barrel's (false ends it); the items cleared; the mission's library
    // (the Game's, or the World's template library in the editor's mode,
    // which also collects every 'Mech template into the root's allowed
    // list); the 'Mechs GameOptions allows, or with none (outside the
    // editor's form mode) the template of player 0's vehicle; each one's
    // template in the World's template library that is an MAMech becomes an
    // item: its type's name (text 0x42 + type), its UID, its type, active.
    // Then each item sprite's frames per item: its frames / 23, at least 1.
    // True.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000b7620 MAComponentCycleMechs::GetTypeName.
    const char* typeDescription() const override { return "Barrel ('Mech Selection)"; }
    // slot 15 (+0x3c) MA 0x000b7630 MAComponentCycleMechs::GetHelpText.
    const char* helpText() const override {
        return "'Mech selection menu barrel component.  This component may eventually be removed and a "
               "generic barrel component used instead.";
    }

    // MA 0x000b7780 (unnamed; OpenMA: MechNameText): the name text id of a
    // template's 'Mech type (0x42 + type); the original reads the type
    // whether or not the template is an MAMech. OpenMA: kMechNameText
    // without the template.
    static std::uint32_t mechNameText(std::uint32_t templateUid);
    // MA 0x000b77c0 (unnamed; OpenMA: CollectMechTemplateCB): the template
    // id of an MAMech appended to the editor's list 0x003845e0.
    static bool collectMechTemplateCB(engine::MoeEntity& entity);
    // The editor's list (0x003845e0).
    static std::vector<std::uint32_t>& collectedMechTemplates();
};

class MAComponentCycleMission : public MAComponentCycle {
public:
    // MA 0x000b7af0 MAComponentCycleMission::ctor: the barrel's; DBNode flags
    // |= 0x11.
    MAComponentCycleMission();
    // MA 0x000b7a90 MAComponentCycleMission::dtor, MA 0x000b7b20 (deleting).
    ~MAComponentCycleMission() override;

    // MA 0x000b7db0 MAComponentCycleMission::Create (0x1d8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845f0).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b7a80 MAComponentCycleMission::GetRuntimeClass (descriptor 0x34bb60)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 6 (+0x18) MA 0x000b7b40 MAComponentCycleMission::Initialize (with
    // its parts MA 0x000b7bd6 and MA 0x000b7be0): the barrel's (false ends
    // it); the items cleared; Missions\MissionList.ini's missions (the
    // names of the quoted paths; fmt::readMissionList), false when the file
    // loads without a [Missions] section; then every D:\Missions\*.wdf
    // (and any folder but "." and "..") not listed already, as the original
    // searches the list: from the first item, the selection stepped back
    // once per item (MAComponentCycle::selectPrevious, sound and scroll
    // included), comparing names without case; the selection back on the
    // first item. Each mission is an item with id 0, value -1, active. True.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000b7ab0 MAComponentCycleMission::GetTypeName.
    const char* typeDescription() const override { return "Barrel (Mission Selection)"; }
    // slot 15 (+0x3c) MA 0x000b7ac0 MAComponentCycleMission::GetHelpText.
    const char* helpText() const override {
        return "Mission Selection Menu barrel component.  This component may eventually be removed and a "
               "generic barrel component used instead.";
    }
};

} // namespace ma::game
