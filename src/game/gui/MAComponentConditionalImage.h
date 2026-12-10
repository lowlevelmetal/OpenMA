#pragma once

// MAComponentConditionalImage (RuntimeClass, parent MAComponentImage; vtable
// 0x2f4ee8, 22 slots, 0xd0 bytes, descriptor 0x34b938; frontend map 8.2:
// "Image Conditionally Displayed"): an image with a player and a "zoomed
// only" switch. Nothing in the retail code reads them: its Render is the
// image's (the condition is not implemented), so it draws as an image.
//
// Not a function: MA 0x000a671e (two NOP bytes of the alignment between
// GetTypeName and GetHelpText that the analysis seeded as a function).

#include "game/gui/MAComponentImage.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAComponentConditionalImage : public MAComponentImage {
public:
    // MA 0x000a67d0 MAComponentConditionalImage::ctor: MAComponentImage's;
    // player 0, +0xc8 0, zoomed only; DBNode flags |= 0x11 (again).
    MAComponentConditionalImage();
    // MA 0x000a66f0 MAComponentConditionalImage::dtor, MA 0x000a6810 (deleting).
    ~MAComponentConditionalImage() override;

    // MA 0x000a6840 MAComponentConditionalImage::Create (0xd0 bytes; the
    // constructor inlined).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384210).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000a66e0 MAComponentConditionalImage::GetRuntimeClass (descriptor 0x34b938)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000a6b50 MAComponentConditionalImage::LoadProperties:
    // "PlayerID" (uint32), "ZoomOnlyDisplay" (int32, non-zero on), then
    // MAComponentImage's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000a6960 MAComponentConditionalImage::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slots 6, 7: MAComponentImage's (MA 0x0008efa0, MA 0x0008ed70).
    // slot 8 (+0x20) MA 0x000a6710 MAComponentConditionalImage::GetTypeName.
    const char* typeDescription() const override { return "Image Conditionally Displayed"; }
    // slot 13 (+0x34) MA 0x000a6830 MAComponentConditionalImage::Render:
    // MAComponentImage's, its answer as a bool.
    bool render() override;
    // slot 15 (+0x3c) MA 0x000a6720 MAComponentConditionalImage::GetHelpText.
    const char* helpText() const override {
        return "Displays an image just as a standard image component but only when certain conditions are "
               "satisfied.";
    }

    std::uint32_t playerId() const { return m_playerId; }
    bool zoomOnly() const { return m_zoomOnly; }

private:
    std::uint32_t m_playerId = 0;  // +0xc4 "PlayerID"
    std::uint32_t m_unknownC8 = 0; // +0xc8, set 0 by the constructor; nothing reads it
    bool m_zoomOnly = true;        // +0xcc "ZoomOnlyDisplay"
};

} // namespace ma::game
