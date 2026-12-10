#pragma once

// Unit G34's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its target,
// logs "pending: <address> <name>" once (core/Pending.h) and returns a neutral
// value its caller copes with. The unit that ports a target replaces the
// stub's callers with the real call and deletes the stub; search for
// "MA_PENDING(0x<address>".
//
// Calls through another unit's vtables cite the implementation of the slot in
// one class (the movies: BinkMovie's, vtable 0x31adc8); reads of another
// unit's fields cite the constructor or getter of the class that owns them.
//
// What the neutral values leave working: the components load, initialise,
// update and walk their forms; without the 2D layer, the text writer and the
// movies (unit E06) nothing is drawn and no movie is made; without the player
// list (G03) no player is found, so the HUD bars and the powerup icon read
// nothing; the typing sound (G30) never plays.

#include "core/X87.h"
#include "game/gui/ComponentColor.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace ma::engine {
class MoeEntity;
class mgMaterialBase;
class mgTexture;
struct MaterialRenderState;
struct GoGuiRect;
class Sprite2DMgr; // unit E06: the 2D layer (four layers, 640 x 480)
class TextWriter;  // unit E06: a text writer (0x40 bytes, constructor MA 0x0007b4d0)
class mgFont;      // unit E06 (vtable 0x2ef5ec)
class FontManager; // unit E06 (World +0x30)
class TextManager; // unit E06 (World +0x50)
// Unit E06's abstract movie (vtable 0x31ad00, 23 slots): BinkMovie (vtable
// 0x31adc8) and SpriteMovie (vtable 0x31aec8), made by MovieDesc::Load from a
// .mgv descriptor (gameobj map 13).
class MovieBase;
} // namespace ma::engine

namespace ma::game {

class ChatterBox;    // G30 (0x68 bytes, the singleton 0x387c78)
class EventInstance; // G30: a playing sound event (vtable 0x311088)
class MechArmor;     // G07

namespace pendingG34 {

using engine::MoeEntity;

// --- G01: the sprite batch ------------------------------------------------------------
// MA 0x000111d0 SpriteBatch::Get: the 2D layer the components draw with.
engine::Sprite2DMgr* SpriteBatch_Get();

// --- E06: the 2D layer ------------------------------------------------------------------
// MA 0x00047a20 Sprite2DMgr::DrawRect(rect, colour, material): a filled
// rectangle; a null material draws it plain.
void Sprite2D_DrawRect(engine::Sprite2DMgr* sprites, const engine::GoGuiRect& rect, const Rgba8& colour,
                       engine::mgMaterialBase* material);
// MA 0x00048780 (unnamed): a rectangle's outline, one pixel wide.
void Sprite2D_DrawFrame(engine::Sprite2DMgr* sprites, const engine::GoGuiRect& rect, const Rgba8& colour);
// MA 0x000480a0 (unnamed): a rectangle's outline `thickness` pixels wide.
void Sprite2D_DrawThickFrame(engine::Sprite2DMgr* sprites, const engine::GoGuiRect& rect, const Rgba8& colour,
                             std::int32_t thickness);
// MA 0x00048d00 (unnamed): the `source` part of a texture into `dest`.
void Sprite2D_DrawTexture(engine::Sprite2DMgr* sprites, engine::mgTexture* texture,
                          const engine::GoGuiRect& source, const engine::GoGuiRect& dest, const Rgba8& colour,
                          std::int32_t blending);
// MA 0x00048c40 Sprite2DMgr::DrawImage: a material's texture coordinates
// (u0, v0)-(u1, v1) into `dest`.
void Sprite2D_DrawMaterial(engine::Sprite2DMgr* sprites, engine::mgMaterialBase* material, float u0, float v0,
                           float u1, float v1, const engine::GoGuiRect& dest, const Rgba8& colour);

// --- E06: movies (gameobj map 13) ---------------------------------------------------------
// MA 0x00206640 MovieManager::Get(soundMgr), called with none.
void MovieManager_Get();
// MA 0x002066b0 MovieDesc::Load(path, &movie): the descriptor's movie or
// sprite, loaded. Neutral: false, none.
bool MovieDesc_Load(const std::string& path, engine::MovieBase** out);
// The movie's slots.
void Movie_Delete(engine::MovieBase* movie);                    // slot 0 (deleting destructor)
void Movie_Unload(engine::MovieBase* movie);                    // slot 2 (+0x08)
void Movie_Pause(engine::MovieBase* movie);                     // slot 4 (+0x10)
void Movie_GotoFrame(engine::MovieBase* movie, std::int32_t f); // slot 7 (+0x1c)
std::int32_t Movie_CurrentFrame(engine::MovieBase* movie);      // slot 8 (+0x20)
bool Movie_IsPaused(engine::MovieBase* movie);                  // slot 9 (+0x24)
bool Movie_IsPlaying(engine::MovieBase* movie);                 // slot 11 (+0x2c)
void Movie_SetRect(engine::MovieBase* movie, std::int32_t x, std::int32_t y, std::int32_t w,
                   std::int32_t h);                                  // slot 12 (+0x30)
void Movie_SetColor(engine::MovieBase* movie, const Rgba8& rgba);    // slot 14 (+0x38)
std::int32_t Movie_FrameCount(engine::MovieBase* movie);             // slot 17 (+0x44)
X87 Movie_Duration(engine::MovieBase* movie);                        // slot 18 (+0x48), seconds
void Movie_Update(engine::MovieBase* movie);                         // slot 20 (+0x50)
void Movie_SetBlending(engine::MovieBase* movie, std::int32_t mode); // slot 21 (+0x54)
void Movie_Draw(engine::MovieBase* movie);                           // slot 22 (+0x58)

// --- E06: fonts, text and the text writer -------------------------------------------------
// MA 0x0021cb90 FontManager::LoadFont(path, &font, flags). Neutral: false.
bool FontManager_LoadFont(engine::FontManager* fonts, const std::string& path, engine::mgFont** out,
                          std::int32_t flags);
// The font's slot 3 (+0x0c): its release.
void Font_Release(engine::mgFont* font);
// MA 0x0021c700 TextManager::GetString(id). Neutral: an empty text (the
// original answers L"NULL" for an unknown id).
std::u16string TextManager_GetString(engine::TextManager* text, std::uint32_t id);
// MA 0x0007ae00 (unnamed): a narrow text widened character by character (each
// char sign-extended) into the static buffer 0x380850, at most 0x1000
// characters. The stub widens the same way.
std::u16string Text_Widen(std::string_view text);
// MA 0x0007b4d0 (the constructor, 0x40 bytes) and MA 0x0007b380 (the
// destructor). Neutral: none.
engine::TextWriter* TextWriter_Create();
void TextWriter_Destroy(engine::TextWriter* writer);
void TextWriter_SetFont(engine::TextWriter* writer, engine::mgFont* font);              // MA 0x0007b540
void TextWriter_SetHorizontalJustification(engine::TextWriter* writer, std::int32_t j); // MA 0x0007b4b0
void TextWriter_SetVerticalJustification(engine::TextWriter* writer, std::int32_t j);   // MA 0x00207df0
void TextWriter_SetShadow(engine::TextWriter* writer, std::uint8_t on);                 // MA 0x0007b490
void TextWriter_Set7b420(engine::TextWriter* writer, const float (&values)[4]);         // MA 0x0007b420
void TextWriter_Set7b450(engine::TextWriter* writer, std::int32_t a, std::int32_t b);   // MA 0x0007b450
void TextWriter_SetBlending(engine::TextWriter* writer, std::int32_t mode); // MA 0x0007b3d0 (+0x30)
void TextWriter_SetColor(engine::TextWriter* writer, const ColorF& colour); // MA 0x0007b3f0 (+0x04)
void TextWriter_SetAlpha(engine::TextWriter* writer, float alpha);          // MA 0x0007b3b0 (+0x34)
// MA 0x0007ae90 mgFont::DrawString(rect, clip, writer, text).
void Font_DrawString(const engine::GoGuiRect& rect, const engine::GoGuiRect& clip, engine::TextWriter* writer,
                     std::u16string_view text);

// --- E05: the render state ------------------------------------------------------------------
// MA 0x0003d530 MaterialRenderState::MaterialRenderState and MA 0x0003d550
// (its reset after the constructor). Neutral: the state left as it is.
void MaterialRenderState_Construct(engine::MaterialRenderState& state);
void MaterialRenderState_Reset(engine::MaterialRenderState& state);

// --- G30: ChatterBox ----------------------------------------------------------------------------
// MA 0x000d2220 ChatterBox::Get, MA 0x000d2060 ChatterBox::PlayEvent(name, 0,
// 0) (the playing instance; neutral: none) and MA 0x000d1290
// ChatterBox::StopEvent(instance).
ChatterBox* ChatterBox_Get();
EventInstance* ChatterBox_PlayEvent(ChatterBox* box, const std::string& name, std::int32_t a, std::int32_t b);
void ChatterBox_StopEvent(ChatterBox* box, EventInstance* instance);

// --- G03: players, local players' inputs, game options ------------------------------------------
// MA 0x000d2e70 PlayerList::GetLocal(index): the index-th local human
// player (neutral: none); MA 0x000d2ec0 PlayerList::CountLocal (neutral: 0).
MoeEntity* PlayerList_GetLocal(std::uint32_t index);
std::int32_t PlayerList_CountLocal();
// MA 0x000d2880 MAPlayer::GetVehicle.
MoeEntity* MAPlayer_GetVehicle(MoeEntity* player);
// MA 0x000d2560 (unnamed): the player's powerup icon index of slot `slot`
// (+0x19c + slot * 0xc). Neutral: -1 (the component's "no icon").
std::int32_t MAPlayer_PowerupIcon(MoeEntity* player, std::int32_t slot);
// MA 0x000d2fe0 (unnamed): the seconds left of the slot's icon, fading over
// `fadeTime` (an x87 return; clears the slot's flag +0x1a4 when done).
// Neutral: 0.
X87 MAPlayer_PowerupTimeLeft(MoeEntity* player, std::int32_t slot, float fadeTime);
// MA 0x000d3460, MA 0x000d34a0, MA 0x000d34e0 (unnamed): the index-th local
// player's MAInput: connected (+0x9d; neutral: true), set connected, and its
// input device (+0x98; neutral: 0).
bool LocalPlayer_IsConnected(std::int32_t index);
void LocalPlayer_SetConnected(std::int32_t index, bool connected);
std::uint32_t LocalPlayer_Device(std::int32_t index);
// MA 0x000e5620 GameOptions::Get: +0x84 (a multiplayer game) and +0x124 (the
// game in progress, non-null). Neutral: false.
bool GameOptions_IsMultiplayer();
bool GameOptions_InGame();

// --- G41: the active ports ------------------------------------------------------------------------
// The bit mask of the active controller ports (0x0034e19c, set by MA
// 0x001a9ff0). Neutral: none.
std::uint32_t ActivePortMask();

// --- G21: the powerups' HUD icons ---------------------------------------------------------------
// MA 0x000cf000 (unnamed): the texture of HUD icon `index` (the table
// 0x387c40), with a reference added (its slot 9). Neutral: none.
engine::mgTexture* PowerupIcons_Texture(std::int32_t index);

// --- G05 / G07 / G08: the vehicle's state for the HUD bars -----------------------------------------
// MAMech fields (MA 0x000f3cd0, the class's constructor): +0x1e4 the armour,
// +0x50c and +0x514 the jump jets' charge and capacity, +0x590 and +0x598
// the heat values the heat bar divides. Neutral: none, 0.
MechArmor* MAMech_Armor(MoeEntity& mech);
float MAMech_Float50c(MoeEntity& mech);
float MAMech_Float514(MoeEntity& mech);
float MAMech_Float590(MoeEntity& mech);
float MAMech_Float598(MoeEntity& mech);
// MA 0x00104e70 MechArmor::GetMaxHP(location), MA 0x00104eb0
// MechArmor::GetCurHP(location). Neutral: 0.
std::int32_t MechArmor_GetMaxHP(MechArmor* armor, std::int32_t location);
std::int32_t MechArmor_GetCurHP(MechArmor* armor, std::int32_t location);
// MA 0x000c5c90, MA 0x000c5d30 (unnamed): the weapon loadout's current and
// maximum ammunition of weapon type `type` (0 primary ... 3 defensive).
// Neutral: 0.
std::int32_t MAWeaponLoadout_CurrentAmmo(MoeEntity* loadout, std::int32_t type);
std::int32_t MAWeaponLoadout_MaxAmmo(MoeEntity* loadout, std::int32_t type);

} // namespace pendingG34
} // namespace ma::game
