#pragma once

// Calls of unit G02 into original functions that are not ported yet
// (local/re/port/PLAN.md 4.7). Each stub logs once (MA_PENDING) and returns a
// neutral value; the unit that ports the target replaces the stub's callers
// and deletes the stub (search for "MA_PENDING(0x<address>").
//
// G02 is the game's integrator: the World and the Game reach into almost
// every other system. Where the original reads or writes a field of an object
// whose class is not ported yet, the stub is an accessor named after the
// class and the field, and cites the class's constructor (or its singleton
// getter), so that the unit porting the class finds it with the same search.
// Entities are passed as engine::MoeEntity (every MA entity class is one);
// other objects of unported classes are opaque pointers of forward-declared
// classes.

#include "core/Vector.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
class DBNodeDB;
class SceneNode;
class SDS;
class mgD3DRenderer;
class SoundMgr;
class TextManager;
class TextTable;
class FontManager;
class mgFont;
class TextWriter;
class MeshLoader;
class MeshResource;
class MoePhysicsBody;
namespace mgfx {
class Manager;
class ParticleModule;
class StdCtrlModule;
} // namespace mgfx
} // namespace ma::engine

namespace ma::game {

class ChatterBox;
class MusicController;
class LoadingScreen;
class ResourceCache;
class PlayerController;

namespace g02_pending {

using engine::MoeEntity;

// --- E02 mgSound --------------------------------------------------------------
// MA 0x0002f9d0 SoundMgr::SoundMgr (0xb8 bytes); null until E02 lands.
engine::SoundMgr* SoundMgr_Create();
// MA 0x0002f4f0 SoundMgr::Init(0)
bool SoundMgr_Init(engine::SoundMgr* sound);
// MA 0x0002f430 SoundMgr::~SoundMgr (and the delete)
void SoundMgr_Destroy(engine::SoundMgr* sound);
// MA 0x0002e030 SoundMgr::SetDopplerFactor
void SoundMgr_SetDopplerFactor(engine::SoundMgr* sound, float factor);
// MA 0x0002f730 SoundMgr::SetMasterVolume(channel, volume)
void SoundMgr_SetMasterVolume(engine::SoundMgr* sound, int channel, std::uint32_t volume);
// MA 0x0002f920 SoundMgr::LoadWaveBank
void SoundMgr_LoadWaveBank(engine::SoundMgr* sound, std::string_view path);

// --- E03 renderer -------------------------------------------------------------------
// MA 0x00033670 Renderer::GetChecked: the renderer (asserted non-null).
engine::mgD3DRenderer* Renderer_GetChecked();
// MA 0x00033620 Renderer::Get
engine::mgD3DRenderer* Renderer_Get();
// MA 0x00033640 mgRenderer::Destroy, after the renderer's slot 1 (+0x04).
void Renderer_ShutdownAndDestroy();
// The renderer's slots the progress bar and the blob shadows use: Clear
// (+0x54), BeginScene (+0x4c), EndScene (+0x50), Present (+0x58), LoadTexture
// (+0x40) and the blob-shadow batch (+0xbc). MA 0x000354f0 Renderer::Init is
// the renderer's first slot; they are cited by it.
void Renderer_Clear(engine::mgD3DRenderer* renderer, std::uint32_t flags, std::uint32_t color, float z,
                    std::uint32_t stencil);
void Renderer_BeginScene(engine::mgD3DRenderer* renderer);
void Renderer_EndScene(engine::mgD3DRenderer* renderer);
void Renderer_Present(engine::mgD3DRenderer* renderer);
bool Renderer_LoadTexture(engine::mgD3DRenderer* renderer, std::string_view path, void** texture);
// The texture's slot 10 (+0x28): MA 0x0003c500 (mgD3DTexture, E05), its
// Release.
void Texture_Release(void* texture);
struct BlobShadowRecord {
    float u = 0.0f;            // +0x00 world x / terrain width
    float height = 0.0f;       // +0x04 above the ground
    float v = 0.0f;            // +0x08 1 - world z / terrain depth
    std::uint8_t rgba[4] = {}; // +0x0c
    float sizeU = 0.0f;        // +0x10
    float sizeV = 0.0f;        // +0x14
    bool used = false;         // +0x18
};
void Renderer_DrawBlobShadows(engine::mgD3DRenderer* renderer, const BlobShadowRecord* records,
                              std::uint32_t count, void* texture);

// --- E04 meshes ---------------------------------------------------------------------
// The renderer's slot 9 (+0x24, MA 0x00033970, E03), LoadMesh: MA
// 0x00039ce0 (E04) finds or loads the mesh resource by the path's CRC.
bool MeshLoader_Load(engine::mgD3DRenderer* renderer, std::string_view path, engine::MeshResource** out);
// The mesh resource's slot +0x74 (its release; the resource is MA
// 0x00039ce0's).
void MeshResource_Release(engine::MeshResource* mesh);

// --- E06 text, fonts, 2D --------------------------------------------------------------
// MA 0x0021c7d0 (E06, 0xc bytes): the text manager World+0x50.
engine::TextManager* TextManager_Create();
// MA 0x0021ca60 (E06, 0xc bytes): the font manager World+0x30.
engine::FontManager* FontManager_Create();
void FontManager_Destroy(engine::FontManager* fonts);
void TextManager_Destroy(engine::TextManager* text);
// MA 0x0021ca10 (E06) TextManager::SetLanguage, also called on the font
// manager: the language (+0x08) set when it is 1..4; answers whether it was.
bool TextManager_SetLanguage(void* manager, int language);
// MA 0x0021c900 TextManager::LoadTable(path, &table)
bool TextManager_LoadTable(engine::TextManager* text, std::string_view path, engine::TextTable** out);
// The table's slot +0x0c (its release).
void TextTable_Release(engine::TextTable* table);
// MA 0x0021c700 TextManager::GetString(id)
std::u16string TextManager_GetString(engine::TextManager* text, std::uint32_t id);
// MA 0x0021cb90 FontManager::LoadFont(path, &font, flags)
bool FontManager_LoadFont(std::string_view path, engine::mgFont** out, int flags);
// The font's slot +0x0c (its release).
void Font_Release(engine::mgFont* font);
// MA 0x0007b4d0 (E06, 0x40 bytes): a text writer; 0x0007b380 its destructor.
engine::TextWriter* TextWriter_Create();
void TextWriter_Destroy(engine::TextWriter* writer);
// MA 0x0007b540 SetFont, 0x0007b3f0 SetColor (four floats), 0x0007b490,
// 0x0007b420 (four floats), 0x0007b450(a, b).
void TextWriter_SetFont(engine::TextWriter* writer, engine::mgFont* font);
void TextWriter_SetColor(engine::TextWriter* writer, const float (&rgba)[4]);
void TextWriter_Set7b490(engine::TextWriter* writer, int value);
void TextWriter_Set7b420(engine::TextWriter* writer, const float (&values)[4]);
void TextWriter_Set7b450(engine::TextWriter* writer, int a, int b);
// MA 0x0007b5f0: the line height in pixels.
int TextWriter_LineHeight(engine::TextWriter* writer);
// MA 0x0007b2f0 (draw a line) and 0x0007b280 (draw formatted): the text is
// formatted by the caller here.
void TextWriter_Draw(engine::TextWriter* writer, int x, int y, const float (&scale)[4],
                     std::u16string_view text);
// MA 0x000111d0 SpriteBatch::Get (G01) + MA 0x00047a20 Sprite2DMgr::DrawRect
// (E06): a filled rectangle in the 640x480 space.
void Sprite2D_DrawRect(int x, int y, int w, int h, const std::uint8_t (&rgba)[4]);
// MA 0x00048780 (E06): a rectangle outline.
void Sprite2D_DrawFrame(int x, int y, int w, int h, const std::uint8_t (&rgba)[4]);
// MA 0x00048960 Sprite2DMgr::FlushAll
void Sprite2D_FlushAll();
// MA 0x00206640 MovieManager::Get(soundMgr)
void MovieManager_Get(engine::SoundMgr* sound);

// --- vfs: the content cache (files.md: not in the vfs foundation yet) ------------------
// MA 0x00024590 FileManager::SetContentCacheEnabled, MA 0x00025d30
// ContentCache::Clear.
void FileManager_SetContentCacheEnabled(bool on);
void ContentCache_Clear();

// --- E11/E12 mgFX ------------------------------------------------------------------------
// MA 0x0005cab0 mgFX::Manager::Manager (0x410 bytes, heap 0x2f9b10)
engine::mgfx::Manager* FxManager_Create();
// The manager's slot 0 (its deleting destructor).
void FxManager_Destroy(engine::mgfx::Manager* fx);
// MA 0x0020de40 mgFX::ParticleModule::ParticleModule(renderer, sceneMgr)
// (0xea620 bytes, heap "mgFX\ParticleModule")
engine::mgfx::ParticleModule* ParticleModule_Create(engine::mgD3DRenderer* renderer, void* sceneMgr);
// MA 0x0020e1c0 mgFX::StdCtrlModule::StdCtrlModule (8 bytes)
engine::mgfx::StdCtrlModule* StdCtrlModule_Create();
// The modules' slot +0x2c (their deleting destructor).
void FxModule_Destroy(void* module);
// MA 0x0005ca30 mgFX::Manager::RegisterModule(module, kind)
void FxManager_RegisterModule(engine::mgfx::Manager* fx, void* module, int kind);
// MA 0x0005cbe0 mgFX::Manager::Update
void FxManager_Update(engine::mgfx::Manager* fx);
// The byte 0x5253e0 that MA 0x00211940
// mgFX::NodeParticleEmitter::~NodeParticleEmitter tests before releasing its
// particles: Game::UnloadLevel sets it around the level scene's end when the
// World has a particle module.
void ParticleEmitters_SetTeardown(bool on);

// --- E10 scene node types ---------------------------------------------------------------
// The light node's slot 47 (+0xbc, its kind: 2 is the one the blob shadows
// follow) and its byte +0x174 (casts a blob shadow); the camera node's
// projection object (+0x168) and its slot 9 (+0x24, three values: the second
// is the view distance the shadow query uses).
std::int32_t LightNode_Kind(engine::SceneNode* light);
bool LightNode_CastsBlobShadow(engine::SceneNode* node);
void CameraNode_Projection(engine::SceneNode* camera, float* a, float* b, float* c);
// A blob-shadow caster's fields (the light node, +0x178 .. +0x18e): the
// heights between which the spot fades, its near and far sizes and colours.
float BlobCaster_MinHeight(engine::SceneNode* node); // +0x178
float BlobCaster_MaxHeight(engine::SceneNode* node); // +0x17c
struct BlobCasterLook {
    float nearSize = 0.0f;        // +0x180
    float farSize = 0.0f;         // +0x184
    std::uint8_t nearRgb[3] = {}; // +0x188
    std::uint8_t farRgb[3] = {};  // +0x18c
};
BlobCasterLook BlobCaster_Look(engine::SceneNode* node);

// --- E13 terrain ------------------------------------------------------------------------
// MA 0x00061280 Terrain::GetWorldSizeX, 0x000612a0 GetWorldSizeZ, 0x000628a0
// Terrain::GetHeight
X87 Terrain_GetWorldSizeX();
X87 Terrain_GetWorldSizeZ();
X87 Terrain_GetHeight(const Vec3& position);

// --- E16 physics -------------------------------------------------------------------------
// MoePhysicsBody fields (MA 0x00217d90 MoePhysicsBody::MoePhysicsBody):
// +0x04 previous position, +0x30 heading, +0x48 position, +0xd0 a third
// position, +0xfc heading again, +0x261/+0x262 the kinematic bytes the AI
// throttle sets.
Vec3 MoePhysicsBody_Position(engine::MoePhysicsBody* body);
void MoePhysicsBody_SetPreviousPosition(engine::MoePhysicsBody* body, const Vec3& position);
void MoePhysicsBody_SetPositionD0(engine::MoePhysicsBody* body, const Vec3& position);
void MoePhysicsBody_SetHeading30(engine::MoePhysicsBody* body, float heading);
void MoePhysicsBody_SetHeadingFc(engine::MoePhysicsBody* body, float heading);
void MoePhysicsBody_SetKinematic(engine::MoePhysicsBody* body);
// MoeSubObject +0x74 (MA 0x002165d0 MoeSubObject::MoeSubObject): the name of
// the scene node it binds to.
void MoeSubObject_SetSceneNodeName(MoeEntity* subObject, const std::string& name);

// --- G22 sub-object modifiers -----------------------------------------------------------
// MAModSubObject (MA 0x001225f0 MAModSubObject::MAModSubObject): slot 29
// (+0x74), the scene node it acts on; and the scene node a sub-modifier is
// bound to (MoeEntitySubModifier +0xb4, which E15 keeps without an accessor).
engine::SceneNode* MAModSubObject_SceneNode(MoeEntity* modifier);
engine::SceneNode* SubModifier_BoundNode(MoeEntity* modifier);
// MAModSubObjectEffect (MA 0x00120f40): the byte +0xf1 (an effect dropped
// when the environment's effects are off).
bool MAModSubObjectEffect_Byte0f1(MoeEntity* effect);

// --- G01 App ---------------------------------------------------------------------------------
// MA 0x00015ea0 LoadingScreen::LoadingScreen(path, flag) (0x78 bytes)
LoadingScreen* LoadingScreen_Create(std::string_view path, bool flag);
// The loading screen's slot 0 (its deleting destructor).
void LoadingScreen_Destroy(LoadingScreen* screen);

// --- G03 player, options ------------------------------------------------------------------
// GameOptions (MA 0x000e52d0 GameOptions::GameOptions, the singleton 0x387d68
// of MA 0x000e5620 GameOptions::Get).
bool GameOptions_IsMultiplayer();                                          // +0x84
void GameOptions_SetMissionNumber(std::uint32_t number);                   // +0x94
void GameOptions_SetFeObjectiveCount(std::uint32_t count);                 // +0x98
const std::string& GameOptions_MissionPath();                              // +0x18
void GameOptions_SetMissionPath(const std::string& path);                  // +0x18
void GameOptions_SetMissionEndRequest(std::int32_t value);                 // +0x11c (MA 0x00216f80)
MoeEntity* GameOptions_HeaderRoot();                                       // (+0x124)->+0x78
void GameOptions_SetBriefingText(std::uint32_t textId);                    // MA 0x000e50e0
void GameOptions_SetTitleText(std::uint32_t textId);                       // MA 0x000e50f0
void GameOptions_SetMissionImage(const std::string& path);                 // MA 0x000e5640
void GameOptions_SetMapImage(const std::string& path);                     // MA 0x000e5670
void GameOptions_SetBriefingMovie(const std::string& path);                // MA 0x000e56a0
void GameOptions_SetBriefingSound(const std::string& path, int index);     // MA 0x000e56d0
void GameOptions_SetAllowedMechs(const std::vector<std::uint32_t>& mechs); // MA 0x000e99c0
void GameOptions_RefreshHeader();                                          // MA 0x000e5290
MoeEntity* GameOptions_GetSettingsEntity(int index);                       // MA 0x000e54a0
MoeEntity* GameOptions_GetPlayerLoadout(int player);                       // MA 0x000e5800
std::uint32_t GameOptions_GetPlayerMechUid(int player);                    // MA 0x000e57e0
// The profile blocks 0x386260 / 0x3849f0 (+0x95: the extra mechs unlocked)
// and the current difficulty 0x386394.
bool Profile_ExtraMechsUnlocked(int profile);
std::int32_t Profile_CurrentDifficulty();
// PlayerList (MA 0x000d2770 PlayerList::GetPlayer(index, library); the
// table 0x387cf4 of MAPlayer pointers).
MoeEntity* PlayerList_GetPlayer(int index, engine::MoeEntityLibrary* library);
std::vector<MoeEntity*> PlayerList_Players();
// MAPlayer (MA 0x000d3fe0 MAPlayer::MAPlayer)
MoeEntity* MAPlayer_GetVehicle(MoeEntity* player);                       // MA 0x000d2880
int MAPlayer_GetPort(MoeEntity* player);                                 // MA 0x000d2390
void MAPlayer_DestroyCameraController(MoeEntity* player);                // MA 0x000d24e0
int MAPlayer_Index(MoeEntity* player);                                   // +0xa8
std::uint32_t MAPlayer_CameraUid(MoeEntity* player);                     // +0xac
bool MAPlayer_IsLocal(MoeEntity* player);                                // +0xc2
bool MAPlayer_CanBeIt(MoeEntity* player);                                // +0xc3
std::int32_t MAPlayer_Lives(MoeEntity* player);                          // +0xd0
void MAPlayer_SetLives(MoeEntity* player, std::int32_t lives);           // +0xd0
int MAPlayer_TeamSpawnIndex(MoeEntity* player);                          // +0xd4
void MAPlayer_SetDeathPosition(MoeEntity* player, const Vec3& position); // +0xdc
void MAPlayer_SetRespawnTime(MoeEntity* player, float time);             // +0xe8
PlayerController* MAPlayer_Controller(MoeEntity* player);                // +0xf4
std::uint32_t MAPlayer_LoadoutTemplate(MoeEntity* player);               // +0x194
// MechAssaultSettings (MA 0x0016f570 constructor, 0x0016f470 destructor):
// RespawnSpot +0x78, ReloadMsn +0x79; the temporary copy RequestRespawn makes.
struct SettingsCopy {
    bool respawnSpot = true;    // +0x78 (the constructor's default)
    bool reloadMission = false; // +0x79
};
void MechAssaultSettings_CopyFrom(SettingsCopy& settings, MoeEntity* source);
// MA 0x00197720 PlayerController::PlayerController: slot 7 (+0x1c), the HUD
// draw RenderPlayerHUDs calls.
void PlayerController_DrawHud(PlayerController* controller);

// --- G04 gameplay entity base ----------------------------------------------------------------
// MACorporal (MA 0x000eb280 MACorporal::MACorporal) and MAEntity (MA
// 0x00103400 MAEntity::MAEntity).
engine::MoePhysicsBody* MACorporal_GetPhysicsBody(MoeEntity* corporal); // MA 0x000e5e30
Vec3 MACorporal_GetPosition(MoeEntity* corporal);                       // MA 0x000e7700
X87 MACorporal_GetHeading(MoeEntity* corporal);                         // MA 0x000e7760
void MACorporal_SetPosition(MoeEntity* corporal, const Vec3& position); // MA 0x000e76b0
void MACorporal_SetHeading(MoeEntity* corporal, float heading);         // MA 0x000e7790
void MACorporal_LoadMTB(MoeEntity* corporal);                           // MA 0x000e9b20 (0, 0)
void MACorporal_e8570(MoeEntity* mech);                                 // MA 0x000e8570
void MACorporal_SetState(MoeEntity* corporal, int state);               // MA 0x000e96d0
void MACorporal_e5dc0(MoeEntity* corporal);                             // MA 0x000e5dc0
void MACorporal_SetFlag19(MoeEntity* corporal, bool on);                // MA 0x000c6c90 (G08): +0x9c bit 19
std::int32_t MACorporal_Hp(MoeEntity* corporal);                        // +0x88
std::uint32_t MACorporal_Nation(MoeEntity* corporal);                   // +0x90
bool MACorporal_Indestructible(MoeEntity* corporal);                    // +0x94
std::uint32_t MACorporal_Flags(MoeEntity* corporal);                    // +0x9c
void MACorporal_SetFlags(MoeEntity* corporal, std::uint32_t flags);     // +0x9c
engine::SceneNode* MACorporal_SceneNode(MoeEntity* corporal);           // +0xa8
std::uint32_t MACorporal_LoadoutTemplate(MoeEntity* corporal);          // +0xb8
void MACorporal_SetLoadout(MoeEntity* corporal, std::uint32_t templateUid,
                           MoeEntity* loadout);                                  // +0xb8, +0xbc
void MACorporal_SetModifierReference(MoeEntity* corporal, MoeEntity* reference); // +0xc0
float MACorporal_CollisionInterval(MoeEntity* corporal);                         // +0x114
float MACorporal_NextCollision(MoeEntity* corporal);                             // +0x118
void MACorporal_SetNextCollision(MoeEntity* corporal, float time);               // +0x118
std::uint32_t MACorporal_CollisionAlways(MoeEntity* corporal);                   // +0x11c
// MAEntity +0x74 and +0x78 (the blob-shadow kinds BlobShadow::Init reads).
std::uint32_t MAEntity_Field74(MoeEntity* entity);
std::int32_t MAEntity_Field78(MoeEntity* entity);
// MAEntity slot 24 (+0x60) GetPosition, MACorporal slot 34 (+0x88), MAMover
// slot 42 (+0xa8) and MAMech slot 58 (+0xe8).
Vec3 MAEntity_Position(MoeEntity* entity);
void MACorporal_Slot34(MoeEntity* corporal, int player);
void* MAMover_Slot42(MoeEntity* mover);
float MAMover_Slot42Range(void* object); // its +0x188
bool MAMech_Slot58(MoeEntity* mech);
// MAMech (MA 0x000f3cd0 MAMech::MAMech): the armour (+0x1e4) and the
// destroyed-arm bytes (+0x8a4, +0x8a5).
bool MAMech_HasArmor(MoeEntity* mech);
void MAMech_RestoreArmor(MoeEntity* mech);
void MAMech_ClearArmFlagsIfArmsAlive(MoeEntity* mech);
// MALevelStart (G27, MA 0x0017a480): StartOrientation +0xa4, RandomDistance
// +0xa8, TeamIndex +0xac; the spawn-point UID vector 0x389270.
float MALevelStart_Orientation(MoeEntity* start);
float MALevelStart_RandomDistance(MoeEntity* start);
std::int32_t MALevelStart_TeamIndex(MoeEntity* start);
std::vector<std::uint32_t> MALevelStart_SpawnPoints();
// MA 0x001032f0 Nation::ToTeamIndex
int Nation_ToTeamIndex(std::uint32_t nation);
// MA 0x00104cb0 MAEntity::ActivateCB: slot 9, then SetExecuteEnabled(true).
bool MAEntity_ActivateCB(MoeEntity& entity);
// The MATerrain instance 0x387d34 (G17, MA 0x000debc0) and 0x387d38.
MoeEntity* Terrain_Instance();
void* Terrain_RenderObject();
void Terrain_SetShadowLight(engine::SceneNode* light); // (+0x98)->+0x168

// --- G07 damage chassis -------------------------------------------------------------------------
// MA 0x00104eb0 MechArmor::GetCurHP, 0x00104e70 GetMaxHP, 0x00104e30 SetCurHP
// (through MAMech_RestoreArmor above).

// --- G08 weapons ---------------------------------------------------------------------------------
// MA 0x00109b30 (G08): stops the player's weapons before a vehicle swap.
void Weapons_StopPlayer(int playerIndex);
// MAWpnGrpRef (MA 0x00127c60): its group template UID +0x74 and the values
// +0x78/+0x7c/+0x80 copied to the MAWpnGrp (MA 0x001132f0: +0xac, +0xa8,
// +0xb0); MAWpnGrp +0xa0, the barrel template.
std::uint32_t MAWpnGrpRef_GroupTemplate(MoeEntity* ref);
void MAWpnGrp_CopyFromRef(MoeEntity* group, MoeEntity* ref);
std::uint32_t MAWpnGrp_BarrelTemplate(MoeEntity* group);

// --- G09 decals ------------------------------------------------------------------------------------
// The DecalMgr (0x387c30): MA 0x000cc060 DecalMgr::Get, 0x00182470
// DeleteAll, 0x00182520 ~DecalMgr.
void DecalMgr_DeleteAll();
void DecalMgr_Destroy();

// --- G13 roads ---------------------------------------------------------------------------------
// MA 0x0011d7d0 (the road setup after activation) and MA 0x0011d1c0 (an
// MARoad's light).
void Roads_Setup(MoeEntity* root);
void* MARoad_11d1c0(MoeEntity* road);
// MA 0x001206c0 (filed under G13 by the plan; GameRandom's destructor, ported here).

// --- G15 cameras ---------------------------------------------------------------------------------
// CameraManager (MA 0x00011820 CameraManager::Get, the singleton 0x352480).
bool CameraManager_Exists();
void CameraManager_Reset();                   // MA 0x000dd270
void CameraManager_InitPlayerCameras();       // MA 0x000dd6c0
void* CameraManager_FindDefaultCamera();      // MA 0x000dcfe0
bool CameraNode_Detached(void* camera);       // +0xb8
Vec3 CameraNode_Position(void* camera);       // SceneNode::GetPosition
std::vector<void*> CameraManager_Cameras();   // the camera vector (begin +0, end +4)
int CameraManager_GetCameraCount();           // MA 0x000dce30
void* CameraManager_GetCameraAt(int index);   // MA 0x000dce40
bool Camera_Active(void* camera);             // +0xba
Vec3 Camera_Position(void* camera);           // +0xa0
float Camera_Range(void* camera);             // +0xb0
engine::SceneNode* Camera_Node(void* camera); // +0x9c
// MACamera (MA 0x001409f0): slot 31 (+0x7c) retarget; MA 0x000e2560
// MACameraThird::ResetUserPitch.
void MACamera_Retarget(MoeEntity* camera);
void MACameraThird_ResetUserPitch(MoeEntity* camera);
// MA 0x000dd9f0 (G15): the load log's close.
void LoadLog_Close();
// MA 0x0007b280 (E06): a formatted line; the text is formatted here.
void TextWriter_DrawFormatted(engine::TextWriter* writer, int x, int y, const float (&scale)[4],
                              std::u16string_view text);
// The text colours of the error screen (0x34ffe0, 0x34fff0, 0x350050: four
// floats each; E06's data).
void TextWriter_SetColorTable(engine::TextWriter* writer, std::uint32_t table);
// MA 0x0007b5f0 on a font: its line height.
int Font_LineHeight(engine::mgFont* font);

// --- G18 weather ------------------------------------------------------------------------------------
// MA 0x000d4ee0 MAEnvironment::Get: whether there is one with blob shadows
// enabled (+0x160 != +0x164).
bool MAEnvironment_HasShadowCasters();
// MAEnvironment's flag 0x387d0c.
bool MAEnvironment_EffectsFlag();

// --- G21 effects --------------------------------------------------------------------------------------
void MAPowerUp_EnforceActiveLimit();          // MA 0x000cf780
void MACorporalDestroyed_EnforceWreckLimit(); // MA 0x0017b1c0

// --- G27 mission root ---------------------------------------------------------------------------------
// MARoot (MA 0x000fe5c0 MARoot::MARoot): the mission header fields.
struct MissionHeader {
    std::uint32_t missionNumber = 0;         // +0x10c
    std::uint32_t feObjectiveCount = 0;      // +0x110
    std::uint32_t briefingText = 0;          // +0x104
    std::uint32_t titleText = 0;             // +0x108
    std::string missionImage;                // +0xa4
    std::string mapImage;                    // +0xb0
    std::string briefingMovie;               // +0xbc
    std::string briefingSounds[5];           // +0xc8 + 12 * i
    std::vector<std::uint32_t> allowedMechs; // +0x98
};
MissionHeader MARoot_Header(MoeEntity* root);
// The mission statistics' "it" record (0x3886c0.., read by MA 0x000fc210
// MissionObjectives::Update): ten counters 30, the record cleared, the
// vehicle's UID appended (World::TrackItPlayerStats, MA 0x000c8790).
void MissionStats_ResetIt(std::uint32_t vehicleUid);
// The World's ResourceCache (World+0x58, 0x28 bytes): MA 0x000fcef0 its
// constructor, 0x000fce50 its destructor, 0x000fcb10 ResourceCache::Clear.
ResourceCache* ResourceCache_Create();
void ResourceCache_Destroy(ResourceCache* cache);
void ResourceCache_Clear(ResourceCache* cache);

// --- G30 sound events ----------------------------------------------------------------------------------
// ChatterBox (MA 0x000d2220 ChatterBox::Get; the singleton 0x387c78).
ChatterBox* ChatterBox_Get();
// The ChatterBox's database (ChatterBox+0x24, a DBNodeDB whose root is the
// loaded SFX tree at ChatterBox+0x50); null without a ChatterBox.
engine::DBNodeDB* ChatterBox_Database(ChatterBox* chatter);
void ChatterBox_LocalizeWavPaths(ChatterBox* chatter, int language);       // MA 0x000d2310
void ChatterBox_BuildEventMap(ChatterBox* chatter);                        // MA 0x000d2140
void ChatterBox_StopAll(ChatterBox* chatter);                              // MA 0x000d15d0
bool ChatterBox_IsEventPlaying(ChatterBox* chatter, std::uint32_t handle); // MA 0x000d12f0
std::uint32_t ChatterBox_PlayEvent(ChatterBox* chatter, std::string_view name, MoeEntity* owner,
                                   int flag); // MA 0x000d2060
// MusicController (MA 0x00181480 MusicController::MusicController, embedded at
// Game+0x88 in the original) and MA 0x001817c0 MusicController::Update.
MusicController* MusicController_Create();
void MusicController_Destroy(MusicController* music);
void MusicController_Update(MusicController* music);
// MA 0x00116990 (G30, 0xc bytes): the scene renderer helper the common data
// installs.
void* SceneRendererHelper_Create();

// --- G35 menus ------------------------------------------------------------------------------------------
// (The MP mission table's string helpers MA 0x000aad90 / 0x000aae40 and
// 0x00092010 / 0x000923d0 are STLport's wstring assignments: std::u16string.)

} // namespace g02_pending
} // namespace ma::game
