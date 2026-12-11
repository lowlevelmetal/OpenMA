#pragma once

// MAModSubObjectRotate (MoeClassInfo 0x0034d304, 0x11c bytes, vtables
// 0x0030c4f8 with 30 slots, 0x0030c4ec at +0x20, 0x0030c4e4 at +0x24 and the
// node listener 0x0030c4dc at +0xc4; local/re/maps/subobj.md 5.7): turns its
// bound node continuously (fans, radar dishes, rotors), each Euler axis at
// its Rotation Speed (radians per second), or swinging back and forth
// between an arc's start and end when the axis has an enabled arc.
//
// The editor slots 16-18 (MA 0x001630c0 DeclareAttributes, 0x001633c0
// SetAttribute, 0x00163670 GetAttribute) are not ported.

#include "core/Vector.h"
#include "game/subobj/MAModSubObject.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectRotate : public MAModSubObject {
public:
    // One axis's arc (+0xec + 16 * axis).
    struct Arc {
        float start = 0.0f;   // +0x0 (radians; key Arc?Start)
        float end = 0.0f;     // +0x4 (key Arc?End)
        float speed = 0.0f;   // +0x8 (the current signed speed)
        bool enabled = false; // +0xc (key Arc?Enabled)
    };

    // MA 0x00163330 MAModSubObjectRotate::MAModSubObjectRotate:
    // MAModSubObject's; no speed, the three arcs cleared.
    MAModSubObjectRotate();
    // MA 0x00163810 MAModSubObjectRotate::Create (0x11c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x001633a0 (scalar deleting), MA 0x00163070 (the destructor:
    // MAModSubObject's); the listener's slot 0 MA 0x00163320.
    ~MAModSubObjectRotate() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x001630b0 (unnamed): "SubObject Rotate".
    const char* typeName() const override;
    // slot 9: MA 0x00143510 MAModSubObject::ResetShared (inherited). slot
    // 10: MA 0x001440e0 (inherited).
    // slot 14 (+0x38) MA 0x00163260 (unnamed): unless keepIdentity the speed
    // and the three arcs (with their current speeds), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00163060 MAModSubObjectRotate::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00163250 (unnamed): "Rotate Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x001630a0 (unnamed): "Rotates the sub object over
    // time".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x001638c0 MAModSubObjectRotate::Update: with a
    // bound node and the time window open (MA 0x00122590): the Euler angles
    // of a copy of the node's rotation; per axis without an arc, angle +=
    // frameDt * speed; with an arc, the arc's speed becomes the axis speed
    // when it is 0 or its magnitude differs from the axis speed's (Math::Abs
    // MA 0x001f5870), angle += frameDt * arc speed, and past the end the
    // angle stops at the end and the arc speed becomes -speed, below the
    // start it becomes +speed and the angle the start. Each sum is rounded to
    // float and compared as a float. The copy gets the angles and becomes the
    // node's rotation. True.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x00163a30 MAModSubObjectRotate::SaveProperties
    // ("Rotation Speed" vec3; ArcXStart, ArcXEnd float, ArcXEnabled int32;
    // the same for Y and Z), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00164080 MAModSubObjectRotate::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    const Vec3& speed() const { return m_speed; }
    const Arc& arc(int axis) const { return m_arcs[static_cast<std::size_t>(axis)]; }
    Arc& arc(int axis) { return m_arcs[static_cast<std::size_t>(axis)]; }

protected:
    Vec3 m_speed;              // +0xe0 (radians per second; key Rotation Speed)
    std::array<Arc, 3> m_arcs; // +0xec (x yaw, y pitch, z roll)
};

} // namespace ma::game
