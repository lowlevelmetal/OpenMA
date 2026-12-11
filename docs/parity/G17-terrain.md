# Parity record: G17 (the terrain entities)

## Scope

Unit G17 of the port plan: the level's terrain entity MATerrain, which holds
the heightfield and the terrain settings of the level file, makes the
engine's Terrain (unit E13) and its scene node as it activates and keeps the
two globals the gameplay samples (the terrain 0x00387d38, the entity
0x00387d34), with the static samplers the physics, the corporals, the
projectiles and the cameras call (GetHeight, GetHeightXZ, GetNormal); and
MATerrainInfo, the level's zone layers: one 16-bit bitmap per layer
("Impassable" in every level, 512 x 512) cut into named bitfields, nine of
which are the channels the movers, the 'Mechs' terrain zones and the
projectiles ask about (Impassable - All, - Ground Movers, - Non-Mech Ground
Movers, Shallow Water, Deep Water, Waterway, Lava, Deep Lava, Impassable -
Player), with the channels' splash effects and the zone effect templates
(local/re/maps/world.md 2.2, 2.6, 3; mech.md 5.5).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/world/terrain/MATerrain.h/.cpp` | 186 / 308 | P | MATerrain (0x108 bytes, 25 slots), the globals 0x00387d28, 0x00387d34, 0x00387d38 |
| `src/game/world/terrain/MATerrainInfo.h/.cpp` | 146 / 240 | P | MATerrainInfo (0x144 bytes, 24 slots), the singleton 0x00388e80, the zone table 0x0034ccf0 |
| `src/game/world/terrain/TerrainLayer.h/.cpp` | 129 / 197 | P | TerrainLayer (0x24 bytes) and its bitfield records (0x2c bytes) |
| `src/game/world/terrain/RegisterG17.cpp`, `G17.regunit` | 19 / 1 | P | the two classes' factories |
| `src/game/world/terrain/G17Pending.h/.cpp` | 25 / 14 | O | the stub of G17's call into code not ported yet |
| `tests/game/world/terrain/*` | 776 | O | unit tests; `test_retail_terrain_entities.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0xde1e0-0xde346, 0xde500-0xde6b6, 0xde8a0-0xdf077,
0xdf550-0xe057a, 0x13b9d0-0x13ca4f, 0x191140-0x192608, 0x19b300-0x19bf14,
0x235360-0x235378, 0x235ad0-0x235ae8 (60 functions; 0xde1e0 is reassigned,
see Missing).

Edits outside the unit: the stubs other units had for this unit's functions
are gone and their callers call the port: unit G07's MAPhysicsBody (the
ground height, the ground normal, the slope probe's terrain global, the
impassable and player zones, the zone mask from the channels' masks, the
zone bits under a position), unit G04's MACorporal (the terrain entity the
spawned effects and wrecks attach to, the terrain alignment's terrain, the
snap to the ground), unit G02's BlobShadow (the terrain the spots are laid
on, the shadow light handed to the terrain's node), unit G01's App (the
terrain's size for the scene's global parameters) and unit G30's blob-shadow
handler (the terrain entity the decals conform to). G07's stub named the
channel accessor "the zone layer" and its +0x10 "the layer's zone bits": MA
0x0013ba70 answers the channel's bitfield record and +0x10 is its mask. The
records of those units say so. Unit G22's effect tests stood a plain scene
node in for an mgFX node that MAModSubObjectEffect::AttachEffect casts to
(reading past the object); they now use an mgFX node without a sequencer.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MATerrain::MATerrain` | `0x000debc0 MATerrain::MATerrain` | verified | assembly read: MAEntity's; node, terrain and bitmap null; spacing 4 (0x40800000), heights -20 (0xc1a00000) and 100 (0x42c80000), detail blend 0x3ea8f5c3 (0.33), detail multiplier 32 (0x42000000), no modulation, 32 quads per cell, five empty names; MAEntity +0x80 = 1; flags & ~0xa0 \| 0x8; MoeEntity::SetCollidable(true) called directly. +0xb0, +0x100 and +0x104 are not written (OpenMA: 0) |
| `MATerrain::create` | `0x000deda0 MATerrain::Create` | verified | 0x108 bytes from the "Moe\MoeEntity" heap in the original |
| `MATerrain::~MATerrain` | `0x000dee50` (scalar deleting), `0x000decd0 MATerrain::~MATerrain` | deviation | the bitmap deleted, the names, MAEntity's. OpenMA: a terrain and node OnRemove left are freed (the library always runs OnRemove first, so nothing is left in practice) and the globals naming this entity or its terrain are cleared (the original leaves 0x00387d34 dangling after OnRemove; nothing reads it before the next level's MATerrain activates) |
| `MATerrain::validate` | `0x000dee70 MATerrain::Validate` | deviation | assembly read: MAEntity's; the parent must be the library's root ("MATerrain parent must be the root node"); MoeEntityLibrary::CountOfClassName of slot 20's name > 1 gives "Only one MATerrain can exist in the database"; then for the base, detail and detail-1 names, when not empty, File::Exists, else "'Base Texture' file is not found '%s'" and likewise. OpenMA: without a library the root is null and the count is skipped |
| `MATerrain::isValidParent` | `0x000de5e0` (named maybe_MATerrain::CanParent; the IsValidParent slot 3) | deviation | assembly read: a parent that is its library's root (MA 0x00071640 on the parent's +0x68) and has no child kind of MATerrain; then MAEntity's slot 3 (MA 0x00070d30, true). OpenMA: a parent without a library is no root |
| `MATerrain::typeName` | `0x000de5d0` (slot 4) | verified | "Terrain" |
| `MATerrain::activate` | `0x000dea40 MATerrain::Activate` | deviation | assembly read: MAEntity's (false: false); once (0x00387d28): new Terrain (0x51dc, MA 0x000662b0), the World's renderer (MA 0x000c6eb0, +0x28) and scene manager (MA 0x0002fba0, +0x14), new TerrainSceneNode(scene, renderer, terrain) (0x180 bytes, "SceneMgr\SceneNode" heap), SceneMgr::AddToScene(node, 0, false), SceneNode::SetOwner(this), 0x00387d38 = terrain, 0x00387d34 = this, Terrain::SetLighting(true), ApplySettings, Terrain::Initialize; true. The node's bounding sphere is computed from the terrain's defaults (1024 quads at 4 m), as in the original. OpenMA: without a scene manager (tests) the node is not added |
| `MATerrain::onRemove` | `0x000de640` (named MATerrain::Deactivate; the OnRemove slot 10) | deviation | assembly read: MA 0x00070d20 (no-op); with a terrain and while active: inactive, Terrain::Shutdown, the terrain deleted, World +0x14 read and dropped, the node's slot 4 (DestroyTree), node null, 0x00387d38 null; 0x00387d34 is kept. OpenMA: no DestroyTree without a node |
| `MATerrain::classInfo` | `0x000de340 MATerrain::GetClassInfo` | verified | 0x0034bd88 |
| `MATerrain::onDamageMessage` | `0x00011b30` (slot 24) | verified | the no-op with one argument MATerrain adds: the receiver's slot 0, MA 0x0011d190 (unit G13's, shared with MARoad), runs MoeEntity's HandleMessage (MA 0x00127bf0) and then calls slot 24 with an MADamageMsg (type 0x65). The port keeps MAEntity's receiver for MATerrain: with this slot empty it does the same. 0x0011d190 itself is G13's to port (with MARoad, which fills the slot) |
| `MATerrain::saveProperties` | `0x000df550 MATerrain::SaveProperties` | open | the seven settings (floats; TerrainCellSize and TerrainDetailModulate int32), the five names, then with a terrain global its bitmap (+0x8f0) as "TerrainHeight Field" (MA 0x001fd710), then MAEntity's. Open: MA 0x001fd710 (fmt's) is pending, so the blob is empty; only the editor saves levels |
| `MATerrain::loadProperties` | `0x000dfc90 MATerrain::LoadProperties` | verified | assembly read: the keys with the current values as defaults (TerrainDetailModulate an int32 read with AsUInt32 != 0; floats stored from AsFloat's x87 result with FSTP); strings up to the first NUL; a blob "TerrainHeight Field" deletes the bitmap and loads a new one (MA 0x001fd8b0 LoadFromVariant, flags 0: MA 0x001fd780, fmt::readPic; an empty blob fails): success ApplyHeightBitmap, failure the bitmap deleted; then ApplySettings; MAEntity's keys are not read; true |
| `MATerrain::applyHeightBitmap` | `0x000de500 MATerrain::ApplyHeightBitmap` | deviation | with a terrain and a bitmap: Terrain::SetHeightBitmap (a copy), the bitmap deleted; with a terrain: +0x100 = samples across / GetCellVerts, +0x104 = samples deep / GetCellVerts (integer division; GetCellVerts read for each). OpenMA: a cell size of 0 gives 0 cells (a division by zero in the original) |
| `MATerrain::applySettings` | `0x000de8a0 MATerrain::ApplySettings` | verified | with a terrain: SetSampleSpacing, SetCellVerts, SetMinHeight, SetMaxHeight, +0x888 = multiplier, +0x88c = blend, SetDetailModulate, SetBaseTexture, SetDetailTexture, SetDetailTexture1, ApplyHeightBitmap |
| `MATerrain::getHeight` | `0x000de590 MATerrain::GetHeight` | verified | 0 without 0x00387d38; else Terrain::GetHeight on a copy of the position; the x87 return passed on unrounded |
| `MATerrain::getHeightXZ` | `0x000de970 MATerrain::GetHeightXZ` | verified | the same at (x, 0, z) |
| `MATerrain::getNormal` | `0x000de9d0 MATerrain::GetNormal` | deviation | without 0x00387d38 (0, 0, 0); else Terrain::GetHeightAndNormal on a copy of the position, its normal copied out. OpenMA: outside the heightfield, where GetHeightAndNormal does not write the normal, (0, 0, 0) (the original copies an uninitialised stack vector) |
| `MATerrain::terrain`, `instance`, `sceneNode`, the field accessors | the globals 0x00387d38, 0x00387d34; +0x98 and the fields | openma | accessors for the callers above and the tests |
| `MATerrainInfo::MATerrainInfo` | `0x0013c1e0 MATerrainInfo::MATerrainInfo` | verified | assembly read: MAEntity's; no layers; nine strings at +0xcc, those of channels 3 (+0xf0) and 5 (+0x108) "\SpecialEffects\ENV_Splash1_Mech\Env_Splash1_Mech.cfx", the others and +0x138 empty. +0xa4..+0xc8 not written (OpenMA: null) |
| `MATerrainInfo::create` | `0x0013c4b0 MATerrainInfo::Create` | verified | 0x144 bytes from the "Moe\MoeEntity" heap in the original |
| `MATerrainInfo::~MATerrainInfo` | `0x0013c020 MATerrainInfo::ScalarDeletingDtor`, `0x0013be60` | verified | the singleton cleared when it is this one; each layer destroyed (MA 0x00191670) and deleted; the strings; MAEntity's |
| `MATerrainInfo::typeName` | `0x0013b9e0` (slot 4) | verified | "MATerrainInfo" |
| `MATerrainInfo::activate` | `0x0013c370 MATerrainInfo::Activate` | verified | assembly read: 0x00388e80 = this before MAEntity's Activate (false: false); the layer and channel pointers cleared; FindLayer("Impassable"); with it the nine bitfields by name (strings 0x00306f88, 0x00306f6c, 0x00306f48, 0x002fab20, 0x002faad8, 0x002faa90, 0x002faa50 "Lava", 0x002faa08, 0x00306f34); +0x138 = "\SpecialEffects\env_footstep_dust_mech\env_footstep_dust_mech.cfx"; true |
| `MATerrainInfo::preActivate` | `0x0013bb30` (named maybe_MATerrainInfo::OnRemove; the PreActivate slot 11) | deviation | assembly read: World::Get, its renderer (dropped); each non-empty effect string of +0xcc..+0x12c, then +0x138, preloaded (World +0x58, ResourceCache::PreloadEffect); each of the six zone templates (uid != 0) spawned (World::SpawnTemplate(library, uid, true, false, false)); an MACorporal is pre-activated (MoeEntityLibrary MA 0x0006be30, the answers and-ed) and destroyed (MA 0x0006c840); answers MoeEntity's PreActivate (MA 0x00011690, true) and the and. OpenMA: no preloading without a resource cache and no spawning without a library |
| `MATerrainInfo::copyFrom` | `0x0013c040 MATerrainInfo::CopyFrom` | deviation | a copy of each source layer appended (MA 0x00191fd0 with copyBits = !keepIdentity; the layers already held stay), then MAEntity's CopyFrom. The original asks IsKindOf(MATerrainInfo) and ignores the answer; OpenMA copies layers only from an MATerrainInfo |
| `MATerrainInfo::classInfo` | `0x0013b9d0 MATerrainInfo::GetClassInfo` | verified | 0x0034ccc8 |
| `MATerrainInfo::saveProperties` | `0x0013c810 MATerrainInfo::SaveProperties` | verified | nTextures (int32 count); per layer TextureName%d (its name) and the layer's keys (MA 0x001916e0); MAEntity's |
| `MATerrainInfo::loadProperties` | `0x0013c560 MATerrainInfo::LoadProperties` | verified | nTextures (int32 0 by default, AsUInt32); per layer TextureName%d ("" by default; up to the NUL) names a new layer (MA 0x00192570) that loads its keys (MA 0x00192180) and is appended; MAEntity's |
| `MATerrainInfo::get` | `0x0013b9f0 MATerrainInfo::Get` | verified | 0x00388e80 |
| `MATerrainInfo::effectPath` | `0x0013ba00` (unnamed) | verified | the string of the channel, +0x138 outside 0..8 (the 'Mech's footfall effect, MA 0x000f0610) |
| `MATerrainInfo::effectTemplate` | `0x0013ba30` (unnamed), the table 0x0034ccf0 | verified | read_bytes: six {kind, channel, uid} records {0,-1,0x68db} {1,-1,0x68dc} {0,3,0x68dd} {1,3,0x68de} {0,5,0x68dd} {1,5,0x68de}; the first matching channel and kind (the projectile's +0x2a8, MA 0x00128ad0), else -1; ECX is not read |
| `MATerrainInfo::channel` | `0x0013ba70` (unnamed) | deviation | layer < 1 and channel < 9: the pointer at +0xa8 + (channel + layer * 9) * 4; else null. OpenMA: a negative index is null (the original reads before the array) |
| `MATerrainInfo::isInZone` | `0x0013baa0 MATerrainInfo::IsInZone` | deviation | layer < 1: the layer pointer at +0xa4 + layer * 4 (the impassable layer for 0) and, for channel < 9, the channel's record; both present: SampleWorld; else 0. Answers the bitfield's value. OpenMA: only layer 0 has a layer |
| `MATerrainInfo::zoneBitsAt` | `0x0013bb00` (unnamed) | verified | the impassable layer's SampleWorld without a bitfield (the raw pixel), 0 without the layer |
| `MATerrainInfo::findLayer` | `0x0013bc00 MATerrainInfo::FindLayer` | verified | the first layer whose name _stricmp-equals |
| `TerrainLayer::TerrainLayer(name)` | `0x00192570 TerrainLayer::TerrainLayer`, `0x00192520` (the bitfields erased: an empty range) | verified | the name, no bitfields, used bits 0, a new empty bitmap; +0x20 not written (OpenMA: 0) |
| `TerrainLayer::TerrainLayer(src, copyBits)` | `0x00191fd0` (unnamed), `0x00191c50` (a record's copy), `0x00191dd0`, `0x00191cd0`, `0x00191d50`, `0x00191f04` (the vector's grow, copy, fill and unwind paths) | deviation | assembly read: the name (its characters up to the first NUL), a new bitmap; the format 3 (A4R4G4B4) when the source has 2 bytes per pixel, else 0; copyBits: mgBitmap::CopyFrom; else Allocate(width, height, format, one level) and Clear(0) (`fmt::allocatePic` zeroes); used bits and +0x20; each record copied in order (std::vector). OpenMA: a source without a bitmap (the original reads through its null pointer) is copied as an empty one |
| `TerrainLayer::~TerrainLayer` | `0x00191670` (unnamed), `0x0019b1f0` (a record's destructor, STL) | verified | the bitmap deleted, the records and the name |
| `TerrainLayer::readBitfield` | `0x00191140 TerrainLayer::ReadBitfield`, `0x001fbbb0 mgBitmap::GetPixel16` | deviation | the 16-bit pixel at bits + x * bytes per pixel + y * pitch (no bounds check; always succeeds); without a record the pixel, else (pixel & mask) >> (shift & 31). OpenMA: a pixel outside the bitmap's bytes (the last row's px = width, any pz = height) or without a bitmap reads 0 |
| `TerrainLayer::sampleWorld` | `0x00191180 TerrainLayer::SampleWorld` | deviation | x87 (ftol): assembly read: GetWorldSizeX and Z of 0x00387d38 each stored as a float (FSTP); Width and Height through FILD, stored as floats; px = _ftol2((width / sizeX) * x), pz likewise with the height and z, unrounded between; accepted when px >= 0 and (FILD px) <= width (FCOMP, test ah 0x41), likewise pz; ReadBitfield(record, px, pz), else 0. No row flip. OpenMA: 0 without a terrain global or a bitmap (the original reads through null) |
| `TerrainLayer::findBitfield` | `0x00191240 TerrainLayer::FindBitfield` | verified | the first record whose name (+4) _stricmp-equals, else null |
| `TerrainLayer::loadProperties` | `0x00192180` (named MATerrainInfo::LoadLayerBitmap; the layer's LoadProperties) | deviation | assembly read: "%snUsedBits" (int32, 0 by default) into +0x1c; the bitmap deleted; "%sBitmap" (None by default) when a blob: a new bitmap loaded from it (MA 0x001fd8b0, flags 0, the answer ignored: a failed load leaves an empty bitmap); "%snBitfields" (int32, 0 by default) records, each constructed (MA 0x0019b240), loaded (MA 0x0019b300) and appended (the vector not cleared first); true. OpenMA: without a blob the layer has no bitmap (the original keeps the deleted pointer) |
| `TerrainLayer::saveProperties` | `0x001916e0` (named MATerrainInfo::SaveLayerBitmap) | open | nUsedBits, nBits (bytes per pixel << 3), Width, Height (int32), the bitmap as a blob (MA 0x001fd710, pending in fmt: an empty blob), nBitfields, each record (MA 0x0019b9e0); true |
| `TerrainBitfield` (its member initialisers) | `0x0019b240` (unnamed; in unit G14's list) | verified | nBits 1, name "", mask 1, shift 0, +0x18 0, spread true, the colours resized to two (their value an uninitialised stack word in the original; OpenMA: 0; LoadProperties replaces both) |
| `TerrainBitfield::loadProperties` | `0x0019b300` (named MATerrainInfo::LoadBitfieldDescs) | verified | assembly read: "%sBF%dName" ("" by default) into +4; NBits (int32 1) +0; Mask (uint32 0) +0x10; Shift (int32 0) +0x14; Spread (bool false, AsBool) +0x1c; the colours erased; Color0 and Color1 (colour 0 by default, AsColour) appended as their four bytes; true |
| `TerrainBitfield::saveProperties` | `0x0019b9e0` (named MATerrainInfo::SaveBitfieldDescs) | deviation | Name (the C string), NBits (int32), Mask and Shift (uint32), Spread (bool), Color0 the first colour, Color1 the last (MA 0x00087fd0 Variant::MakeColour, the bytes as they are); true. OpenMA: no colours without any (the original reads before its vector) |
| (std::vector) | `0x001912c0` (a range of records destroyed), `0x001912f0` (uint32s allocated and copied), `0x0019137c` (an unwind funclet), `0x00191410` (vector<uint32> assignment), `0x001915f0` (vector<uint32> copy), `0x00191f30` (a range of records copy-assigned) | verified | STLport's vector instantiations for the records and their colours; std::vector's copy, assignment and erase do the same |
| `registerG17` | `0x00235360 StaticInit_Register_MATerrain`, `0x00235ad0 StaticInit_Register_MATerrainInfo` | verified | the factories; the registrations are the registry's slots 148 and 207 (class id globals 0x00387d30, 0x00388e7c) |
| `dumpState` (port plan 4.5) | field dumps in offset order | open | deferred by the plan; members are in offset order with offset comments |

## Missing

| MA | What porting it needs |
| --- | --- |
| `0x000de1e0` (unnamed; it is LoadLog::Record(entity)) | reassigned to the owner of the load log (unit G15 holds its constructor 0x000ddc10, Open 0x000dd910 and Close 0x000dd9f0; G02 ported its error screen 0x000ddca0): it appends {the entity's type name, its description, its template id, its UID} (copies of both strings) to the log's records (the vector at +0x148, 16-byte records; World::ShowEntityInitErrors pages through it) and reads the same three again without using them. It sits in this unit's range by address only and needs the LoadLog class, which no unit has defined yet; G01's `LoadLog_Record` stub stays |
| `0x001fd710` (unnamed; mgBitmap's SaveToVariant, fmt) | the PIC writer (MA 0x001fc720, beside 0x001fb980 mgBitmap::WriteMGP, which docs/parity/fmt.md lists as missing): the editor's level save only |

## Not ported

| MA | Reason |
| --- | --- |
| slots 16-18 of both classes (`0x000de350`, `0x000df080`, `0x000de6c0`; `0x001204e0`, `0x00126870`, `0x00126880`) | the editor's DeclareAttributes, SetAttribute (the only caller of Terrain::SetSize) and GetAttribute; outside the unit's list |

## Calls into units not landed

The stub of `G17Pending.h` (`MA_PENDING` with the target's address):

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| `0x001fd710` mgBitmap::SaveToVariant | fmt (foundation; missing) | MATerrain::SaveProperties, TerrainLayer::SaveProperties | an empty blob |

Called directly: MAEntity (G04: the constructor, Validate, Activate,
CopyFrom, Save/LoadProperties, the slots kept), the World (G02: Get, the
renderer, the scene manager, the resource cache, SpawnTemplate, the default
file manager for File::Exists), the ResourceCache (G27: PreloadEffect), the
Terrain and TerrainSceneNode (E13: the settings, SetHeightBitmap, Initialize,
Shutdown, GetHeight, GetHeightAndNormal, the world sizes, the node's
constructor and shadow light), SceneMgr::AddToScene and SceneNode's
SetOwner and DestroyTree (E07), E15's entity library (root, CountOfClassName,
PreActivateTree, DestroyEntityTree) and fmt's PIC reader and allocator.

## Name corrections

| MA | Was | Is |
| --- | --- | --- |
| `0x000de1e0` | FUN_000de1e0 | LoadLog::Record(entity) |
| `0x000de5d0` | FUN_000de5d0 | MATerrain::GetTypeName |
| `0x000de5e0` | maybe_MATerrain::CanParent | MATerrain::IsValidParent |
| `0x000de640` | MATerrain::Deactivate | MATerrain::OnRemove |
| `0x000dee50` | FUN_000dee50 | MATerrain::ScalarDeletingDtor |
| `0x0013b9e0` | FUN_0013b9e0 | MATerrainInfo::GetTypeName |
| `0x0013ba00` | FUN_0013ba00 | MATerrainInfo::EffectPath |
| `0x0013ba30` | FUN_0013ba30 | MATerrainInfo::EffectTemplate |
| `0x0013ba70` | FUN_0013ba70 | MATerrainInfo::Channel |
| `0x0013bb00` | FUN_0013bb00 | MATerrainInfo::ZoneBitsAt |
| `0x0013bb30` | maybe_MATerrainInfo::OnRemove | MATerrainInfo::PreActivate |
| `0x0013be60` | FUN_0013be60 | MATerrainInfo::~MATerrainInfo |
| `0x00191670` | FUN_00191670 | TerrainLayer::~TerrainLayer |
| `0x00191c50` | FUN_00191c50 | TerrainBitfield's copy constructor |
| `0x00191fd0` | FUN_00191fd0 | TerrainLayer::TerrainLayer(src, copyBits) |
| `0x001916e0` | MATerrainInfo::SaveLayerBitmap | TerrainLayer::SaveProperties |
| `0x00192180` | MATerrainInfo::LoadLayerBitmap | TerrainLayer::LoadProperties |
| `0x0019b240` | FUN_0019b240 | TerrainBitfield::TerrainBitfield |
| `0x0019b300` | MATerrainInfo::LoadBitfieldDescs | TerrainBitfield::LoadProperties |
| `0x0019b9e0` | MATerrainInfo::SaveBitfieldDescs | TerrainBitfield::SaveProperties |
| `0x001fd710` | FUN_001fd710 | mgBitmap::SaveToVariant |

The data correct world.md 3's channel census for the multiplayer maps: a
map has the same channels in every game type (Lava in every *_Colosseum and
*_Number51, Deep Lava in every *_Number51), and the GRI maps
(GRI_Colosseum, GRI_RiverCity) also have "Impassable - Player".

## Tests

`tests/game/world/terrain/test_terrain_entities.cpp`: MATerrain's
constructor values (the blend's bits, the flags, collidable); LoadProperties
keeping everything until Activate and the defaults of missing keys;
SaveProperties' types; Activate's order (the node owned by the entity, the
settings and bitmap reaching the terrain, lit and initialised, the cells 17
/ 8), a second activation making nothing, OnRemove clearing the terrain
global but not the entity global; the static samplers against the
terrain's own samplers (bit for bit, the position not written) and without
a terrain; Validate's four errors; the valid parents; MATerrainInfo's
constructor effects, the zone table, the channels found by name without
regard to case, the loader's fixed defaults; the zone sampler's truncation,
the -0.99 pixel, px = width reading the next row's first pixel, the rows
past the bitmap; ReadBitfield's mask and shift & 31; the bitfield record's
defaults and a save/load round trip (the last colour as Color1); CopyFrom
with and without keepIdentity; PreActivate without templates.
`test_retail_terrain_entities.cpp` (gated): the 50 levels of Common.mgf
(missions and multiplayer) load their MATerrain and MATerrainInfo, the
terrain is made from the entity with its settings and cells, every level
has one "Impassable" layer of 512 x 512 16-bit linear pixels (pitch 1024)
with channels 0-4, the optional channels as listed above, and the zones and
the raw zone bits at 10,000 fixed points (500,400 samples in all, a grid
over each world and a margin beyond it) equal the pixels read from the
layer's bytes without a row flip; on Mission01 the shallow water averages
3.39 m (world.md 3: 3.4) and the impassable ground lies above the level's
mean height.

## Summary

49 rows (covering 59 of the unit's 60 functions and 0x0019b240 from G14's
list): verified 29, fixed 0, deviation 16, inferred 0, open 3, openma 1;
not ported 0 of the unit's list (the editor slots are outside it); missing 2
(0x000de1e0 reassigned to the load log's owner; fmt's 0x001fd710).
