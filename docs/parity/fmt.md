# Parity record: fmt (chunk files, INI, textures, text, fonts, scene assets)

## Scope

The readers of the engine's own containers and the formats built on them, part
1 of the `fmt` module. Format notes: [chunkio](../formats/chunkio.md),
[engine-ini](../formats/engine-ini.md), [pic](../formats/pic.md),
[mgtext](../formats/mgtext.md), [mgfont](../formats/mgfont.md).

Part 2 adds the scene assets built on them: vertex and index data, meshes,
materials, scene nodes and bounding volumes, movie descriptors, roads, path
graphs, effect sequences and the mission tables. Format notes:
[geometry](../formats/geometry.md), [mesh-material](../formats/mesh-material.md),
[scene-node](../formats/scene-node.md), [mgv](../formats/mgv.md),
[road-map](../formats/road-map.md), [cfx](../formats/cfx.md),
[mission-tables](../formats/mission-tables.md).

Original ranges: mgCore `ChunkIO` `0x1ffe80`-`0x200d70`, `IniFile`
`0x1fe1e0`-`0x1ff5d0`, `mgBitmap` `0x1fb900`-`0x1fdd30`, `mgPalette`
`0x201230`-`0x2016f0`, `Swizzle.cpp` `0x201770`-`0x202190`, `TextManager` /
`TextTable` `0x21c690`-`0x21d170`, `mgFont` `0x7ab70`-`0x7c450`, and the
texture format table at `0x345c58` (read by `mgD3DTexture::LoadMGP`
`0x3ea70`). Part 2: `VertexData`/`IndexData` `0x40180`-`0x41200`, `mgMesh`
`0x41880`-`0x41ab0`, materials `0x3a090`-`0x45930`, the scene-node loaders
`0x4c5a0`-`0x5c6e0` (with `IniFile::GetFileVersion` `0x50a20`), `Path::Split`
`0x285f0`, the movie descriptors `0x2066b0`-`0x208330`, `RoadDef`
`0x11d1e0`-`0x11ff30`, `MoePathGraph` `0x21a990`-`0x21c5b0`,
`mgFX::Sequencer` loading `0x5f820`-`0x5fd70`, the campaign manager
`0x897d0`-`0x8abf0`, `0xb7b40` and `0xcb830`.

| File | Lines | Class | Notes |
| --- | --- | --- | --- |
| `src/fmt/ChunkIO.{h,cpp}` | 205 + 392 | F | MGIc reader and writer |
| `src/fmt/IniFile.{h,cpp}` | 160 + 340 | F | the engine's INI dialect |
| `src/fmt/Scan.{h,cpp}` | 60 + 405 | O | replaces the C runtime's `sscanf` |
| `src/fmt/Swizzle.{h,cpp}` | 73 + 148 | F | Swizzler masks; (un)swizzle by them |
| `src/fmt/Dxt.{h,cpp}` | 34 + 128 | O | replaces the GPU's DXT decoding |
| `src/fmt/PicImage.{h,cpp}` | 141 + 483 | M | PIC reader (F), level layout and RGBA conversion (O) |
| `src/fmt/DdsImage.{h,cpp}` | 72 + 228 | O | replaces D3DX's DDS cube map loader |
| `src/fmt/TextTable.{h,cpp}` | 73 + 144 | F | `.mgText` |
| `src/fmt/Font.{h,cpp}` | 105 + 302 | F | `.mgFont` |
| `src/fmt/EnginePath.{h,cpp}` | 39 + 86 | M | `Path::Split` (F), the tools' relative-path join (O) |
| `src/fmt/Geometry.{h,cpp}` | 108 + 255 | F | `.geomVert`, `.geomFace` |
| `src/fmt/Mesh.{h,cpp}` | 42 + 46 | F | `.mesh` |
| `src/fmt/Material.{h,cpp}` | 187 + 447 | F | `.mat` |
| `src/fmt/SceneFile.{h,cpp}` | 239 + 605 | F | `.node`, `.bv` |
| `src/fmt/MovieDesc.{h,cpp}` | 93 + 202 | F | `.mgv` |
| `src/fmt/RoadFile.{h,cpp}` | 78 + 160 | F | `.road` |
| `src/fmt/PathGraph.{h,cpp}` | 62 + 100 | F | `.map` |
| `src/fmt/EffectFile.{h,cpp}` | 99 + 166 | F | `.cfx` |
| `src/fmt/MissionTables.{h,cpp}` | 104 + 156 | F | campaign.ini, MissionTitles.txt, MissionList.ini, MissionEntryTable.ini |
| `tools/matool/cmd_{tex,text,font}.cpp` | 145 + 81 + 78 | O | tools |
| `tools/matool/cmd_{mesh,mat,node,cfx,obj}.cpp`, `GameFiles.h` | 140 + 143 + 156 + 123 + 268 + 153 | O | tools |
| `tests/fmt/*` | | O | tests |

## Functions: containers, textures, text and fonts

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `fmt::ChunkReader::open` | `0x200a00 ChunkIO::AttachStream` (`0x200a50 Open`, `0x200b30 OpenShared`) | deviation | takes the whole file as a byte span instead of a stream; any header failure reports `0x80070011` as the original does |
| `fmt::ChunkReader::readHeader` | `0x200850 ChunkIO::ReadHeader` | verified | magic before version; keeps count, +0x14 word, first chunk at 0x20 |
| `fmt::ChunkReader::readDirectory` | `0x200770 ChunkIO::ReadDirectory` | deviation | rejects a directory whose entries lie outside its blob (the original trusts it); never in retail data |
| `fmt::ChunkReader::findDirectoryEntry` | `0x200040 ChunkIO::FindDirectoryEntry` | verified | |
| `fmt::ChunkReader::findTopChunk` | `0x200090 ChunkIO::FindTopChunk` | verified | at most count + 1 headers |
| `fmt::ChunkReader::openChunk` | `0x200610 ChunkIO::OpenChunk` | verified | incl. the full-directory scan from `offset + size - 16` |
| `fmt::ChunkReader::findChunk` | `0x2003a0 ChunkIO::FindChunk` | deviation | a child of size 0 fails (`ReadFailed`) where the original loops forever |
| `fmt::ChunkReader::chunkData` | `0x2004f0 ChunkIO::ReadChunkData` | deviation | returns a view of the payload instead of copying it; a child smaller than 8 bytes fails as the original's negative-length read does |
| `fmt::ChunkReader::chunkDataSize` | `0x2005b0 ChunkIO::GetChunkDataSize` | verified | `0 - 8` with no child |
| `fmt::ChunkReader::readValue` | the callers' `ReadChunkData(&local)` | deviation | copies at most `sizeof(T)`; the original copies the whole payload over the local |
| `fmt::ChunkWriter::writeChunk` | `0x200230 ChunkIO::WriteChunk`, `0x2001d0` (start a top chunk) | verified | refuses zero tags and empty payloads |
| `fmt::ChunkWriter::endTopChunk` | `0x200120` (close a top chunk) | verified | |
| `fmt::ChunkWriter::finish` | `0x200c80` (close), `0x200900 ChunkIO::WriteHeader` | verified | no directory is written |
| `fmt::fourcc`, `fourccName`, `isChunkFile`, `listChunks` | | openma | tools and tests |
| `fmt::IniFile::parse` | `0x1ff000 IniFile::Parse`, `0x1fe390 IniFile::SplitLine` | deviation | same records, cursor and sentinel; a section header without `]` keeps its line without key or value (the original asserts, then crashes); the bytes before the buffer the original reads are taken as neither `\` nor blank |
| `fmt::IniFile::hashKey` | `0x1fe330 IniFile::HashKey` | verified | `_strlwr` then CRC-32 from `0xFFFFFFFF` |
| `fmt::IniFile::findSection` | `0x1feb80 IniFile::FindSection` | verified | a miss makes the first section current |
| `fmt::IniFile::findKey` | `0x1fe810 IniFile::FindKey` | verified | circular search; a miss leaves the cursor on the section's last line |
| `fmt::IniFile::nextKey` | `0x1fe8b0 IniFile::NextKey` | verified | |
| `fmt::IniFile::nextSection` | `0x1fe9a0` | verified | |
| `fmt::IniFile::currentSection` | `0x1fe9d0` | verified | |
| `fmt::IniFile::currentKey` | `0x1fe780` (the cursor's record) | verified | |
| `fmt::IniFile::scan` | `0x1fe930 IniFile::Scan` | verified | 0 when missing, else the scan's result (-1 for an empty value) |
| `fmt::IniFile::scanCurrent` | `0x1fe790` | deviation | a cursor line without a value gives 0 (the original passes a null string to `sscanf`) |
| `fmt::IniFile::getBool` | `0x1fe9f0 IniFile::GetBool`, `0x1fe430 IniFile::ParseBool` | deviation | an empty value tests an empty word (false); the original tests its uninitialised buffer |
| `fmt::IniFile::getInt`, `getHex`, `getFloat`, `getString`, `getQuoted`, `getVector3`, `lines`, `sectionCount` | | openma | `scan` with the formats the original's callers use; listings |
| `fmt::scanValues` / `fmt::scan` | the C runtime's `sscanf` (replaced) | inferred | the 2002 Microsoft runtime's documented behaviour: 32-bit integer accumulation, `0x` for `%x`, decimal floats rounded once, -1 on input failure before the first conversion |
| `fmt::Swizzler::Swizzler` | `0x201770` Swizzler ctor (`0x1fc600`, mgBitmap's copy) | verified | |
| `fmt::Swizzler::swizzleU`, `swizzleV`, `swizzleW` | `0x2017f0`, `0x201820` | verified | W by the same rule (inferred) |
| `fmt::unswizzle`, `fmt::swizzle` | the GPU's swizzled addressing | inferred | texel (x, y) at `U(x) | V(y)` with the Swizzler's masks; checked on the 31 retail swizzled mip chains (level 1 vs a box filter of level 0: 0.4 of 255 on average) |
| `fmt::swizzledChainSize` | | openma | levels back to back, verified on the data |
| `fmt::cubeFaceOffset`, `unswizzleCube` | | inferred | faces padded to 128 bytes (XDK); no retail swizzled cube map exists |
| `fmt::decodeDxt`, `decodeDxtBlock`, `dxtSurfaceSize` | the NV2A's DXT decoding (replaced) | inferred | BC1/2/3; rounding of the interpolants is OpenMA's |
| `fmt::readPic(span)` | `0x1fd820 mgBitmap::LoadMGP` | verified | |
| `fmt::readPic(ChunkReader&)` | `0x1fd2c0 mgBitmap::ReadMGP` | deviation | same chunk order and version rules; fails on a height of 0 (the original divides by it), more than 32 levels, flag 0x20 (caller memory), and a palette asked for a bitmap that is not P8 (the original has no palette to fill) |
| `allocate` (PicImage.cpp) | `0x1fcf90 mgBitmap::Allocate` | verified | pitch, bpp, size, mip tail, levels; the memory itself is a `std::vector` |
| re-pitch path in `readPic` | `0x1fc670` | verified | rows of `size / height` bytes onto a 64-byte pitch, padding zeroed |
| `fmt::readPalette` | `0x201650 mgPalette::ReadChunk`, `0x2012f0` (allocate entries) | deviation | copies only the entries that fit |
| `fmt::picD3DFormat` | `0x1fbd10` | verified | |
| `fmt::engineTextureFormat` | the lookup in `0x3ea70 mgD3DTexture::LoadMGP`, table `0x345c58` | verified | table bytes checked |
| `fmt::picD3DHeader` | `0x1fca90 mgBitmap::BuildD3DTextureHeader` | verified | |
| `log2OfPowerOfTwo` (PicImage.cpp) | `0x1f5bc0 Math::Log2OfPowerOfTwo` | verified | |
| `fmt::picLevels`, `picLevelData`, `decodePicLevel`, `picPixelsToRgba`, `picBytesPerPixel`, `picFormatName` | the GPU's reading of the texture (replaced) | inferred | level layout verified on all 1,982 retail textures; 4- and 5-bit channels widened by replication |
| `fmt::readDds`, `decodeDdsSurface`, `ddsFormatName` | D3DX `D3DXCreateCubeTextureFromFileInMemoryEx` in `0x343d0 LoadCubeTextureFromFile` (replaced) | inferred | the DDS layout; the 128x126 cube map is decoded as stored |
| `fmt::TextTable::load` | `0x21cf80 TextTable::Load` | deviation | rejects counts, offsets and strings outside the payload; copies the strings |
| `fmt::TextTable::find` | `0x21ccf0 TextTable::Find` | verified | id range check, then the map |
| `fmt::TextManager::getString` | `0x21c700 TextManager::GetString` | verified | tables in load order, `L"NULL"` |
| `fmt::TextManager::addTable` | `0x21c900 TextManager::LoadTable` (the append) | verified | the path `Text\<Language>\<file>` and the resource manager are the caller's |
| `fmt::utf16ToUtf8`, `TextTable::entries` | | openma | |
| `fmt::Font::load` | `0x7c260 mgFont::Load` | verified | binary first, then INI; default glyph then break glyph |
| `fmt::Font::loadBinary` | `0x7b760 mgFont::LoadBinary` | deviation | short `rngs`/`glph` chunks rejected; the name is NUL-terminated; pages named, not loaded |
| `fmt::Font::loadIni` | `0x7c060 mgFont::LoadIni`, `0x7bca0 ParseHeader`, `0x7bb40 ParseGlyphRanges`, `0x7bbc0 ParseGlyphData`, `0x7ba40 ParseIni` | deviation | same keys, order, scans and range checks; unset values are 0; FontName keeps 63 characters; pages named, not loaded |
| `fmt::Font::allocate` | `0x7b620` | verified | |
| `fmt::Font::findGlyph` | `0x7ab70` | deviation | a range pointing past the glyphs gives the default glyph (the original reads past its array) |

## Functions: scene assets

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `fmt::splitPath` | `0x285f0 Path::Split` (with the C runtime's `_splitpath`, replaced) | verified | `/` to `\`; `_splitpath` by its documented behaviour |
| `fmt::cSplitPath` | the C runtime's `_splitpath` (replaced), called directly by `0x207160` and `0xb7b40` | inferred | its documented behaviour: `\` and `/` both end the directory and are kept |
| `fmt::joinPath`, `directoryOf` | | openma | the tools' and tests' join of relative names; `.` and `..` collapsed (inferred; the engine's rule is the file layer's, `0x28720 Path::MakeAbsolute`) |
| `fmt::vertexStride` | `0x40380 VertexData::GetStride` | verified | UVn = n sets |
| `fmt::parseFvfFlags` | `0x33b80 ParseFVFFlagsString` | verified | `strstr` per name |
| `fmt::d3dFvf` | `0x33b20 FVFFlagsToD3DFVF` | verified | |
| `fmt::vertexLayout` | the D3DFVF vertex layout | inferred | D3D FVF order; retail files use only position, normal and texture sets |
| `fmt::fvfFlagsName`, `VertexData::floatAt` | | openma | |
| `fmt::readGeomVert` | `0x40a7c VertexData::LoadFile` (binary branch), `0x40800 VertexData::LoadBinary`, `0x40790 VertexData::Create` | deviation | bytes in; refuses an `info` under 36 bytes and a `data` payload other than count x stride (the original copies it over or short of its buffer); a non-chunk file fails instead of falling back to the text form |
| `fmt::readGeomFace` | `0x41080 IndexData::LoadFile` (binary branch), `0x40cb0 IndexData::LoadBinary`, `0x40bd0 IndexData::Create` | deviation | as for vertices |
| `fmt::readMesh(IniFile&)` | `0x41880 mgMesh::ParseIni` | verified | the key reads in order; loading the parts is the caller's |
| `fmt::readMesh(span)` | `0x41ab0 mgMesh::LoadFile` | deviation | bytes in; the folder push is the caller's |
| `fmt::readMaterial(IniFile&)` | `0x3aa70 MaterialManager::LoadMaterialFile`, `0x3a7f0 MaterialFactory::CreateFromIni`, `0x3cf40 mgMaterial::Load` | verified | exact type compare, version rules, required keys; textures named, not loaded |
| `IniFile::getFileVersion`, the file version in `readMaterial`, `fileVersionOf` (SceneFile.cpp) | `0x50a20 IniFile::GetFileVersion` | verified | 1.0 without `[fileinfo]`, 0 without `file_version` |
| `parseDiffuse` (Material.cpp) | `0x3c970 mgMaterial::ParseDiffuse`, `0x3c5c0`, `0x3c610` | verified | low bytes; * 1/255 and * 1/510 as float constants, double intermediates (x87 PC=53) |
| `parseSpecular` | `0x3ca30 mgMaterial::ParseSpecular`, `0x3c660` | verified | byte * strength * 1/255 in that order |
| `parseTwoSided` | `0x3cb00 mgMaterial::ParseTwoSided` | verified | |
| `parseShading` | `0x3cb60 mgMaterial::ParseShading` | verified | incl. `correct_shading` |
| `parseBlending` | `0x3cc40 mgMaterial::ParseBlending` | verified | the bit operations; opacity required |
| `parseTiling` | `0x3fbe0 BaseMaterial::ParseTiling`, `0x433d0`, `0x42370` | verified | later names win |
| `parseMipmapping`, `parseParams` | `0x40070` (BASE), `0x44e80` + `0x44db0` (DETAIL), `0x445a0` + `0x444b0` (DETAIL_BLENDED), `0x43d80` (BUMP), `0x43510` (ENV), `0x43050` (ANIMATED), `0x71750` (SOLID, internal) | verified | textures named, not loaded; ANIMATED's random draws are recorded (`animRateScanned`, `animRandomStartScanned`) for the runtime to make |
| `MaterialDesc`, `MaterialRenderState` defaults | ctors `0x3cdb0`, `0x3d530`, `0x3d550`, `0x3fa60`, `0x44e00`, `0x448a0`, `0x43ba0`, `0x432b0`, `0x42e60`, `0x458d0` | verified | DETAIL_BLENDED's passes are 1 (the Xbox has pixel shaders; the 4-pass fallback is the renderer's) |
| `fmt::MaterialRenderState::setAlpha` | `0x3c330 RenderState::SetAlpha` | verified | |
| `fmt::MaterialDesc::animFrame` | the frame loop of `0x43050` | verified | `"%s %02d%s"` without the folder |
| `fmt::MaterialDesc::animFrames` | the frame loop of `0x43050` | deviation | lists at most 4096 names (`kMaxListedAnimFrames`; retail asks for 64 at most); the original tries every number up to `animMaxFrameNum` |
| `fmt::textureAlphaBits` | `0x3efa0` | verified | linear formats count 0 |
| `fmt::applyPostLoad` | `0x3fd20`, `0x43640`, `0x444a0` | verified | |
| `ma::ftolU32` (core/X87.h, shared with the other modules) | `0x1d0a50 _ftol` (C runtime, replaced) | inferred | truncation; NaN and overflow give the integer indefinite |
| `fmt::materialTypeName` | | openma | |
| `fmt::readNodeFile` | `0x50ae0 SceneNodeFactory::LoadNodeFile` | deviation | bytes in, the `.bv` bytes from the caller; `child` files left pending |
| `fmt::loadNodeTree` | `0x50ae0`, recursively through `0x4cef0` | deviation | files through a `NodeSource`; child files nested deeper than 64, or naming a file being loaded above them, fail (the original recurses without limit); a `.bv` that exists but does not open fails the file as in the original (review fix: it was ignored) |
| `NodeReader::createAndLoad` | `0x50a80 SceneNodeFactory::CreateAndLoad` | verified | |
| `NodeReader::createByTypeName` | `0x506b0 SceneNodeFactory::CreateByTypeName` | verified | next section, `_stricmp`, 3DOBJECT default, light types |
| `NodeReader::load` | `0x4c5a0 SceneNode::Load` | verified | PostLoad (bounds from meshes, bone binding) is the runtime's |
| `NodeReader::loadTransform` | `0x4e780 SceneNode::LoadTransform` | verified | name from the section, CRC without case |
| `NodeReader::loadMeshes` | `0x554d0 Object3D::LoadMeshes` | verified | mesh loads are the caller's; the shadow twin through the source |
| `NodeReader::loadAnimNode` | `0x53c30 AnimNode::LoadExtra`, `0x52230 LoadSkeleton`, `0x53610 LoadAnimations` | verified | skeleton and animations named, not loaded |
| `NodeReader::loadAnimation` | `0x58f00`, `0x58d30`, `0x58b80`, `0x58b30`, defaults `0x58c00` | verified | |
| `NodeReader::loadLight` | `0x5bd40 LightNode::LoadExtra`, `0x57250`, `0x575c0`, `0x5bea0 SetOn` | verified | |
| `NodeReader::loadGlow` | `0x5c4f0 LightGlow::Load`, defaults `0x5c080` | verified | the glow's texture and material are the renderer's |
| `NodeReader::loadLightmap` | `0x5b680 LightNode::LoadLightmapParams` | verified | alpha bytes without a defined value are `nullopt` (without a glow the original stores the top byte of its IniFile pointer argument) |
| SwitchLOD keys in `loadExtra` | `0x57d80 SwitchLODNode::LoadExtra`, defaults `0x57de0` | verified | |
| `NodeReader::loadChildren` | `0x4cef0 SceneNode::LoadChildren` | verified | `child` lines, then the next sections |
| `fmt::readNodeBounds` | `0x4cff0 SceneNode::LoadBoundingVolume`, `0x4db60 ParseBoundingVolume` | verified | all volumes or none |
| `parseVolume` (SceneFile.cpp) | `0x4db60` (strtok), `0x4d110 Volume::ParseSphere`, `0x4d9c0 Volume::ParseOBB` | deviation | a kind with nothing after it scans nothing (the original scans what its buffer held) |
| `fmt::NodeTransform::hasRotation` | the `> 0.0002f` test of `0x4e780` | verified | |
| `fmt::LightDesc::innerAngleRadians`, `outerAngleRadians` | the multiply in `0x575c0` | verified | |
| `fmt::nodeTypeName`, `forEachNode` | | openma | |
| `fmt::readMovieDesc(IniFile&)` | `0x2066b0 MovieDesc::Load` | verified | |
| `loadBink` (MovieDesc.cpp) | `0x2078b0 BinkMovie::Load` | verified | the file's existence and opening are the caller's |
| `fmt::MovieDesc::sourcePath` | `0x207160 MovieDesc::BuildSourcePath` | fixed | the display rate and language are parameters; `_splitpath` on the value as written (review fix: it went through `Path::Split`, which turns `/` into `\`) |
| `parseImageType`, `parseAudioType` | `0x207310`, `0x207490` | verified | |
| `parseFrameRate`, `parseFrameTime` | `0x2069a0`, `0x2069f0`, `0x207c50`, `0x207ca0` | verified | `1.0f / fps`, `ms * 0.001f` |
| `loadSprite` | `0x208250 SpriteMovie::Load`, `0x208080 LoadFrames`, `0x207ce0 ParseSize` | verified | frame textures named |
| `fmt::readMovieDesc(span)` | | deviation | bytes in (`IniFile::Load` and the folder push are the caller's) |
| `fmt::readRoadFile` | `0x11ff30 RoadDef::Load` | deviation | a missing `[attachments]` `nPoints` reads none (the original's count is uninitialised); an `nPoints` above the file's line count fails (the original pushes that many rays, repeating the last); a missing `model` key fails (the original reads through a null pointer) |
| `fmt::readRoadsSection` | `0x11faa0 RoadDef::ParseRoadsSection` | verified | an error empties the points (readRoadFile; the function itself leaves those read so far and says why); public for the game part (unit G13's `parseRoadNodes`) |
| `parseType`, `parseFlags` | `0x11d590`, `0x11d1e0` | verified | |
| `fmt::RoadFile::modelPath` | `0x11e890 RoadDef::ReadModelPath` | fixed | the rain test is a parameter; an empty value gives an empty path (review fix: it gave the folder) |
| `fmt::readPathGraph` | `0x21ae50 MoePathGraph::Load`, `0x21a990 ReadQuadrants`, `0x21aca0 ReadNodes` | verified | ids not linked (the runtime's) |
| `readNode`, `readQuadrant` (PathGraph.cpp) | `0x21b820 MoePathNode::Read`, `0x21c5b0` | verified | |
| `fmt::readCfx` | `0x5fd70 mgFX::Sequencer::Load`, `0x5f820 LoadChunk` | deviation | a wrong version fails with a reason (the original returns quietly); an empty string chunk or a track under 4 bytes is refused (the original loops or over-reads); a chunk running past the end stops the read (`truncated`) |
| `fmt::cfxChunkName` | | openma | |
| `fmt::Campaign::read` | `0x898c0 MACampaignManager::ReadState` | verified | |
| `fmt::Campaign::advance` | `0x897d0 MACampaignManager::AdvanceState` | verified | |
| `fmt::Campaign::evaluate` | `0x89b40 MACampaignManager::EvaluateState` | verified | the file is the caller's |
| `fmt::Campaign::chain` | | openma | |
| `fmt::readMissionTitles` | `0x8abf0 MACampaignManager::LoadMissionTitles` | verified | |
| `fmt::readMissionList` | `0xb7b40 MAComponentCycleMission::Initialize` (the INI part) | verified | the `D:\Missions\*.wdf` scan is the front end's |
| `fmt::readMissionEntryTable` | `0xcb830 MPMissionTable::Load` | verified | |

## Missing

| MA | What porting it needs |
| --- | --- |
| `0x1ff510 IniFile::Load` | the file layer (vfs): it opens the file through StreamIO and calls Parse |
| `0x1feeb0 IniFile::IniFile`, `0x1fed70` (the `__StartOfFile__`/`__EndOfFile__` records of an empty file), `0x1fecb0` (clear), `0x1fef70` dtor, `0x1fe670`, `0x1fe740 DupString`, `0x1fec70` | not needed as such: memory management of the records, replaced by `std::vector`; the start record matters only to the writer |
| `0x1ff340 AddSection`, `0x1ff420 AddLine`, `0x1febe0 Save`, `0x1fea50 WriteTo`, `0x1fe490`, `0x1fe520` | the writer; the game writes no INI asset (only tools would) |
| `0x1fe1e0`, `0x1fe2a0` | BMP load/save wrappers (`WinBMP`), not IniFile code; the BMP path is unused by retail data |
| `0x1ffe80 ChunkIO::ChunkIO`, `0x200ce0` dtor, `0x200d30`, `0x200d50`, `0x200d60`, `0x200bd0` (open mode) | replaced by the span-based reader |
| `0x200720 WriteDirectory`, `0x1fff50`, `0x1fffe0`, `0x200380` | the writer's directory mode; nothing writes one |
| `0x1fb980 mgBitmap::WriteMGP` | a PIC writer, for tools |
| `0x1fd560 mgBitmap::Swizzle`, `0x201950 Swizzle16Bit`, `0x201a70 Swizzle32Bit`, `0x202190 SwizzleRect` and `0x201850`-`0x202050` | the TIFF import path (swizzling converted images in place); retail textures are already swizzled |
| `0x1fcbe0`, `0x1fbdd0`-`0x1fc5a0` | per-format pixel accessors of `mgBitmap` (vtables), needed by the terrain code that reads the embedded bitmaps |
| `0x201230`-`0x2016f0` (rest of `mgPalette`) | palette construction and lookup, with the terrain bitmaps |
| `0x7c370` | opening a font by path with its folder pushed as the current directory: the vfs and the font manager |
| `0x7ae90 mgFont::DrawString` and `0x7abd0`-`0x7b540` | text layout and drawing: the renderer and UI work |
| `0x7b570 mgFont::mgFont`, `0x7b710` dtor, `0x7b5f0`-`0x7b6a0` | construction and release; replaced by the class's own members |
| `0x21cb90 FontManager::LoadFont`, `0x21c740`-`0x21cb70` | the text and font managers' resource handling (`Fonts\<Language>\`), with the resource manager |
| `0x408e0 VertexData::Load`, `0x404c0`, `0x40500`, `0x405a0`, `0x40640`, `0x40f80 IndexData::Load`, `0x40d80` | the text forms of vertex and index data; no retail file uses them |
| `0x40180`, `0x40790`/`0x40bd0` (buffers), the `FindOrLoad` caches | the renderer: vertex and index buffers, resource caching by name |
| `0x41e10`-`0x42320` (mgMesh drawing) | the renderer |
| `0x3c750 SetupLighting`, `0x3cea0 SetupPass`, `0x3d160 MaterialRenderState::Apply`, `0x3d570 Merge`, the per-type passes (`0x3ffe0`, `0x42510`-`0x42980`, `0x43750`, `0x43ee0`, `0x450c0`-`0x45640`, ...), `0x44820` and the pixel shaders | the renderer; the render-state bits they read are documented in mesh-material.md |
| `0x54ce0 Object3D::PostLoad`, `0x53df0` (bone binding), `0x57bd0 BuildThresholds`, the node runtime | the scene port (scene.md 4) |
| SphereVolume, OBBVolume, CompoundVolume (`0x31a620`-`0x31a650` vtables) | the scene and math port |
| `0x207630 BinkMovie::Open` and the movie runtime (`0x206830`-`0x208080`) | the video module |
| `0x120270 RoadDef::GetCached`, MARoad (`0x11ea60`, `0x1203f0`) | the game port |
| `0x21b6d0`, `0x21c510` (linking ids), `0x219e70 Save`, `0x21b3d0 MoePathNode::Write`, `0x21c300` (quadrant write) | the AI port; the writers are editor code |
| `mgFX::Sequencer` runtime (`0x5cef0`-`0x5fee0` but the loader) | the effects port (fx.md 4) |
| `0x89d60 OnMissionEnd`, `0x8b060`, `0x8aa40` and the profile code | the front end |

## Summary

Containers, textures, text and fonts: verified 30, fixed 0, deviation 14,
inferred 6, open 0, openma 4. Scene assets: verified 49, fixed 2, deviation
10, inferred 3, open 0, openma 6. All: verified 79, fixed 2, deviation 24,
inferred 9, open 0, openma 10. Every deviation takes bytes instead of a file
or refuses malformed data the original would mishandle; none changes what
the retail files give.
