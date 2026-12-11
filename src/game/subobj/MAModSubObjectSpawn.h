#pragma once

// MAModSubObjectSpawn (MoeClassInfo 0x0034cf4c, 0xe4 bytes, vtables
// 0x00308a80, 0x00308a78 at +0x20, 0x00308a70 at +0x24, the node listener
// 0x00308a68 at +0xc4; local/re/maps/subobj.md 5.7): a passive tag that
// marks its node as a spawning point. MASpawner (unit G20) collects the
// spawn modifiers of its tree and places the units it makes at their nodes,
// heading the node's yaw plus SubObjHeading (degrees). It does nothing on
// its own: its slot 23 answers true without consulting the time window.

#include "game/subobj/MAModSubObject.h"

#include <memory>

namespace ma::game {

class MAModSubObjectSpawn : public MAModSubObject {
public:
    // MA 0x0014a590 (unnamed; the constructor): MAModSubObject's; heading 0.
    MAModSubObjectSpawn();
    // MA 0x0014a6e0 MAModSubObjectSpawn::Create (0xe4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0014a7c0 (scalar deleting), MA 0x0014a5e0 (the
    // destructor); the listener's slot 0 MA 0x0014a6d0.
    ~MAModSubObjectSpawn() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x0014a610 (unnamed): "SubObject Spawn".
    const char* typeName() const override;
    // slot 9: MA 0x00143510 MAModSubObject::ResetShared (the parent's
    // Reset, inherited). slot 10: MA 0x001440e0 (inherited). slot 11: MA
    // 0x00011690 (true, inherited).
    // slot 14 (+0x38) MA 0x0014a690 MAModSubObjectSpawn::CopyFrom: the
    // heading unless keepIdentity, then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0014a580 MAModSubObjectSpawn::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0014a680 (unnamed): "Spawn - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x0014a5d0 (unnamed): "Identify subobjects as
    // spawning points.".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00011690 (the shared "true" stub): nothing to do,
    // no time window.
    bool isActiveNow() override { return true; }
    // +0x24 slot 0: MA 0x00120940 (the message's type read, inherited).

    // +0x20 slot 0: MA 0x0014a870 MAModSubObjectSpawn::SaveProperties
    // (SubObjHeading, float), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0014a950 MAModSubObjectSpawn::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    float subObjHeading() const { return m_subObjHeading; }

protected:
    float m_subObjHeading = 0.0f; // +0xe0 (degrees, key SubObjHeading)
};

} // namespace ma::game
