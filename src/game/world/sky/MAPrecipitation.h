#pragma once

// MAPrecipitation (MoeClassInfo 0x0034ca00, 0x188 bytes, primary vtable
// 0x00304530 with 42 slots, scene observer 0x00304514 at +0x98, message
// receiver 0x0030451c at +0x24, property interface 0x00304524 at +0x20; unit
// G19, local/re/maps/world.md 6.4): the weather's particle effect (rain, snow,
// dust storm) MAEnvironment (unit G18) spawns from its PrecipEffectID
// template. A plain MACorporal that, once active, is indestructible, not
// collidable and casts no shadow.
//
// Slots it keeps from MACorporal: all but 1, 4, 9 and 20; slot 2 MA
// 0x0017ad30 (an ICF copy of Validate), 3 MA 0x00126cd0 (a copy of
// IsValidParent), 7 MA 0x00126d10 (a jump to MACorporal::Update, MA
// 0x000e9530, ArtTestEntity's slot too), 10 MA 0x00126ca0 (a jump to
// OnRemove), 14 MACorporal::CopyFromTemplate; the property slots MA
// 0x00126cb0 and 0x00126cc0 (jumps to MACorporal's SaveProperties and
// LoadProperties); the receiver's slot 0 MA 0x0011c7e0 (MACorporal's
// OnMessage, then a dropped parent read); the observer's slot 0 MA 0x00126d20
// is the deleting destructor's thunk. Slots 16-18 (MA 0x000fd3b0, 0x00126ce0,
// 0x00126cf0) are the editor's.

#include "game/entity/MACorporal.h"

#include <memory>

namespace ma::game {

class MAPrecipitation : public MACorporal {
public:
    // MA 0x00126be0 (unnamed; the constructor, inlined in Create):
    // MACorporal's, nothing more.
    MAPrecipitation();
    // MA 0x00126d30 MAPrecipitation::Create (0x188 bytes).
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00126e10 (scalar deleting), MA 0x00126c10 (the
    // vtables reset, then MACorporal's destructor MA 0x000eb4c0).
    ~MAPrecipitation() override;
    // slot 4 (+0x10) MA 0x00126d00: "Precipitation".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00126c40 MAPrecipitation::Activate: MACorporal's;
    // then flag 0x400 cleared, indestructible, not collidable (slot 5), no
    // shadow (flags 0x8000 and 0x4000 cleared, the node's), flag 0x1000 set.
    // True.
    bool activate() override;
    // slot 20 (+0x50) MA 0x00126bd0 MAPrecipitation::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
};

} // namespace ma::game
