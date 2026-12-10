#pragma once

// ArtTestEntity (MoeClassInfo 0x0034c36c, 0x18c bytes, primary vtable
// 0x002fef30 with 42 slots, scene observer 0x002fef18 at +0x98, message
// receiver 0x002fef20 at +0x24, property interface 0x002fef28 at +0x20; unit
// G27): the art department's test marker, an MACorporal that takes the next
// model of the art test list as its model when it activates. The list holds
// the first .node file of each folder under \TestArt, gathered when the App
// starts a session with its art-test flag (App +0x1e) through the file
// manager's directory tree; retail never builds that tree, so the list is
// empty and the marker never activates. No shipped level holds one.
//
// Slots it keeps from MACorporal: all but 1, 4, 9, 14 and 20; slot 11 is MA
// 0x000fd3a0, a jump to MACorporal::Preload (MA 0x000e9c20); the property
// slots MA 0x00126cb0 and 0x00126cc0 jump to MACorporal's SaveProperties and
// LoadProperties (MA 0x000eb690, 0x000ecee0); the observer's slot 0 MA
// 0x000fd410 is the deleting destructor's thunk. Slots 16-18 (MA 0x000fd3b0,
// 0x00126ce0, 0x00126cf0) are the editor's.

#include "game/entity/MACorporal.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::game {

class ArtTestEntity : public MACorporal {
public:
    // MA 0x000fd320 (unnamed; the constructor, inlined in Create):
    // MACorporal's, +0x188 = -1.
    ArtTestEntity();
    // MA 0x000fd420 ArtTestEntity::Create (0x18c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x000fd500 (scalar deleting), MA 0x000fd360 (the
    // destructor: the vtables reset, then MACorporal's, MA 0x000eb4c0).
    ~ArtTestEntity() override;
    // slot 4 (+0x10) MA 0x000fd390: "Test Art Marker".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x000fd800 (unnamed; OpenMA: ArtTestEntity::Activate;
    // the plan's index files it under STL and in no unit, it is ported here
    // with its class): while the art test list has models left, the next one
    // becomes the model (+0x120) and the marker activates as an MACorporal and
    // loads its .mtb (MACorporal::LoadMTB(false, false)); answers MACorporal's
    // Activate. Without a model left it answers true and stays inactive.
    bool activate() override;
    // slot 14 (+0x38) MA 0x000fd3d0 (unnamed): +0x188 unless keepIdentity,
    // then MACorporal's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x000fd310 ArtTestEntity::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // MA 0x000fda40 (unnamed; OpenMA: ArtTestEntity::BuildArtList): the list
    // emptied (MA 0x000fd9f0, the vector's erase) and its index reset, then
    // the file manager's directory tree searched: under the first top-level
    // folder named "TestArt" (no case), the first file of each subfolder whose
    // extension is ".NODE" (no case), by full path. Answers the number found.
    // The tree exists only in the file manager's directory-tree mode, which
    // retail never enables (InitPools(false, ...), files.md): the original
    // finds nothing, and so does the port, which does not model that mode.
    static std::int32_t buildArtList();
    // The art test list (0x00388ab0, StaticInit 0x00235470) and the next
    // entry's index (0x00388aac).
    static std::vector<std::string>& artList();
    static std::uint32_t& artIndex();

    std::int32_t value188() const { return m_value188; }

protected:
    // +0x188: -1 from the constructor, copied by CopyFrom; no reader found.
    std::int32_t m_value188 = -1;
};

} // namespace ma::game
