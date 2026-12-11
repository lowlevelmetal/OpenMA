# Parity record: E06 (the 2D layer, text and movies)

## Scope

Unit E06 of the port plan: the engine's 2D layer (Sprite2DMgr: rectangles,
lines, frames, circles and textured quads in the 640x480 screen space), the
debug and marker geometry (RenderHelper and the procedural shapes), the text
(the file resources and their caches, the text and font managers, string
tables, fonts and the text writer's layout and glyph drawing) and the movie
glue (MovieManager, BinkMovie on the video module's player, SpriteMovie).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/core/ResourceCache.h/.cpp` (merged with units E04's and E05's copies at the wave 3 merge) | 134 / 133 | P | 0x00026640, 0x00026880-0x00026bc0, 0x000275a0-0x000276a0, 0x001ff5d0-0x001ff670 (see "Ownership"), vtables 0x2e97d0, 0x31a834 |
| `src/engine/text/TextTable.h/.cpp` | 53 / 67 | P | 0x0021cc50-0x0021d290 (the format is fmt's), vtable 0x32077c |
| `src/engine/text/TextManager.h/.cpp` | 110 / 193 | P | 0x0021c690-0x0021cb90, vtables 0x32073c, 0x320760 |
| `src/engine/text/mgFont.h/.cpp` | 64 / 112 | P | 0x0007b570-0x0007b710, 0x0007bc80, 0x0007c370 (the format is fmt's), vtable 0x2ef5ec |
| `src/engine/text/TextWriter.h/.cpp` | 180 / 379 | P | 0x0007abd0-0x0007b540, 0x0007c450 |
| `src/engine/sprite/Sprite2DMgr.h/.cpp` | 249 / 540 | P | 0x00047890, 0x00047a20-0x00048e50 |
| `src/engine/sprite/RenderHelper.h/.cpp` | 206 / 655 | P | 0x00048ec0-0x0004aea0 |
| `src/engine/sprite/ProcShape.h/.cpp` | 116 / 128 | P | 0x0004af50-0x0004b5b1, vtables 0x2eba30-0x2eba64 |
| `src/engine/movie/Movie.h/.cpp` | 333 / 855 | M | 0x00206800-0x00206eb0, 0x00207620-0x00208330, vtables 0x31ad00, 0x31adc8, 0x31aec8 (the copy into the texture and Bink's clock are OpenMA's) |
| `src/engine/movie/MovieManager.h/.cpp` | 85 / 118 | P | 0x002063f0-0x00206640, 0x002066b0 |
| `tests/engine/text/test_text.cpp`, `test_retail_text.cpp` | 453 / 141 | O | unit tests; every language's tables and fonts of text.mgf (gated on `OPENMA_GAME_DATA`) |
| `tests/engine/sprite/test_sprite2d.cpp`, `test_render_helper.cpp` | 180 / 184 | O | unit tests |
| `tests/engine/movie/test_movie.cpp`, `test_retail_movie.cpp` | 159 / 113 | O | unit tests; every .mgv and its Bink file, FE_bkg.bik for 30 frames (gated) |

Original address ranges (units.json): 0x47a20-0x4b5b1, 0x7ab70-0x7b4ba,
0x7b4d0-0x7b75f, 0x7bb40-0x7bc9e, 0x7c370-0x7c6c6, 0x2063f0-0x20850c,
0x21c690-0x21cf23, 0x21d150-0x21d325; 214 functions.

Classes: `Sprite2DMgr` (0x18c bytes, no vtable, singleton 0x0035128c) and its
four `Sprite2DLayer` pools (0x58 bytes each); `RenderHelper` (0x38 bytes,
singleton 0x00352488); `ProcShape` (0x2eba30) and `ProcShapeCylinder`
(0x2eba3c; the plan's ProcShapeCircle), `ProcShapeDisc` (0x2eba4c),
`ProcShapeCone` (0x2eba58), `ProcShapeSphere` (0x2eba64); `Resource`
(0x2e97d0, 8 slots, 0x14 bytes), `ResourceCache` (0x31a834, 5 slots),
`TextTable` (0x32077c, 0x12c bytes), `TextManager` (0x32073c) and
`FontManager` (0x320760) with OpenMA's common base `LanguageResourceCache`,
`mgFont` (0x2ef5ec, 0x24 bytes), `TextWriter` (0x40 bytes, no vtable);
`Movie` (0x31ad00, 23 slots), `BinkMovie` (0x31adc8, 0x50 bytes),
`SpriteMovie` (0x31aec8, 0x58 bytes), `MovieManager` (0xc bytes, singleton
0x00517bf4). The class the plan calls `SceneNode@2eba14` is the math
library's oriented box (core's `Obb`; its constructor 0x00049e50 only sets
the vtable).

How it was read: every function with REA's pseudocode; the assembly of the
x87 review list (0x00048810, 0x0004afc0, 0x0004b060, 0x0004b190, 0x0004b2b0,
0x0004b360, 0x0004b490, 0x0004b520), of every 2D call (0x00047a20,
0x00047c00, 0x00047e40, 0x000481e0, 0x00048470, 0x000485b0, 0x00048d00,
0x00048e00), of the render helper's builders and draws (0x00048ec0,
0x00048fd0, 0x00049670, 0x00049790, 0x000498b0, 0x00049990, 0x00049a70,
0x00049b20, 0x00049d60, 0x00049e60, 0x0004a250, 0x0004a490, 0x0004a520,
0x0004a720, 0x0004a790, 0x0004aea0), of the text layout (0x0007abf0,
0x0007ac70, 0x0007ae90, 0x0007c450), of the resource cache's slot 2
(0x001ff670), FontManager::LoadFont (0x0021cb90) and of the movie code
that stores floats or registers (0x00206550, 0x002068f0, 0x00207630,
0x00207ce0, 0x00207e90, 0x00207fb0); the jump table 0x00048460, the
constants 0x002e9e64, 0x002e8dc0, 0x002e8678, 0x002e97f4, 0x002e83ac,
0x002eba1c-0x002eba28, 0x002eba48, 0x002ef738, the colour tables
0x0034ffe0, 0x0034fff0 and 0x00350050 and the strings 0x002edc54 ("Text")
as bytes; the vtables 0x2eb168 and 0x2eaf9c (for the mesh and vertex-group
slots called) and 0x2eb090 (index lists).

### Ownership and reassignments

* The resource layer is engine code the plan gives elsewhere: the Resource
  base (0x00026880, 0x000268b0, 0x00026910, 0x00026bc0), the CRC registry
  (0x00027600-0x000276a0, 0x000275a0) and File::GetCrc (0x00026640) to vfs;
  the ResourceCache base (0x001ff5d0, 0x001ff5e0, 0x001ff5f0, 0x001ff630,
  0x001ff650) to fmt; ResourceCache::FindOrLoadByCrc (0x001ff670) to unit
  G27. They derive from E01's RefCountedResource and engine code (the text
  and font managers here, unit E04's texture and mesh managers) calls slot
  2, which game code cannot provide, so E06 ported them in
  `engine/text/Resource.h`. Units E04 and E05 ported the same bases; the
  wave 3 merge keeps one copy in `engine/core/ResourceCache.h` with E04's
  names (`CachedResource`, `loadResource`, `cloneResource`, `isUnique`,
  `load`, `findOrLoad`, `forget`, `createResource`).
* 0x00047890 (`Sprite2DLayer::Flush`) is in no unit of the plan; ported
  here with its pool.
* The sprite layers' internals 0x00046ce0-0x00047970 (the four mesh
  builders, fill, acquire, release, the line mesh, the rotated corners) are
  unit E04's in the plan; called directly since E04 landed.
* fmt ports the format parts of this unit's range: 0x0007ab70 (findGlyph),
  0x0007b620 (Allocate), 0x0007bb40, 0x0007bbc0, 0x0021ccf0 (Find, with the
  hash lookup 0x0021ccb0 and the insert 0x0021cec0), 0x0021c700/0x0021c900's
  table logic, 0x002066b0's reads, 0x00207160, 0x00207310, 0x00207490,
  0x002069a0, 0x002069f0, 0x00207c50, 0x00207ca0, 0x00207ce0, 0x00208080's
  scan, 0x002078b0's and 0x00208250's reads. This unit calls them and keeps
  the engine glue (files, textures, lists).

Names corrected (for `local/re/names/_merged.tsv`):

| MA | Was | Is | Why |
| --- | --- | --- | --- |
| `0x0004afc0` | FUN_0004afc0 | ProcShapeCylinder::SamplePosition | slot 1 of vtable 0x2eba3c, a tube |
| `0x0004b060` | ProcShapeCircle::SamplePosition | ProcShapeCylinder::SampleNormal | slot 2 of 0x2eba3c; normalizes |
| `0x0004b0e0` | ProcShapeCircle::SampleDirection | ProcShapeDisc::SampleNormal | slot 2 of 0x2eba4c, (0, 0, -1) |
| `0x0004b100` | ProcShapeCircle::SetRadii | ProcShapeDisc::SetRadii | writes the disc's +4, +8 |
| `0x0004b220`, `0x0004b240` | ProcShapeCone::SetScale/SetCenter | ProcShapeScaled::SetScale/SetCenter | shared by the cylinder and the cone |
| `0x0004ae30` | FUN_0004ae30 ("procedural cone" in G04) | RenderHelper::BuildColoredCylinderMesh | a ProcShapeCylinder |
| `0x0004abb0` | FUN_0004abb0 ("procedural sphere" in G04) | RenderHelper::BuildColoredBoxMesh | an OBB box |
| `0x0007ae90` | maybe_mgFont::DrawString | TextWriter::DrawText | a free function over a TextWriter |
| `0x002066b0` | MovieDesc::Load | MovieManager::LoadDescriptor | a manager method (ECX) |
| `0x0002ed20` | SoundMgr::AddActiveVoice | (ICF) list push_back | the movie list's append |
| `0x00048fa0` | FUN_00048fa0 | RenderHelper::RenderHelper | sets 0x00352488 |
| `0x0021ca10` | FUN_0021ca10 | LanguageResourceCache::SetLanguage | shared by both managers |

### Frame rate (PLAN 4.11)

The unit keeps no drawn state between frames that needs a previous value:
the 2D layer, the text writer and the render helper draw what they are
given in the frame they are called. A sprite movie steps its frame in
`update` (slot 20) on the game timer's time (0x00364610), which only moves
in game frames: called again in a drawn frame between two game frames it
changes nothing (the time is below the next frame's), so its frames change
on the original's cadence and nothing drawn feeds back. Its frames are
discrete images, so there is nothing to blend. Bink movies play on real
time (BinkWait's clock), as in the original, except while an input recording
plays back: then they play on the recording's frame clock (see
`BinkMovie::setClockOverride` below), so that a playback shows the same movie
frames at the same game frames in every run and on every backend.

## Functions

### The resource layer

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `CachedResource::CachedResource` | `0x00026880` | verified | count 0 (E01's 0x0002d760), CRC 0, not stale, owner kept |
| `CachedResource::~CachedResource` | `0x000268b0`, `0x00026bc0` | verified | the owner's slot 3 first; OpenMA: no owner, no call |
| `TextTable::cloneResource`, `mgFont::cloneResource` | `0x0021cca0` | verified | the /OPT:ICF `return false` of slot 6 |
| `CachedResource::isUnique` | `0x00026910` | verified | +0x10 (E06 read it as a "stale" flag; never set for fonts and text tables) |
| `ResourceCache::load` | `0x001ff5f0` | verified | slot 4 then the resource's slot 4; deleted on failure |
| `ResourceCache::findOrLoad` | `0x001ff670 ResourceCache::FindOrLoadByCrc` | verified | assembly read: CRC 0 gives null without touching `found`; a registered resource is cloned when unique (slot 6), found, referenced; a new one registered, its CRC kept, not found, referenced. Reassigned from G27 |
| `ResourceCache::forget` | `0x001ff630` | verified | the CRC leaves the registry |
| `ResourceCache` constructor, destructor | `0x001ff5d0`, `0x001ff5e0`, `0x001ff650` | verified | |
| `resource_registry::find/set/erase` | `0x00027680`, `0x000276a0`, `0x000275a0` (on the map 0x00027600) | verified | a `std::map`; find inserts an empty entry as the original's operator[] does (the merged copy) |
| `fileContentCrc` | `0x00026640 File::GetCrc` | deviation | the record's CRC from the archive; a record without one is read again on each call (the original stores it); with the packages off the file is read raw (0x00026570); without a file manager 0 |

### Text tables and the managers

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TextTable::TextTable` | `0x0021d290` | verified | the "Text\TextResource" heap |
| `TextTable::~TextTable` | `0x0021d170`, `0x0021d270` | verified | |
| `TextTable::load` | `0x0021cf80 TextTable::Load` (the file and name glue; the format is fmt's) | verified | refused when loaded; the path kept (256) |
| `TextTable::unload` | `0x0021d150` | verified | |
| `TextTable::find` | `0x0021ccf0 TextTable::Find` | verified | fmt's |
| `TextTable::forEach` | `0x0021cc50` | deviation | file order; an id listed twice gives its last string both times (fmt keeps one string per id); no retail table lists one twice |
| `languageFolder` | `0x00201200 GetLanguageName` (fmt-owned) | verified | the table 0x00350060 for the codes 1-4; the managers never pass 0 |
| `LanguageResourceCache::forget` | `0x0021c780` | verified | |
| `LanguageResourceCache::setLanguage` | `0x0021ca10` | verified | 1..4 |
| `LanguageResourceCache::deleteAll` | `0x0021ca30` | verified | deletes, not releases |
| `TextManager::TextManager`, `~TextManager` | `0x0021c7d0`, `0x0021c860`, `0x0021c8e0` | verified | |
| `TextManager::createResource` | `0x0021c690` | verified | |
| `TextManager::getString` | `0x0021c700 TextManager::GetString` | verified | list order, `u"NULL"` |
| `TextManager::forEachString` | `0x0021c740` | verified | |
| `TextManager::loadTable` | `0x0021c900 TextManager::LoadTable` | verified | Text\<language>\ pushed; appended unless found; flags 0 |
| `FontManager::FontManager`, `~FontManager` | `0x0021ca60`, `0x0021caf0`, `0x0021cb70` | verified | "Text\FontMgr" |
| `FontManager::createResource` | `0x0021c9a0` | verified | |
| `FontManager::loadFont` | `0x0021cb90 FontManager::LoadFont` | verified | assembly read; Fonts\<language>\ unless as-is |

### Fonts and the text writer

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `mgFont::mgFont`, `~mgFont` | `0x0007b570`, `0x0007b710`, `0x0007bc80` | verified | "Text\mgFont" |
| `mgFont::load` | `0x0007c370`, the page loops of `0x0007c060` and `0x0007b760` | verified | the folder pushed; pages by FindTexture (slot 16); the last page decides; failure unloads. 0x00383854 (load pages as images) is never set |
| `mgFont::unload` | `0x0007b6a0` | verified | pages released (slot 10) |
| `mgFont::lineHeight`, `header` | `0x0007b5f0`, `0x0007b600` | verified | |
| `mgFont::findGlyph` | `0x0007ab70` | verified | fmt's |
| `TextWriter::TextWriter`, `~TextWriter` | `0x0007b4d0`, `0x0007b380` | verified | colours 0x0034fff0 and 0x0034ffe0 |
| `TextWriter` accessors | `0x0007b390`, `0x0007b3b0`-`0x0007b4b0`, `0x0007b540` | verified | the getters 0x0007b4c0 and 0x0006d9a0 are /OPT:ICF bodies the plan gives E04 |
| `lastTextPosition` | `0x0007abd0` | verified | |
| `alignX`, `alignY` | `0x0007abf0`, `0x0007ac30` | verified | assembly read; C division |
| `measureText` | `0x0007ac70` | verified | assembly read; wraps at the break glyph or '-'. OpenMA: a character no range holds, in a font without a default glyph, advances by the spacing (the original reads through null) |
| `measureTextWidth` | `0x0007ad70` | verified | |
| `widenAscii`, `narrowToAscii` | `0x0007ae00`, `0x0007ae40` | verified | the static buffers 0x00380850, 0x00382850 |
| `drawText` | `0x0007ae90` (named mgFont::DrawString) | verified | assembly read: lines by '\n' and the last break glyph; only lines whose top is in the clip band; the overlong-word quirks (a glyph stored before the line array, a glyph dropped after a wrap) are kept, with OpenMA's guard on the array's ends |
| `drawTextAt`, `drawTextInBox`, `drawTextFormatted` | `0x0007b2f0`, `0x0007b340`, `0x0007b280` | deviation | 0x0007b280 formats with `_vsnwprintf`; OpenMA's caller formats, the text is copied to the buffer's size |
| `drawGlyphs`, `glyphColors` | `0x0007c450` | verified | assembly read: bytes from the colour's floats 1-3 times 255 (ftol), alpha the writer's alpha times 128; the shadow first; flag 8 glyphs take their space only |

### The 2D layer

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Sprite2DLayer::Sprite2DLayer` | `0x00048990` | verified | the deques' maps (0x00047530, E04) are std::deque's |
| `Sprite2DLayer::flush` | `0x00047890` | verified | in no unit; used to free, oldest first |
| `Sprite2DMgr::Sprite2DMgr`, `~Sprite2DMgr` | `0x00048a20`, `0x00048ae0` | verified | the deques' destructors (0x0006f040, E15) are std::deque's |
| `Sprite2DMgr::attach`, `detach` | `0x00048bf0`, `0x00048e50` | verified | App::InitRenderer (MA 0x00012060) attaches once and nothing in the original detaches that attach (its process ends at XLaunchNewImage). OpenMA's soft relaunch detaches it (`App::detachRenderer`, G01) while the renderer exists, so the scene's detach (SceneMgr::Shutdown, MA 0x0004bd00) is the last one, releases the pools' meshes and deletes the singleton: before, the next boot's attach only counted and the loading screen drew with the destroyed renderer's freed meshes. |
| `Sprite2DMgr::flushAll` | `0x00048960 Sprite2DMgr::FlushAll` | verified | |
| `drawRect`, `rectVertices` | `0x00047a20 Sprite2DMgr::DrawRect` | verified | assembly read: rhw not written; the colour's alpha picks the blend |
| `drawQuad`, `quadVertices` | `0x00047c00 Sprite2DMgr::DrawQuad` | verified | assembly read: corners less 0.5f (0x002e9e64) |
| `drawRotatedQuad` | `0x00047dc0` | verified | corners from 0x00046f60 (E04, pending: unturned) |
| `drawThickLine`, `thickLineVertices` | `0x00047e40` | verified | x87: the x offset enters the corners unrounded, the y offset stored; SqrtClamped of the stored sum |
| `drawThickFrame` | `0x000480a0` | fixed | assembly read: the width stays as FILD loaded it, the half width, left, right (FILD size + stored left), top and bottom are stored floats; the first port rounded the width and kept right and bottom unrounded (equal results below 2^24) |
| `drawTexturedRect`, `texturedRectVertices`, `texturedRectState` | `0x000481e0` | verified | assembly read; the jump table 0x00048460 (modes 1 and 2) |
| `drawLine` | `0x00048470` | verified | assembly read; rhw 0 |
| `drawPolyline` | `0x000485b0` | verified | assembly read; a larger vertex group (FVF 0x29) when needed; the first vertex closes it |
| `drawFrame` | `0x00048780` | verified | returns false |
| `drawCircleSegments`, `circlePoints` | `0x00048810` | verified | x87 (assembly): step 2pi/segments (unsigned) stored; cos/sin (Math::Cos/Sin) times the radius plus the centre, rounded once; the angle stored each step; results depending on FSIN/FCOS are ulp-level |
| `drawCircle`, `circleSegments` | `0x00048e00` | verified | ftol((r - 20) * 0.1f) at least 0, plus 20 |
| `drawImage` | `0x00048c40 Sprite2DMgr::DrawImage` | fixed | assembly read: far edges (size + x) + 1.0f summed from the FILD values and stored once; the first port summed the sizes after rounding them to float (equal results below 2^24) |
| `drawTexture` | `0x00048d00` | fixed | assembly read (wave 3 merge): the texture, the source texel rectangle, the destination rectangle, the colour and the blend flag (`ret 0x14`); the UVs come from the source (texel coordinates for a linear texture, else over the texture's size) and drawTexturedRect draws over the destination. The port had taken the source as the destination and ignored the third argument |
| `0x00048cfe` | | verified | 2 bytes of padding before 0x00048d00 (not code) |
| (core) `Vec3::operator-`, `Vec3::cross` | `0x00048f40`, `0x00048f60` | verified | the negation and cross product helpers E13 and G05 call are core's Vec3 operations |

### The render helper and the procedural shapes

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `RenderHelper::RenderHelper` | `0x00048fa0` | verified | +0x30 500 |
| `attach`, `makeFixedMeshes` | `0x0004ae80`, `0x0004aa60` | verified | |
| `RenderHelper::detach` | (none) | openma | the soft relaunch's counterpart of attach (the original has no detach: its helper lives until the process ends): counted like Sprite2DMgr's (MA 0x00048e50), the last releases the seven fixed meshes and deletes the singleton (0x00352488), while the renderer exists. App::detachRenderer (G01) calls it. |
| `createMesh` | `0x00048ec0` | verified | assembly read: FVF 0x1003, type 0 |
| `makeWireCube`, `wireCubeVertices`, `wireCubeIndices` | `0x00048fd0` | deviation | assembly read (the 8 vertices of position and unnormalized normal, the 30 indices); the vertex group is made through E04's 0x000398f0 with its data, which unit E03's slot 11 cannot carry (it types the data pointer as an int) |
| `makeQuad`, `makeColorQuad`, `makePoint`, `makeLine`, `makeLines` | `0x00049670`, `0x00049790`, `0x000498b0`, `0x00049990`, `0x00049a70` | verified | assembly read; the mesh types (0, 3, 2) go to E04's 0x00039d10 directly: unit E03's slot 8 types its first argument as a name |
| `fillShapeGrid`, `shapeGridVertices` | `0x00049b20` | verified | assembly read: u = col / (float)cols, v = row / rows (FIDIV), normals times -1.0f when flipped |
| `fillShapeIndices`, `shapeGridIndices` | `0x00049c60` | verified | pseudocode read |
| `fillShape` | `0x0004a350` | verified | |
| `drawMeshAt` | `0x00049d60` | verified | assembly read |
| `fillBox`, `boxVertices`, `boxIndices` | `0x00049e60`, `0x0004a790` | verified | assembly read; the corners are core's `Obb::corners` (0x001f71e0) |
| `createColorMaterial`, `colorMaterialState` | `0x0004a250` | verified | assembly read; an inlined SetAlpha with 1/255 (0x002e97f4) |
| `setWorldFromObb`, `obbWorldMatrix` | `0x0004a3d0` | verified | |
| `drawObb` | `0x0004a490` | verified | returns true |
| `buildArrowMesh` | `0x0004a520` | verified | assembly read |
| `buildColoredArrowMesh` | `0x0004a720` | verified | 0.7f, 0.3f, 1.25f (0x002eba1c-0x002eba24), 40 sides |
| `buildShapeMesh` | `0x0004a9f0` | verified | |
| `drawArrow` | `0x0004aac0` | verified | OpenMA: no draw of a mesh that was not made |
| `buildBoxMesh`, `buildColoredBoxMesh` | `0x0004ab30`, `0x0004abb0` | verified | |
| `buildSphereMesh` | `0x0004abf0` | verified | refused at or below 0 (a NaN passes) |
| `buildCylinderMesh`, `buildColoredCylinderMesh` | `0x0004acc0`, `0x0004ae30` | verified | |
| `drawSphere` | `0x0004aea0` | verified | assembly read: at or below 0.0002f nothing, true |
| `0x0004ae79` (no Ghidra function) | | verified | NOP padding after 0x0004ae30's RET (bytes read) |
| `ProcShape`, destructors | `0x0004b400`, `0x0004af50`, `0x0004b470` | verified | |
| `ProcShapeCylinder` | `0x0004af70`, `0x0004afc0`, `0x0004b060` | verified | x87 (assembly): position x = sx*sin unrounded + cx, y and z stored before the centre; normal normalized (0x00037c50). Ulp-level (FSINCOS) |
| `ProcShapeDisc` | `0x0004b140`, `0x0004b100`, `0x0004b120`, `0x0004b190`, `0x0004b0e0` | verified | x87 (assembly): x stored before the centre, y unrounded |
| `ProcShapeCone` | `0x0004b260`, `0x0004b220`, `0x0004b240`, `0x0004b2b0`, `0x0004b360` | verified | x87 (assembly): the normal's z is the ring's unrounded length times scale z, then normalized |
| `ProcShapeSphere` | `0x0004b430`, `0x0004b410`, `0x0004b490`, `0x0004b520` | verified | x87 (assembly): v * pi (0x002eba48) |
| core `Obb` | `0x00049e50` (vtable 0x2eba14) | verified | the box's constructor; E13 calls it |

### Movies

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MovieManager::MovieManager` | `0x00206550 MovieManager::MovieManager` | deviation | assembly read: the refresh rate is DisplaySettings +0x14; Bink's sound system and memory callbacks (0x002063f0, 0x00206410) are not set: OpenMA's player needs neither |
| `MovieManager::get` | `0x00206640 MovieManager::Get` | verified | the soft relaunch destroys the manager (`MovieManager::destroy`, OpenMA, from GameMain's teardown, G01): it kept the sound manager its first Get was given, the destroyed World's, and Game::Init's Get (MA 0x000cc190) found the old manager. |
| `createBinkMovie`, `createSpriteMovie`, `unregister` | `0x00206420`, `0x00206490`, `0x00206500` | verified | |
| `MovieManager::loadDescriptor` | `0x002066b0` (named MovieDesc::Load) | deviation | the keys are read by fmt's reader in the original's order and handed to slot 1; a movie that fails to load is deleted (the original leaks it) |
| `Movie` | `0x00206800`, `0x00206810` | verified | |
| `BinkMovie::BinkMovie`, `~BinkMovie` | `0x00206a30`, `0x00207850`, `0x00207a50` | verified | |
| `BinkMovie::load` | `0x002078b0 BinkMovie::Load` | verified | the source path must exist; opened 0x41 |
| `BinkMovie::open`, `copyFormatFor` | `0x00207630 BinkMovie::Open` | deviation | assembly read: the flags, copy formats, BinkSetFrameRate(ftol(1000.0 / period), 1000) and the 29.97 fps rule (MulDiv(rate, 100, div) == 2997 with DisplaySettings +0x13, unit E03's `vsync`) as the original; the movie opens on `video::Movie` |
| `BinkMovie::setupAudioTracks` | `0x00206eb0` | verified | the track ids and mix bins per AudioType; the centre and back channels lowered unless the output is digital (SoundMgr +0x98) |
| `BinkMovie::close` | `0x00206e40` | verified | OpenMA: Bink's clock of the last update is forgotten too, so a movie opened again on the object starts from no time, as a new Bink handle does |
| `BinkMovie::fitRect` | `0x002068f0` | verified | assembly read: aspect unrounded, ftol, centred |
| `BinkMovie::play`, `pause`, `resume`, `stop`, `gotoFrame` | `0x00206b10`, `0x00206b50`, `0x00206b80`, `0x00206bb0`, `0x00206bd0` | verified | Bink's frames from 1: `gotoFrame(n)` is the player's n-1; the last frame cannot be asked for |
| getters, `setRect`, `setColor`, `setBlend`, `setSourceRect` | `0x00206830`-`0x002068b0`, `0x00206c10`, `0x00206af0`, `0x0021b0c0`, `0x00207620` | verified | |
| `0x00206c0c` | | verified | padding before 0x00206c10 (Ghidra shows 0x00206c10's body) |
| `BinkMovie::setVolume` | `0x00206c40 BinkMovie::SetVolume` | verified | MulDiv by the speech master volume, then each track's, halved |
| `BinkMovie::update` | `0x00206d90 BinkMovie::Update` | deviation | BinkWait/BinkDoFrame/BinkNextFrame are the player's `advance` on Bink's clock since the last update (`clockSeconds`; or one frame per update for the 29.97 fps rule), never back, and no time over an update in which the clock read changes; the copy into the texture (BinkCopyToBuffer) writes the picture in the texture's layout (inferred from the copy formats' names); a movie that is not looping stops at its end |
| `BinkMovie::draw` | `0x00206cd0 BinkMovie::Draw` | verified | |
| `BinkMovie::clockSeconds`, `setClockOverride` | `0x002cde80` (RADTimerRead, Bink's, which BinkWait 0x002cb180 reads) | openma | Bink's clock. The original's is the console's performance counter in whole milliseconds (QueryPerformanceCounter, kept in step with GetTickCount, never stepping back), the counter the game's `Clock::Seconds` (0x0001f070, behind FrameClock::Now 0x0001c5f0) reads too. OpenMA's is the steady clock in normal play; while the override gives a reading, that. The game screen (src/app) sets one that gives the input recorder's frame clock (`InputRecorder::frameTime`) while a recording plays back or is about to (`playbackActive`), as `game::World::tickCount` gives GetTickCount the recording's clock: a development aid, so that a playback shows the same movie frames and ends its movies at the same game frames in every run (the front end's background, FE_bkg.bik, 30 frames a second, so on BinkWait's clock, showed different frames on Vulkan and OpenGL). The original's Bink went on reading the counter during a /Si playback. |
| `SpriteMovie::SpriteMovie`, `~SpriteMovie` | `0x00207d30`, `0x002081f0`, `0x00208330` | verified | |
| `SpriteMovie::load`, `loadFrames` | `0x00208250 SpriteMovie::Load`, `0x00208080 SpriteMovie::LoadFrames`, `0x00207ce0` | verified | the frames by FindTexture (slot 16); the first frame's size unless `size` (both values, assembly) |
| `SpriteMovie::freeFrames`, `unload` | `0x00207bd0`, `0x00207e20` | verified | |
| `SpriteMovie::play` | `0x00207e40` | fixed | assembly read: the next frame one period after the game time, the float period added to the game time's double without rounding (the first port rounded the game time to float) |
| `pause`, `resume`, `stop`, `gotoFrame`, getters, `setRect`, `setSourceRect`, `setColor`, `setBlend`, `duration`, `setVolume` | `0x00207a70`-`0x00207bb0`, `0x00207df0`, `0x00207e00`, `0x00207e70`, `0x00071750` | verified | `gotoFrame` is always false |
| `SpriteMovie::update` | `0x00207fb0 SpriteMovie::Update` | verified | assembly read: on the game time 0x00364610; next = (period + now) - FMod((float)elapsed, period); frames skipped by ftol(elapsed / period) unless noskipframes |
| `SpriteMovie::draw` | `0x00207e90 SpriteMovie::Draw` | verified | assembly read: the width and height limits replace the rect's size; non-linear texture coordinates are the movie's size over the texture's |

## Not ported

| MA | What | Why |
| --- | --- | --- |
| `0x002063f0`, `0x00206410` | MovieManager::BinkAlloc/BinkFree | Bink's memory callbacks (the "Movie\Bink" heap); OpenMA's player allocates its own |
| `0x00206540` | `_STL::list::clear_2` | STLport; `std::list` |
| `0x00208350`, `0x00208430`, `0x00208440` | Bink's multi-allocation helper (sizes rounded to 32, one block) | RAD's library code compiled into .text; replaced by the video module |
| `0x002084a0` | Bink's CPUID SSE probe (0x0052a404) | RAD's library code; replaced |

## Missing (other units' work this unit waits for)

| What | Who | Effect while pending |
| --- | --- | --- |
| the sprite layers' meshes and their slots (0x00046ce0-0x00047970, mgMesh, VertexGroup, IndexList) | E04 | the 2D layer draws nothing; the render helper makes no mesh |
| textures (renderer slots 15, 16) | E04 | fonts load without pages and fail when they have any; Bink movies fail to open; sprite movies' frames do not load |
| materials (renderer slot 13) and MaterialRenderState's constructor/reset | E05 | the render helper's materials are null |
| SpriteBatch::Get, RenderHelper::Get | G01 | the singletons as they are (not made) |
| the movie's sound into the mixer (Bink's DirectSound voices, 0x002cd5a0) | audio/video | the tracks are decoded, routed and set in volume, but not played |

## Summary

The resource layer 10 rows: verified 9, deviation 1. Text tables and managers
18 rows: verified 17, deviation 1. Fonts and the text writer 15 rows:
verified 14, deviation 1. The 2D layer 20 rows: verified 17, fixed 3. The
render helper and the shapes 28 rows: verified 27, deviation 1. Movies 24
rows: verified 19, fixed 1, deviation 4. In all 115 rows: verified 103,
fixed 4, deviation 8; 4 not ported (library code), 5 missing (other units'
work).
