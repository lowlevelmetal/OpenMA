#pragma once

// The ChatterBox's sound database (local/re/maps/audio.md 4.1, objects map 8
// and Appendix B): the objects of the \Sound\*.cbx DBNode streams, mgCore
// RuntimeClass objects (DBNode, unit E01) loaded into the ChatterBox's
// database (ChatterBox.h). Their tree is the database's tree: an event's
// children are the waves it plays and nested events; a wave's children are
// played when it ends.
//
//   ChatterObj (vtable 0x30255c, 0x48 bytes)   a plain node (folders)
//     ChatterObjWav (ChatterObjWav.h)          one wave file
//     ChatterObjEvent (ChatterObjEvent.h)      a sound event and its four kinds
//
// Every class has the DBNode's two secondary interfaces: the editor's
// attribute interface at +0xc (Declare/Set/GetAttribute, not ported) and the
// tree interface at +0x10, whose only slot is the destructor (omitted, PLAN
// 4.6). Their deleting-destructor thunks are cited with each destructor.
//
// The objects are allocated from the heap "ChatterBox\ChatterObj" (made on
// first use with the small-block pools); the port allocates them with the
// C++ allocator and makes the heap all the same (chatterObjHeap()).

#include "engine/core/DBNode.h"

#include <cstdint>
#include <memory>

namespace ma::engine::mem {
struct Heap;
}

namespace ma::game {

class ChatterObj : public engine::DBNode {
public:
    // MA 0x001167c0 (unnamed; OpenMA: ChatterObj::ChatterObj): DBNode's, and
    // nothing of its own.
    ChatterObj() = default;
    // MA 0x001167e0 (unnamed; the destructor body: DBNode's, MA 0x0002c820),
    // MA 0x001168f0 (deleting; slot 3), and the secondary interfaces' thunks
    // MA 0x00116810 (+0xc) and MA 0x00116820 (+0x10).
    ~ChatterObj() override = default;

    // MA 0x00116830 ChatterObj::Create (the class's factory): the heap, then
    // the object (the constructor inlined).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00388bb0).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x001167b0 ChatterObj::GetRuntimeClass (descriptor 0x34c69c)
    const moe::ClassInfo& runtimeClass() const override;
    // slots 4-7, 9-11: DBNode's (LoadProperties MA 0x0002cbc0, SaveProperties
    // MA 0x0002cdf0, Initialize MA 0x00011690, Release MA 0x000117e0, SetOwner
    // MA 0x0002c7f0, IsValidChild and slot 11 MA 0x00071750).
    // slot 8 MA 0x00116800 (unnamed)
    const char* typeDescription() const override { return "Generic Chatter Object"; }
};

// The heap "ChatterBox\ChatterObj" (0x00388bb8), made on first use with the
// small-block pools (flags | 0x1000) by every Chatter class's factory; the
// original also records it as the next allocation's heap (0x00388bb4).
engine::mem::Heap* chatterObjHeap();

} // namespace ma::game
