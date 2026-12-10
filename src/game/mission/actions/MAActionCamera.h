#pragma once

// MAActionCamera (MoeClassInfo 0x0034d4e4, 0x84 bytes, vtables 0x0030d820,
// 0x0030d818 at +0x20, 0x0030d810 at +0x24; camera.md 5): starts a cut-scene
// camera sequence. Its children are MoeEntityReferences naming the cameras;
// Activate collects their UIDs, Perform hands the list to the first camera
// (MACamera slot 27, StartSequenceDelayed) with the delay, in the full-screen
// slot 0.

#include "game/mission/actions/MAAction.h"

#include <vector>

namespace ma::game {

class MAActionCamera : public MAAction {
public:
    // MA 0x0016a8d0 MAActionCamera::MAActionCamera, inlined in MA 0x0016a970:
    // MAAction's, a delay of 0, an empty camera list and flag 0x8.
    MAActionCamera();
    // MA 0x0016a970 MAActionCamera::Create (0x84 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016aa50 (scalar deleting), MA 0x0016a910
    // MAActionCamera::~MAActionCamera (the list freed, MA 0x001b0050).
    ~MAActionCamera() override;
    // slot 4 (+0x10) MA 0x0016a780 MAActionCamera::GetTypeName: "Action -
    // Activate Camera".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x0016aa70 MAActionCamera::Activate: MoeEntity's
    // (MA 0x00070d10; false stops here); then the target UID (+0x74) of each
    // child that is exactly a MoeEntityReference is appended to the list (the
    // list is not emptied first: each activation appends again). True.
    bool activate() override;
    // slot 14 (+0x38) MA 0x0016a750 MAActionCamera::CopyFrom: MAAction's only
    // (neither the delay nor the list).
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016a740 MAActionCamera::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016a870 MAActionCamera::Execute: with a non-empty
    // list, the first UID's entity (FindByUID), when it is an MACamera, gets
    // StartSequenceDelayed(delay, 0, &list, 0).
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x0016aaf0 MAActionCamera::SaveProperties (Delay,
    // float).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016abd0 MAActionCamera::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    float delay() const { return m_delay; }
    void setDelay(float delay) { m_delay = delay; }
    const std::vector<std::uint32_t>& cameras() const { return m_cameras; }

protected:
    float m_delay = 0.0f;                 // +0x74 Delay (seconds)
    std::vector<std::uint32_t> m_cameras; // +0x78..+0x80 the cameras' UIDs
};

} // namespace ma::game
