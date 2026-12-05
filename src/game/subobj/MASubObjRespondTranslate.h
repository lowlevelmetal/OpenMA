#pragma once

// MASubObjRespondTranslate (MoeClassInfo 0x0034ce5c, 0x108 bytes, vtables
// 0x00307fe0, 0x00307fd8 at +0x20, 0x00307fd0 at +0x24, the node listener
// 0x00307fc8 at +0xc4; local/re/maps/subobj.md 2.5): a scripted response
// that moves the bound node by an offset over a time once its respond state
// is activated (gates, hangar doors).

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MASubObjRespondTranslate : public MAModSubObject {
public:
    // MA 0x00144f90 MASubObjRespondTranslate::MASubObjRespondTranslate:
    // MAModSubObject's; offset 0, duration 1 ms, delay 0, start position 0,
    // not done; respond-capable.
    MASubObjRespondTranslate();
    // MA 0x00145390 MASubObjRespondTranslate::Create (0x108 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00145010 (scalar deleting), MA 0x00144de0 (the
    // destructor); the listener's slot 0 MA 0x00144f80.
    ~MASubObjRespondTranslate() override;
    // slot 2 (+0x08) MA 0x001647d0 MAModSubObject::ResolveTemplate.
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x00144e20 (unnamed): "MASubObjRespondTranslate".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00145440 MASubObjRespondTranslate::Reset: the
    // parent's; then the start time is now, the start position the bound
    // node's, not done.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x00144f20 (unnamed): the offset, duration and delay
    // (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00144dd0 MASubObjRespondTranslate::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001456b0 (unnamed): "<Response> Translate: " and
    // the respond state's name.
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00144e10 (unnamed): "Translates the object in
    // response to a game state".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x001451d0 MASubObjRespondTranslate::Update: as the
    // rotation's, moving the node's position: past the duration offset +
    // start and done; otherwise t * offset + start, with the y and z
    // products rounded to float before the sum (the x product is not). True.
    bool isActiveNow() override;
    // slot 25 (+0x64) MA 0x001452f0 MASubObjRespondTranslate::Activate: the
    // sub-modifier's; the start time is now, the start position the bound
    // node's, not done.
    void activateRespond() override;
    // slot 26 (+0x68) MA 0x00145330 MASubObjRespondTranslate::Deactivate: the
    // sub-modifier's, done, and the node moved to offset + start.
    void deactivateRespond() override;
    // slot 27 (+0x6c) MA 0x00144ef0 MASubObjRespondTranslate::IsDone: not
    // activated, or done.
    bool isDone() override;

    // +0x20 slot 0: MA 0x00145490 MASubObjRespondTranslate::SaveProperties
    // (TranslateOffset vec3; TranslateTime, TranslateDelay uint32), then the
    // parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001457d0 MASubObjRespondTranslate::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    const Vec3& offset() const { return m_offset; }
    std::uint32_t translateTime() const { return m_translateTime; }
    std::uint32_t beginTime() const { return m_beginTime; }
    std::uint32_t translateDelay() const { return m_translateDelay; }
    const Vec3& startPosition() const { return m_startPosition; }
    bool done() const { return m_done; }

protected:
    // The start time and position from the bound node (Reset and Activate).
    void captureStart();

    Vec3 m_offset{};                    // +0xe0
    std::uint32_t m_translateTime = 1;  // +0xec (ms, key TranslateTime)
    std::uint32_t m_beginTime = 0;      // +0xf0
    std::uint32_t m_translateDelay = 0; // +0xf4 (ms, key TranslateDelay)
    Vec3 m_startPosition{};             // +0xf8
    bool m_done = false;                // +0x104
};

} // namespace ma::game
