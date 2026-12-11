#pragma once

// MAModSubObjPosSnap (MoeClassInfo 0x0034d0b8, 0x10c bytes, vtables
// 0x00309eb8 with 30 slots, 0x00309eac at +0x20, 0x00309ea4 at +0x24 and
// the node listener 0x00309e9c at +0xc4; local/re/maps/subobj.md 5.7):
// while in its time window the bound node is placed at SnapTo; once
// ShouldRun says no, it eases back at SnapSpeed per second. No retail .mtb
// file uses it.
//
// The return goes to +0xec, which the constructor zeroes and nothing else
// writes: Reset captures the node's position into the current position
// (+0xf8) instead, so the node eases back to its parent's origin. Kept as
// the original does it.

#include "core/Vector.h"
#include "game/subobj/MAModSubObject.h"

#include <memory>

namespace ma::game {

class MAModSubObjPosSnap : public MAModSubObject {
public:
    // MA 0x00153c50 MAModSubObjPosSnap::MAModSubObjPosSnap: MAModSubObject's;
    // SnapTo and the return position 0, SnapSpeed 4, not moving.
    MAModSubObjPosSnap();
    // MA 0x00153fc0 MAModSubObjPosSnap::Create (0x10c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00153cb0 (scalar deleting), MA 0x00153ab0 (the destructor);
    // the listener's slot 0 MA 0x00153c40.
    ~MAModSubObjPosSnap() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the inherited
    // Validate). slot 3: MA 0x00120790 (true, as inherited).
    // slot 4 (+0x10) MA 0x00153b20 (unnamed): "SubObject Snap Position".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00153e30 (unnamed; OpenMA: Tick): the parent's
    // tick (MA 0x00122570); then, while ShouldRun says no and the node is
    // snapped, the position eases back at SnapSpeed and is there within 5
    // degrees' worth (0.0872665) of distance; the node takes it.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00153ae0 (unnamed; OpenMA: Reset): the parent's;
    // with a bound node, the current position is its position.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 11: MA 0x00011690 (true, as inherited).
    // slot 14 (+0x38) MA 0x00153be0 (unnamed; OpenMA: CopyFrom): unless
    // keepIdentity, SnapTo and SnapSpeed; then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slots 16-18: the editor's (MA 0x00153b30, 0x00153cd0, 0x00153d90), not
    // ported.
    // slot 20 (+0x50) MA 0x00153aa0 MAModSubObjPosSnap::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00153bd0 (unnamed): "Snap Pos - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 (the default help text, inherited).
    // slot 23 (+0x5c) MA 0x00153f70 (unnamed; OpenMA: Update): in the time
    // window the current position is SnapTo and, with a bound node, the node
    // takes it and the modifier is snapped. True.
    bool isActiveNow() override;
    // slot 24: MA 0x00122bf0 MAModSubObject::ShouldRun (inherited).

    // +0x20 slot 0: MA 0x00154070 MAModSubObjPosSnap::SaveProperties (SnapTo
    // vec3, SnapSpeed float), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00154200 MAModSubObjPosSnap::LoadProperties: the
    // same keys, then the parent's.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x00120940 (the message's type read, nothing done).

    const Vec3& snapTo() const { return m_snapTo; }
    const Vec3& home() const { return m_home; }
    const Vec3& current() const { return m_current; }
    float snapSpeed() const { return m_snapSpeed; }
    bool snapped() const { return m_snapped; }

protected:
    Vec3 m_snapTo{};          // +0xe0 SnapTo
    Vec3 m_home{};            // +0xec the return position (0; nothing sets it)
    Vec3 m_current{};         // +0xf8 (not set by the constructor; Reset sets it)
    float m_snapSpeed = 4.0f; // +0x104 SnapSpeed
    bool m_snapped = false;   // +0x108
};

} // namespace ma::game
