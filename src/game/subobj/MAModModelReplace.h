#pragma once

// MAModModelReplace (MoeClassInfo 0x0034d354, 0xa0 bytes, vtables 0x0030cae0
// with 25 slots, 0x0030cad8 at +0x20, 0x0030cad0 at +0x24;
// local/re/maps/subobj.md 1): a modifier naming a replacement model
// (ModelReplaceName). It has no runtime consumer: two instances sit in the
// level .wdf files and only its CopyFrom looks at it; it is editor data.

#include "engine/moe/MoeEntityModifier.h"

#include <memory>
#include <string>

namespace ma::game {

class MAModModelReplace : public engine::MoeEntityModifier {
public:
    // MA 0x001657b0 MAModModelReplace::MAModModelReplace: MoeEntityModifier's
    // and an empty name.
    MAModModelReplace();
    // MA 0x00165880 MAModModelReplace::Create (0xa0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00165930 (scalar deleting), MA 0x00165810 (the destructor)
    ~MAModModelReplace() override;
    // slot 2 (+0x08) MA 0x00165950 MAModModelReplace::ResolveTemplate:
    // MoeEntity's answer (MA 0x00070e90), then the name must not be empty
    // ("Model replacement does not specify a model").
    bool validate(void* context, std::string& error) override;
    // slot 3: MA 0x0012db10 (true); slot 4: MA 0x0006d690 (the class name);
    // slot 7: MA 0x00104630 (nothing); slots 9, 10: MA 0x00214170, 0x00124670
    // (MoeEntityModifier's); +0x24 slot 0: MA 0x00126890 (the message's type
    // read): all as inherited.
    // slot 14 (+0x38) MA 0x00165ad0 (unnamed): the name unless keepIdentity,
    // then MoeEntityModifier's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00165700 MAModModelReplace::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00165a10 (named MAModModelReplace::GetDescription):
    // "Model Replacement: " and the name, in a static string.
    const char* targetLabel() const override;
    // slot 23 (+0x5c): MA 0x00011690, always active.
    bool isActiveNow() override;
    // slot 24 (+0x60): MA 0x00011690 (true, as MoeEntityModifier's).

    // +0x20 slot 0: MA 0x00165b30 MAModModelReplace::SaveProperties
    // (ModelReplaceName), then MoeEntityModifier's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00165be0 MAModModelReplace::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    const std::string& modelName() const { return m_modelName; }
    void setModelName(const std::string& name) { m_modelName = name; }

protected:
    std::string m_modelName; // +0x94
};

} // namespace ma::game
