// Unit G34's pending stubs (game/gui/G34Pending.h). Field reads cite the
// constructor of the class that owns the field; vtable calls say which slot
// and cite one class's implementation of it.
#include "game/gui/G34Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG34 {

// --- G01 ------------------------------------------------------------------------------------

engine::Sprite2DMgr* SpriteBatch_Get() {
    MA_PENDING(0x000111d0, "SpriteBatch::Get");
    return nullptr;
}

// --- E06: the 2D layer --------------------------------------------------------------------

void Sprite2D_DrawRect(engine::Sprite2DMgr* /*sprites*/, const engine::GoGuiRect& /*rect*/,
                       const Rgba8& /*colour*/, engine::mgMaterialBase* /*material*/) {
    MA_PENDING(0x00047a20, "Sprite2DMgr::DrawRect");
}

void Sprite2D_DrawFrame(engine::Sprite2DMgr* /*sprites*/, const engine::GoGuiRect& /*rect*/,
                        const Rgba8& /*colour*/) {
    MA_PENDING(0x00048780, "Sprite2DMgr frame (one pixel)");
}

void Sprite2D_DrawThickFrame(engine::Sprite2DMgr* /*sprites*/, const engine::GoGuiRect& /*rect*/,
                             const Rgba8& /*colour*/, std::int32_t /*thickness*/) {
    MA_PENDING(0x000480a0, "Sprite2DMgr frame (thick)");
}

void Sprite2D_DrawTexture(engine::Sprite2DMgr* /*sprites*/, engine::mgTexture* /*texture*/,
                          const engine::GoGuiRect& /*source*/, const engine::GoGuiRect& /*dest*/,
                          const Rgba8& /*colour*/, std::int32_t /*blending*/) {
    MA_PENDING(0x00048d00, "Sprite2DMgr texture");
}

void Sprite2D_DrawMaterial(engine::Sprite2DMgr* /*sprites*/, engine::mgMaterialBase* /*material*/,
                           float /*u0*/, float /*v0*/, float /*u1*/, float /*v1*/,
                           const engine::GoGuiRect& /*dest*/, const Rgba8& /*colour*/) {
    MA_PENDING(0x00048c40, "Sprite2DMgr::DrawImage");
}

// --- E06: movies ----------------------------------------------------------------------------

void MovieManager_Get() {
    MA_PENDING(0x00206640, "MovieManager::Get");
}

bool MovieDesc_Load(const std::string& /*path*/, engine::MovieBase** out) {
    MA_PENDING(0x002066b0, "MovieDesc::Load");
    (void)out;
    return false;
}

void Movie_Delete(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x00207a50, "movie slot 0 (deleting destructor)");
}

void Movie_Unload(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x00207830, "movie slot 2 (+0x08, Unload)");
}

void Movie_Pause(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x00206b50, "movie slot 4 (+0x10, Pause)");
}

void Movie_GotoFrame(engine::MovieBase* /*movie*/, std::int32_t /*f*/) {
    MA_PENDING(0x00206bd0, "movie slot 7 (+0x1c, GotoFrame)");
}

std::int32_t Movie_CurrentFrame(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x00206830, "movie slot 8 (+0x20, GetCurrentFrame)");
    return 0;
}

bool Movie_IsPaused(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x00206840, "movie slot 9 (+0x24, IsPaused)");
    return false;
}

bool Movie_IsPlaying(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x00206870, "movie slot 11 (+0x2c, IsPlaying)");
    return false;
}

void Movie_SetRect(engine::MovieBase* /*movie*/, std::int32_t /*x*/, std::int32_t /*y*/, std::int32_t /*w*/,
                   std::int32_t /*h*/) {
    MA_PENDING(0x00206c10, "movie slot 12 (+0x30, SetRect)");
}

void Movie_SetColor(engine::MovieBase* /*movie*/, const Rgba8& /*rgba*/) {
    MA_PENDING(0x00206af0, "movie slot 14 (+0x38, SetColor)");
}

std::int32_t Movie_FrameCount(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x002068a0, "movie slot 17 (+0x44, frame count)");
    return 0;
}

X87 Movie_Duration(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x002068b0, "movie slot 18 (+0x48, duration)");
    return 0.0;
}

void Movie_Update(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x00206d90, "movie slot 20 (+0x50, Update)");
}

void Movie_SetBlending(engine::MovieBase* /*movie*/, std::int32_t /*mode*/) {
    MA_PENDING(0x0021b0c0, "movie slot 21 (+0x54, the blending)");
}

void Movie_Draw(engine::MovieBase* /*movie*/) {
    MA_PENDING(0x00206cd0, "movie slot 22 (+0x58, Draw)");
}

// --- E06: fonts, text and the text writer -----------------------------------------------------

bool FontManager_LoadFont(engine::FontManager* /*fonts*/, const std::string& /*path*/, engine::mgFont** out,
                          std::int32_t /*flags*/) {
    MA_PENDING(0x0021cb90, "FontManager::LoadFont");
    (void)out;
    return false;
}

void Font_Release(engine::mgFont* /*font*/) {
    MA_PENDING(0x0021cb90, "FontManager::LoadFont (the font's slot 3, +0xc)");
}

std::u16string TextManager_GetString(engine::TextManager* /*text*/, std::uint32_t /*id*/) {
    MA_PENDING(0x0021c700, "TextManager::GetString");
    return {};
}

std::u16string Text_Widen(std::string_view text) {
    MA_PENDING(0x0007ae00, "text widening (the buffer 0x380850)");
    // The neutral value is the unchanged text: each char sign-extended (the
    // original's `(short)*p`), at most 0x1000 characters, to the first NUL.
    std::u16string out;
    for (std::size_t i = 0; i < text.size() && i < 0x1000 && text[i] != '\0'; ++i)
        out.push_back(static_cast<char16_t>(static_cast<std::int16_t>(static_cast<signed char>(text[i]))));
    return out;
}

engine::TextWriter* TextWriter_Create() {
    MA_PENDING(0x0007b4d0, "TextWriter::TextWriter");
    return nullptr;
}

void TextWriter_Destroy(engine::TextWriter* /*writer*/) {
    MA_PENDING(0x0007b380, "TextWriter::~TextWriter");
}

void TextWriter_SetFont(engine::TextWriter* /*writer*/, engine::mgFont* /*font*/) {
    MA_PENDING(0x0007b540, "TextWriter::SetFont");
}

void TextWriter_SetHorizontalJustification(engine::TextWriter* /*writer*/, std::int32_t /*j*/) {
    MA_PENDING(0x0007b4b0, "TextWriter horizontal justification");
}

void TextWriter_SetVerticalJustification(engine::TextWriter* /*writer*/, std::int32_t /*j*/) {
    MA_PENDING(0x00207df0, "TextWriter vertical justification");
}

void TextWriter_SetShadow(engine::TextWriter* /*writer*/, std::uint8_t /*on*/) {
    MA_PENDING(0x0007b490, "TextWriter shadow");
}

void TextWriter_Set7b420(engine::TextWriter* /*writer*/, const float (& /*values*/)[4]) {
    MA_PENDING(0x0007b420, "TextWriter 0x7b420");
}

void TextWriter_Set7b450(engine::TextWriter* /*writer*/, std::int32_t /*a*/, std::int32_t /*b*/) {
    MA_PENDING(0x0007b450, "TextWriter 0x7b450");
}

void TextWriter_SetBlending(engine::TextWriter* /*writer*/, std::int32_t /*mode*/) {
    MA_PENDING(0x0007b3d0, "TextWriter blending (+0x30)");
}

void TextWriter_SetColor(engine::TextWriter* /*writer*/, const ColorF& /*colour*/) {
    MA_PENDING(0x0007b3f0, "TextWriter::SetColor");
}

void TextWriter_SetAlpha(engine::TextWriter* /*writer*/, float /*alpha*/) {
    MA_PENDING(0x0007b3b0, "TextWriter alpha (+0x34)");
}

void Font_DrawString(const engine::GoGuiRect& /*rect*/, const engine::GoGuiRect& /*clip*/,
                     engine::TextWriter* /*writer*/, std::u16string_view /*text*/) {
    MA_PENDING(0x0007ae90, "mgFont::DrawString");
}

// --- E05 ----------------------------------------------------------------------------------------

void MaterialRenderState_Construct(engine::MaterialRenderState& /*state*/) {
    MA_PENDING(0x0003d530, "MaterialRenderState::MaterialRenderState");
}

void MaterialRenderState_Reset(engine::MaterialRenderState& /*state*/) {
    MA_PENDING(0x0003d550, "MaterialRenderState reset");
}

// --- G30 ----------------------------------------------------------------------------------------

ChatterBox* ChatterBox_Get() {
    MA_PENDING(0x000d2220, "ChatterBox::Get");
    return nullptr;
}

EventInstance* ChatterBox_PlayEvent(ChatterBox* /*box*/, const std::string& /*name*/, std::int32_t /*a*/,
                                    std::int32_t /*b*/) {
    MA_PENDING(0x000d2060, "ChatterBox::PlayEvent");
    return nullptr;
}

void ChatterBox_StopEvent(ChatterBox* /*box*/, EventInstance* /*instance*/) {
    MA_PENDING(0x000d1290, "ChatterBox::StopEvent");
}

// --- G03 ----------------------------------------------------------------------------------------

MoeEntity* PlayerList_GetLocal(std::uint32_t /*index*/) {
    MA_PENDING(0x000d2e70, "PlayerList::GetLocal");
    return nullptr;
}

std::int32_t PlayerList_CountLocal() {
    MA_PENDING(0x000d2ec0, "PlayerList::CountLocal");
    return 0;
}

MoeEntity* MAPlayer_GetVehicle(MoeEntity* /*player*/) {
    MA_PENDING(0x000d2880, "MAPlayer::GetVehicle");
    return nullptr;
}

std::int32_t MAPlayer_PowerupIcon(MoeEntity* /*player*/, std::int32_t /*slot*/) {
    MA_PENDING(0x000d2560, "MAPlayer powerup icon (+0x19c)");
    return -1;
}

X87 MAPlayer_PowerupTimeLeft(MoeEntity* /*player*/, std::int32_t /*slot*/, float /*fadeTime*/) {
    MA_PENDING(0x000d2fe0, "MAPlayer powerup time left");
    return 0.0;
}

bool LocalPlayer_IsConnected(std::int32_t /*index*/) {
    MA_PENDING(0x000d3460, "local player input connected (MAInput +0x9d)");
    return true;
}

void LocalPlayer_SetConnected(std::int32_t /*index*/, bool /*connected*/) {
    MA_PENDING(0x000d34a0, "local player input set connected (MAInput +0x9d)");
}

std::uint32_t LocalPlayer_Device(std::int32_t /*index*/) {
    MA_PENDING(0x000d34e0, "local player input device (MAInput +0x98)");
    return 0;
}

bool GameOptions_IsMultiplayer() {
    MA_PENDING(0x000e5620, "GameOptions::Get (+0x84)");
    return false;
}

bool GameOptions_InGame() {
    MA_PENDING(0x000e5620, "GameOptions::Get (+0x124)");
    return false;
}

// --- G41 ----------------------------------------------------------------------------------------

std::uint32_t ActivePortMask() {
    MA_PENDING(0x001a9ff0, "the active port mask 0x34e19c");
    return 0;
}

// --- G21 ----------------------------------------------------------------------------------------

engine::mgTexture* PowerupIcons_Texture(std::int32_t /*index*/) {
    MA_PENDING(0x000cf000, "powerup HUD icon texture");
    return nullptr;
}

// --- G05 / G07 / G08 ------------------------------------------------------------------------------

MechArmor* MAMech_Armor(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the armour)");
    return nullptr;
}

float MAMech_Float50c(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x50c (the jump jets' charge)");
    return 0.0f;
}

float MAMech_Float514(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x514 (the jump jets' capacity)");
    return 0.0f;
}

float MAMech_Float590(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x590 (heat)");
    return 0.0f;
}

float MAMech_Float598(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x598 (heat)");
    return 0.0f;
}

std::int32_t MechArmor_GetMaxHP(MechArmor* /*armor*/, std::int32_t /*location*/) {
    MA_PENDING(0x00104e70, "MechArmor::GetMaxHP");
    return 0;
}

std::int32_t MechArmor_GetCurHP(MechArmor* /*armor*/, std::int32_t /*location*/) {
    MA_PENDING(0x00104eb0, "MechArmor::GetCurHP");
    return 0;
}

std::int32_t MAWeaponLoadout_CurrentAmmo(MoeEntity* /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5c90, "MAWeaponLoadout current ammunition");
    return 0;
}

std::int32_t MAWeaponLoadout_MaxAmmo(MoeEntity* /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5d30, "MAWeaponLoadout maximum ammunition");
    return 0;
}

} // namespace ma::game::pendingG34
