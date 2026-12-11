#pragma once

// MAComponentHealth (RuntimeClass, parent MAComponent; vtable 0x2f1528, 22
// slots, 0xb8 bytes, descriptor 0x34aedc; frontend map 8.2: "HUD: Indicator
// Bar"): a bar filling the viewport (from the left, or from the bottom when
// vertical) in proportion to one value of a local player's vehicle: its
// health, the jump jets' charge, the heat, a weapon type's ammunition, or a
// value the game sets ("Custom (Programmed)"); optionally framed.
//
// The colours are serialised as uint32 values (not Variant colours) with
// byte 0 in bits 16-23, byte 1 in bits 8-15 and byte 2 in bits 0-7; the
// alpha byte is FillAlpha, written into both colours before drawing.
//
// Frame rate (PLAN 4.11): Render reads the game's state (the player's
// vehicle and its values) and changes only what it draws; it runs in drawn
// frames, reading the last game frame's state.
//
// Not a function: MA 0x0008b6ad (three NOP bytes of the alignment after
// GetTypeName that the analysis seeded as a function).

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class MAComponentHealth : public MAComponent {
public:
    // The "Indicator" choices (objects map Appendix B).
    enum Indicator : std::int32_t {
        kOverallHealth = 0,
        kJumpJets = 1,
        kHeat = 2,
        kAmmoPrimary = 3, // 3-6: weapon types 0-3
        kAmmoSecondary = 4,
        kAmmoTactical = 5,
        kAmmoDefensive = 6,
        kCustom = 7,
    };

    // MA 0x0008b850 MAComponentHealth::ctor: MAComponent's; player 0, no
    // vehicle, fill alpha 0x80, fill colour 0x00 0x40 0x80 0xff, border
    // colour 0xff 0xff 0xff 0xff, overall health, horizontal, no border,
    // custom value 0 of 0; DBNode flags |= 0x11.
    MAComponentHealth();
    // MA 0x0008b670 MAComponentHealth::dtor, MA 0x0008b8e0 (deleting).
    ~MAComponentHealth() override;

    // MA 0x0008b9c0 MAComponentHealth::Create (0xb8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00383a78).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise.
    static MAComponentHealth* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x0008b660 MAComponentHealth::GetRuntimeClass (descriptor 0x34aedc)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x0008c400 MAComponentHealth::LoadProperties:
    // "PlayerID", "FillColor", "Indicator", "IndicatorVertical",
    // "FillAlpha" (uint8), "DrawBorder", "BorderColor"; then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x0008be40 MAComponentHealth::WriteAttributes: the
    // same keys in another order ("FillAlpha" first).
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 8 (+0x20) MA 0x0008b6a0 MAComponentHealth::GetTypeName.
    const char* typeDescription() const override { return "HUD: Indicator Bar"; }
    // slot 13 (+0x34) MA 0x0008bbf0 MAComponentHealth::Render (drawn
    // frames): the bar's length (the viewport's width, or height when
    // vertical) scaled by fill(), the bar drawn in the fill colour, then
    // with a border the viewport outlined two pixels wide in the border
    // colour.
    bool render() override;
    // slot 14 (+0x38) MA 0x0008b690 MAComponentHealth::Update: GoGuiComponent's
    // Update, as a bool (the body the MA classes share).
    bool update() override { return GoGuiComponent::update(); }
    // slot 15 (+0x3c) MA 0x0008b6b0 MAComponentHealth::GetHelpText.
    const char* helpText() const override;

    // MA 0x0008ba20: `length` scaled by the indicator's value. In a game
    // with the local player `PlayerID`, the vehicle is that player's (kept
    // until then). With a vehicle, or for the custom value: health, the
    // current over the maximum hit points (a MAMech's armour location 0, any
    // other vehicle's +0x88 over +0x84); jump jets (a MAMech), ftol(charge /
    // capacity * length) unless the capacity is 0; heat (a MAMech),
    // ftol(length / a * min(a, b)) of its values +0x590 (a) and +0x598 (b)
    // unless a is 0; the custom value over its maximum, unsigned; the
    // weapons, fillAmmo. Integer products wrap at 32 bits; a zero maximum
    // leaves the length as it is.
    void fill(std::int32_t* length);
    // MA 0x0008b900: for the weapon indicators (3-6) of a MACorporal with a
    // weapon loadout: the length times the loadout's current over its
    // maximum ammunition of that weapon type, unless the maximum is 0.
    void fillAmmo(std::int32_t* length) const;

    // The custom value (+0xb4) and its maximum (+0xb0) the game sets for
    // "Custom (Programmed)".
    void setCustom(std::int32_t value, std::uint32_t maximum) {
        m_customValue = value;
        m_customMax = maximum;
    }
    // Each written alone (the title's loading bar, unit G32).
    void setCustomMax(std::uint32_t maximum) { m_customMax = maximum; }
    void setCustomValue(std::int32_t value) { m_customValue = value; }

    std::uint32_t playerId() const { return m_playerId; }
    engine::MoeEntity* vehicle() const { return m_vehicle; }
    std::uint8_t fillAlpha() const { return m_fillAlpha; }
    const Rgba8& fillColour() const { return m_fillColour; }
    const Rgba8& borderColour() const { return m_borderColour; }
    std::int32_t indicator() const { return m_indicator; }
    bool vertical() const { return m_vertical; }
    bool drawBorder() const { return m_drawBorder; }

    // The uint32 a colour is serialised as, and back (byte 3 untouched).
    static std::uint32_t colourToUInt(const Rgba8& c);
    static void colourFromUInt(Rgba8& c, std::uint32_t v);

private:
    std::uint32_t m_playerId = 0;                    // +0x94 "PlayerID"
    engine::MoeEntity* m_vehicle = nullptr;          // +0x98
    std::uint8_t m_fillAlpha = 0x80;                 // +0x9c "FillAlpha"
    Rgba8 m_fillColour = {0x00, 0x40, 0x80, 0xff};   // +0x9d "FillColor"
    Rgba8 m_borderColour = {0xff, 0xff, 0xff, 0xff}; // +0xa1 "BorderColor"
    std::int32_t m_indicator = kOverallHealth;       // +0xa8 "Indicator"
    bool m_vertical = false;                         // +0xac "IndicatorVertical"
    bool m_drawBorder = false;                       // +0xad "DrawBorder"
    std::uint32_t m_customMax = 0;                   // +0xb0
    std::int32_t m_customValue = 0;                  // +0xb4
};

} // namespace ma::game
