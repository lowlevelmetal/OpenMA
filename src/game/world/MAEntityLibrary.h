#pragma once

// MAEntityLibrary (0x74 bytes, primary vtable 0x00311014 with 8 slots, the
// secondary 0x00311004 at +0x4; local/re/maps/gameobj.md 4.3): the level
// library the Game creates. It adds to MoeEntityLibrary the remap of the
// editor's CSubObjectNode class to MoeSubObject and the copy of a
// MoeSubObject's "SceneNode" property.

#include "engine/moe/MoeEntityLibrary.h"

#include <cstdint>

namespace ma::game {

class MAEntityLibrary : public engine::MoeEntityLibrary {
public:
    // MA 0x001818d0 MAEntityLibrary::MAEntityLibrary: the base, then +0x70 =
    // HashName("CSubObjectNode").
    MAEntityLibrary();
    // slot 3 MA 0x00181990 (scalar deleting), MA 0x00181940
    // MAEntityLibrary::~MAEntityLibrary
    ~MAEntityLibrary() override;

    // slot 5 (+0x14) MA 0x00181960 MAEntityLibrary::OnEntityRemoved: a copy
    // of MoeEntityLibrary's (MA 0x0006c170), the set cleanup of the editor's
    // mode.
    void onEntityRemoved(engine::MoeEntity* entity) override;
    // slot 6 (+0x18) MA 0x001819b0 MAEntityLibrary::OnEntityLoaded(entity,
    // bag): a MoeSubObject takes its "SceneNode" string (default "") when it
    // is not empty.
    void onEntityLoaded(engine::MoeEntity& entity, const moe::PropertyBag& bag) override;
    // slot 7 (+0x1c) MA 0x00181970 MAEntityLibrary::RemapClassId: the id of
    // CSubObjectNode becomes MoeSubObject's.
    std::uint32_t remapClassId(std::uint32_t classId) override;

    std::uint32_t subObjectNodeId() const { return m_subObjectNodeId; } // +0x70

    // The secondary at +0x4 (vtable 0x00311004) has the base's answers (MA
    // 0x0021cca0, 0x001a9fa0, 0x0006bd60: false); nothing to override.

private:
    std::uint32_t m_subObjectNodeId = 0; // +0x70
};

} // namespace ma::game
