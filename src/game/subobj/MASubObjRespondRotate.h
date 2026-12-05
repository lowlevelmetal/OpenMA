#pragma once

// MASubObjRespondRotate (MoeClassInfo 0x0034ce34, 0x108 bytes, vtables
// 0x00307df0, 0x00307de4 at +0x20, 0x00307ddc at +0x24, the node listener
// 0x00307dd4 at +0xc4; local/re/maps/subobj.md 2.5): a scripted response
// that turns the bound node by an Euler offset over a time once its respond
// state is activated (drawbridges, turret covers, hangar parts).

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MASubObjRespondRotate : public MAModSubObject {
public:
    // MA 0x001442f0 MASubObjRespondRotate::MASubObjRespondRotate:
    // MAModSubObject's; offset 0, duration 1 ms, delay 0, not done, start
    // angles 0; respond-capable.
    MASubObjRespondRotate();
    // MA 0x00144740 MASubObjRespondRotate::Create (0x108 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00144370 (scalar deleting), MA 0x001440b0 (the
    // destructor); the listener's slot 0 MA 0x001442e0.
    ~MASubObjRespondRotate() override;
    // slot 2 (+0x08) MA 0x001647d0 MAModSubObject::ResolveTemplate.
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x001440f0 (unnamed): "MASubObjRespondRotate".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x001447f0 MASubObjRespondRotate::Reset: the
    // parent's, then Begin.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x00144270 (unnamed): the offset, duration and delay
    // (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001440a0 MASubObjRespondRotate::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00144a20 (unnamed): "<Response> Rotate: " and the
    // respond state's name.
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00142de0 (unnamed): "Rotates a sub object in
    // response to a game state".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00144580 MASubObjRespondRotate::Update: a
    // responding modifier waits for its activation; until done, once the
    // delay has passed, t = (elapsed - delay) / duration (unsigned ms as x87
    // values): past the duration the node gets start + offset and the
    // modifier is done, otherwise t * offset + start (each angle rounded to
    // float), as Euler angles. True. (No time window.)
    bool isActiveNow() override;
    // slot 25 (+0x64) MA 0x00144730 MASubObjRespondRotate::Activate: the
    // sub-modifier's, then Begin.
    void activateRespond() override;
    // slot 26 (+0x68) MA 0x001441c0 MASubObjRespondRotate::Deactivate: the
    // sub-modifier's, done, and the node turned to start + offset.
    void deactivateRespond() override;
    // slot 27 (+0x6c) MA 0x00144240 MASubObjRespondRotate::IsDone: not
    // activated, or done.
    bool isDone() override;

    // +0x20 slot 0: MA 0x00144810 MASubObjRespondRotate::SaveProperties
    // (TranslateRotation, the offset as a type-14 Euler value;
    // TranslateTime, TranslateDelay uint32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00144b40 MASubObjRespondRotate::LoadProperties: the
    // rotation (default the Euler form of 0, 0, 0) read back as Euler
    // angles into the offset; the times; then the parent's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x001446a0 MASubObjRespondRotate::Begin: the start time is now, the
    // start angles are the bound node's rotation as Euler angles (read from
    // a copy of its transform), not done.
    void begin();

    const Vec3& offset() const { return m_offset; }
    std::uint32_t translateTime() const { return m_translateTime; }
    std::uint32_t beginTime() const { return m_beginTime; }
    std::uint32_t translateDelay() const { return m_translateDelay; }
    bool done() const { return m_done; }
    const Vec3& startAngles() const { return m_startAngles; }

protected:
    Vec3 m_offset{};                    // +0xe0 (radians)
    std::uint32_t m_translateTime = 1;  // +0xec (ms, key TranslateTime)
    std::uint32_t m_beginTime = 0;      // +0xf0
    std::uint32_t m_translateDelay = 0; // +0xf4 (ms, key TranslateDelay)
    bool m_done = false;                // +0xf8
    Vec3 m_startAngles{};               // +0xfc
};

} // namespace ma::game
