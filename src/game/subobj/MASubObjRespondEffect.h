#pragma once

// MASubObjRespondEffect (MoeClassInfo 0x0034cde4, 0xf4 bytes, vtables
// 0x00307ae8, 0x00307ae0 at +0x20, 0x00307ad8 at +0x24, the node listener
// 0x00307ad0 at +0xc4; local/re/maps/subobj.md 2.5): a scripted response
// that plays a .cfx effect on the bound node when its respond state is
// activated (MACorporal::RequestRespondState through the tree's
// ActivateRespond). No shipped .mtb file uses it.

#include "game/subobj/MAModSubObject.h"

#include <memory>
#include <string>

namespace ma::game {

class MASubObjRespondEffect : public MAModSubObject {
public:
    // MA 0x00142d60 MASubObjRespondEffect::MASubObjRespondEffect:
    // MAModSubObject's; no effect, an empty file; respond-capable.
    MASubObjRespondEffect();
    // MA 0x00142e70 MASubObjRespondEffect::Create (0xf4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00142f20 (scalar deleting), MA 0x00142e00 (the
    // destructor); the listener's slot 0 MA 0x00142df0.
    ~MASubObjRespondEffect() override;
    // slot 2 (+0x08) MA 0x00142f40 (unnamed): the parent's answer (MA
    // 0x00170970), then a named effect file must exist (the text of
    // MAModSubObjectEffect's).
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x00142b60 (unnamed): "MASubObjRespondEffect".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00142ba0 (unnamed): the parent's Reset; without an
    // effect, the World's resource cache instantiates the file's (false
    // when it cannot; named after the file); the effect is placed at the
    // origin and becomes a child of the bound node. True.
    bool activate() override;
    // slot 10 (+0x28) MA 0x00142b20 (unnamed): the parent's OnRemove first,
    // then an enabled modifier's effect is destroyed.
    void onRemove() override;
    // slot 11 (+0x2c) MA 0x00149520 MAModSubObject::PrecacheEffect.
    bool preActivate() override;
    // slot 14 (+0x38) MA 0x00143190 (unnamed): the file unless
    // keepIdentity, then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00142b10 MASubObjRespondEffect::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00143070 (unnamed): "<Response> Effect: " and the
    // respond state's name (None, Activate, Deactivate), in a static string.
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00142de0 (unnamed, shared with
    // MASubObjRespondRotate): "Rotates a sub object in response to a game
    // state".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x00142b70 (unnamed): a finished effect is destroyed.
    // True. (No time window.)
    bool isActiveNow() override;
    // slot 25 (+0x64) MA 0x00142ca0 MASubObjRespondEffect::Respond: the
    // sub-modifier's Activate; with a file, a new effect from the World's
    // resource cache, named after it (the old one is not released); the
    // effect is placed at the origin, drifts at (2, 0, 0), becomes a child of
    // the bound node and starts.
    void activateRespond() override;
    // slot 26 (+0x68): MA 0x000117e0, nothing (the activated byte stays).
    void deactivateRespond() override;
    // slot 27: MA 0x00011690 (true, inherited).

    // +0x20 slot 0: MA 0x001431f0 MASubObjRespondEffect::SaveProperties
    // (EffectFile), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001432b0 MASubObjRespondEffect::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    engine::SceneNode* effect() const { return m_effect; }
    const std::string& effectFile() const { return m_effectFile; }
    void setEffectFile(const std::string& file) { m_effectFile = file; }

protected:
    engine::SceneNode* m_effect = nullptr; // +0xe0 (an mgFX::SceneNode)
    std::string m_effectFile;              // +0xe4
};

} // namespace ma::game
