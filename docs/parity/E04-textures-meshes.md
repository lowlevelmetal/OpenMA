# Parity record: E04 (textures, vertex and index data, meshes)

## Scope

Unit E04 of the port plan: the texture manager (`TextureManager`, vtable
0x2ea854, 0xc bytes) and the texture (`mgD3DTexture`, vtables 0x2eadb8 and
0x2ead98, 0x4c bytes) with its loaders (PIC, TIFF, D3DX) and conversion
helpers; the vertex data (the abstract `VertexGroup` 0x2eaf54 and `VertexData`
0x2eaf9c/0x2eaf7c, 0x50 bytes); the index data (the abstract `IndexList`
0x2eb020 and `IndexData` 0x2eb090/0x2eb070, 0x2c bytes); the meshes (the
abstract `mgMeshBase` 0x2eb0c8, `mgMesh` 0x2eb168/0x2eb144 and its five
classes 0x2eb248, 0x2eb4e8, 0x2eb440, 0x2eb398, 0x2eb2f0); the mesh manager
(`MeshManager`, vtable 0x2ea198, 0x18 bytes, the "probably the mesh manager"
of vtables map 7.5); the fixed-function vertex shader reference (vtable
0x2ea868, 0x10 bytes); the 2D layer's mesh makers, mesh pool and rotated
rectangle (MA 0x00046ce0-0x00047a1c); and a material's `base_tiling` parser
(MA 0x00042370). Maps: `render.md` 6, 8.1; `census.md` 4.1-4.4, 5;
`vtables.md` 7.4, 7.5, 9; `files.md` 5.3.

Original address ranges: 0x396f0-0x39fce, 0x3ad90-0x3adfc, 0x3b420-0x3bb6b,
0x3e7d0-0x3e7d4, 0x3e820-0x3fa54, 0x40150-0x42354, 0x42370-0x42476,
0x46b90-0x47a1d, and the /OPT:ICF getters 0x6d530, 0x6d9a0, 0x70b30, 0x7b4c0,
0xc6eb0 and the static initialiser 0x234520.

Placeholder classes named (vtables map 9): 0x2ea198 `MeshManager`, 0x2ea868
`FixedFunctionShader`, 0x2eaf54 `VertexGroup`, 0x2eaf9c `VertexData`, 0x2eb020
`IndexList`, 0x2eb0c8 `mgMeshBase`, 0x2eb168 `mgMesh`, 0x2eb248
`IndexedTriangleListMesh`, 0x2eb4e8 `IndexedTriangleStripMesh`, 0x2eb440
`LineMesh`, 0x2eb398 `PointMesh`, 0x2eb2f0 `PointSpriteMesh`; the roots
0x31a834 `ResourceCache` and 0x2e97d0 `CachedResource`.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/render/ResourceCache.h/.cpp` | 113 / 71 | P | the cache root, the cached resource, the CRC registry |
| `src/engine/render/TextureManager.h/.cpp` | 69 / 125 | P | the texture manager, DumpStats |
| `src/engine/render/mgD3DTexture.h/.cpp` | 204 / 586 | M | the texture, TextureHeap, LoadMGP, TIFFLoad, the conversion helpers (P); the D3DX loader's replacement (O) |
| `src/engine/render/VertexData.h/.cpp` | 176 / 324 | P | the vertex group and vertex data, their loaders |
| `src/engine/render/IndexData.h/.cpp` | 147 / 196 | P | the index list and index data, their loaders |
| `src/engine/render/mgMesh.h/.cpp` | 336 / 618 | P | the five mesh classes, MeshHeap |
| `src/engine/render/MeshManager.h/.cpp` | 125 / 198 | P | the mesh manager |
| `src/engine/render/FixedFunctionShader.h/.cpp` | 34 / 30 | P | the fixed-function shader reference |
| `src/engine/render/SpriteMeshes.h/.cpp` | 101 / 260 | P | the 2D layer's meshes, the mesh pool, the rotated rectangle |
| `src/engine/render/BaseTiling.h/.cpp` | 26 / 31 | P | a material's base_tiling key |
| `src/engine/render/E04Pending.h/.cpp` | 106 / 114 | O | the pending stubs (PLAN 4.7) |
| `src/engine/render/RegisterE04.cpp`, `E04.regunit` | 15, 1 | O | the unit's registration (nothing to register) |
| `tests/engine/render/test_{resource_cache,meshes,textures,sprite_meshes}.cpp` | 965 | O | unit tests |
| `tests/engine/render/test_retail_textures_meshes.cpp` | 302 | O | the retail data (`OPENMA_GAME_DATA`; the device part needs a backend) |

How the port holds the D3D objects: a texture's D3D texture is an
`xgfx::Texture` the texture owns (the original's lives over its mgBitmap's
memory for a PIC file); an index buffer is an `xgfx::IndexBuffer`; vertex
data keeps the `xgfx::VertexBuffer` the vertex buffer pool gives (unit E05,
pending: until it lands vertex data has no memory, so it keeps its count,
flags and box but not its vertices). The D3D device the original reaches
globally is the `xgfx::Device` the managers are made with (the renderer's);
without one (unit tests) textures and index buffers are not made.

Calls the unit makes into other units go through `E04Pending.cpp` (below).
Where the original dereferences an object such a stub leaves null, the port
checks first; each check is marked "OpenMA" at the call.

Frame rate (PLAN 4.11): textures, vertex and index data and meshes are
drawn state without history; the meshes are drawn by the renderer in drawn
frames with the blended world matrices the scene gives (E07/E08). Nothing
here runs in game frames except loading.

## Functions

### The resource roots (foundation code ported here)

The cache and resource roots are listed as foundation code (F:fmt, F:vfs)
but no foundation module has them; every E04 class derives from them, so
the unit ports them (the classes cannot exist otherwise). Units E05 (the
material manager and materials), E06 (the text and font managers, mgFont,
TextTable) and E10 (AnimationMgr) derive from them too.

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ResourceCache` constructor, destructor | `0x001ff5d0`, `0x001ff5e0`, `0x001ff650` (deleting) | verified | the vtable only |
| `ResourceCache::load` | `0x001ff5f0` (slot 1) | verified | slot 4 makes the resource, its slot 4 loads the name; a failure is deleted (the resource's slot 0 with 1) and null returned (test `LoadMakesThenLoadsAndDeletesAFailure`) |
| `ResourceCache::findOrLoad` | `0x001ff670 ResourceCache::FindOrLoadByCrc` (slot 2) | open | listed under unit G27: called through its pending stub, so nothing is found or loaded by name (meshes, vertex and index data by name, and every texture the game finds, wait for it); the rule as read: File::GetCrc of the name (0 fails), the registry's resource for the CRC (a unique one, slot 7, cloned through slot 6; `cached` set; a new reference), else slot 1's resource filed under the CRC, its +8 set, a new reference |
| `ResourceCache::forget` | `0x001ff630` (slot 3) | verified | the resource's CRC erased from the registry; true |
| `CachedResource` constructor, destructor | `0x00026880`, `0x000268b0`, `0x00026bc0` (deleting) | verified | CRC 0, the cache, not unique; the destructor calls the cache's slot 3 with itself (OpenMA: not without a cache) |
| `CachedResource::isUnique`, `setUnique` | `0x00026910` (slot 7), `0x00026920` | verified | the byte at +0x10 |
| `resource_registry::find`, `set`, `erase` | `0x00027680`, `0x000276a0`, `0x000275a0` (the hash map's operator[] `0x00027600`) | verified | std::unordered_map (nothing iterates it); find inserts a null entry as operator[] does; set returns whether the resource is null; erase whether nothing was erased (test `TheRegistryByCrc`) |

### The texture manager and textures

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TextureManager` constructor, destructor | `0x0003b8b0`, `0x0003b910`, `0x0003b990` (deleting) | verified | the device at +4, the list at +8; the destructor deletes every texture through `0x0003abc0` (the /OPT:ICF body it shares with MaterialManager, E05's: pending, so textures still alive at shutdown are not deleted until E05 lands) |
| `TextureManager::createResource` | `0x0003ad90` (slot 4) | verified | a new texture (TextureHeap, 0x4c bytes) of the manager's device, as its resource interface |
| `TextureManager::forget`, `add` | `0x0003b860` (slot 3), `0x0003b9b0` | verified | the CRC forgotten, then the texture found in the list and erased (true when found); the texture joins the list's back when made. The list keeps each texture's resource interface beside it so that the destructor's call (after the texture's own destructor has run) compares interfaces, never casts |
| `TextureManager::dumpStats` | `0x0003b420 TextureManager::DumpStats` | verified | assembly read: Debug::Printf by default; per texture "%s, %s, %dx%d, %d, %d, %d" (name, D3DFormatToString of level 0's format (E05, pending: ""), width, height, levels, bytes, references); the totals in KB (bytes / 1024 toward zero); shared = more than one reference; the classes by level 0's format: A8R8G8B8/X8R8G8B8 32, R5G6B5 16, A1R5G5B5/X1R5G5B5 15, A4R4G4B4 12, DXT1/3/5, the rest (the linear formats) other; the reference histogram 1-9 and >= 10 (a texture with 0 references is counted in a slot the original never prints); true when any memory is used (test `DumpStatsOfNoTextures`) |
| `textureHeap`, `textureDataHeap`, `textureSlackHeap`, `mgD3DTexture::operator new` | `0x0003e820 TextureHeap::Alloc` | verified | the three heaps made on first use; the instance charged to "Texture" (the memory is the C++ allocator's) |
| `mgD3DTexture` constructor, destructor | `0x0003f370`, `0x0003f420`, `0x0003f900` (deleting), `0x0003f410` (the interface's thunk) | verified | format index 5, everything else 0; the destructor's Release, then the cache forgets it |
| `lockRect`, `unlockRect`, `getSize`, `isLinear`, `format`, `name`, `dataSize` | `0x0003ea00`, `0x0003ea50`, `0x0003ef60`, `0x0003e7d0`, `0x00031b10` (ICF, +0x34), `0x00070b30` (ICF, +0x18), `0x0003eec0` | verified | slots 1-7; without a texture lock and size fail (D3DERR_INVALIDCALL); the data size is the levels' sizes. Deviation: unlockRect calls xgfx's UnlockRect, which uploads the level (the Xbox reads texture memory directly) |
| `beforeReset`, `afterReset` | `0x00011690` (slots 11, 12; ICF `return true`) | verified | the manager's before-reset pass (`0x0003b210`, E05) calls slot 11 |
| `mgD3DTexture::create` | `0x0003e8a0 mgD3DTexture::Create` | verified | assembly read: linear for the format indices 7-11 or a side not a power of two, one level for such sizes; the format from the table 0x345c58 (fmt's `kEngineTextureFormats`) and the usage from 0x345ca4 ({0, RENDERTARGET, 0}); the OS heaps' growth moved to Data and Slack (xgfx charges nothing to them: 0 moves). OpenMA: an index outside either table fails |
| `levelCount`, `levelDesc`, `computeCompressionClass` | `0x0003eeb0`, `0x0003ef10`, `0x0003efa0` | verified | GetLevelDesc's Size is xgfx's level size in the Xbox layout; the class: 1 for A1R5G5B5 and DXT1, 4 for A4R4G4B4 and DXT2/3, 8 for A8R8G8B8 and DXT4/5 (retail check on every texture) |
| `setName` | `0x0003e790` (handed over by unit E03) | verified | the name duplicated into the Texture heap, the old one freed; true when that fails |
| `unload` | `0x0003ed80 mgD3DTexture::Release` (the interface's slot 5) | deviation | the original frees a PIC texture's bitmap (whose memory the D3D texture lives in) and releases other textures through D3D; xgfx's texture owns its memory, so the port destroys it either way; the name freed |
| `loadResource` | `0x0003f920 mgD3DTexture::Load` (the interface's slot 4) | verified | open (flags 1), PIC, else TIFF (IsTIFFStream, E01) or D3DX; after TIFF or D3DX the data size is charged to Data and the size rounded up to 4 KiB to Slack; the stream's name ("<archive>::<path>") kept, the compression class set. D3DXSetDXT3DXT5(TRUE) only names D3DX's premultiplied DXT formats: nothing to do here |
| `loadMgp` | `0x0003ea70 mgD3DTexture::LoadMGP` | deviation | the PIC bitmap read with the contiguous flag (fmt::readPic), a palettised one reported through Verify ("Image File %s is a palettized image!", line 0x136); its levels copied into an xgfx texture of the bitmap's format (mgBitmap::BuildD3DTextureHeader is fmt's `picD3DFormat`) instead of a header registered over its memory; size, levels, format index (5 when not in the table), linear for 6-11. The Data heap is charged the bitmap object and bits (0x54 + its size) as the original's allocations are and the excess over the texture's size moves to Slack (statistics only). Retail: all 1,402 .tif of Mission01 and Common load and match fmt::readPic |
| `tiffLoad` | `0x0003f590 mgD3DTexture::TIFFLoad` | verified | without options: DXT1 (power of two) or 8888, Floyd serpentine dither, mips; the dither target from the format (0x10 for 565 or DXT, 0x20 1555, 0x30 4444); swizzled when a power of two and not DXT; mips down to 4x4 (E03's 0x3e7e0); the texture of BitmapFlagsToD3DFormat; the bitmap through an A8R8G8B8 texture and D3DXLoadSurfaceFromSurface, then D3DXFilterTexture. The TIFF reader (F:fmt), the dither and the D3DX conversions are pending (below): it never succeeds yet; no retail texture is a TIFF |
| `d3dxLoad` | `0x0003f490 mgD3DTexture::D3DXLoad` | inferred | D3DXCreateTextureFromFileInMemoryEx with the defaults is replaced: a 2D DDS (fmt::readDds) keeps its size, levels and DXT format, other formats become A8R8G8B8 (swizzled for powers of two); anything else fails. As the original: true only for power-of-two sizes, the texture kept either way; an out-of-memory failure is reported (line 0x17f). No retail texture takes this path |
| `bitmapFlagsToD3DFormat` | `0x0003ee00 BitmapFlagsToD3DFormat` | verified | the flags & 0x707: 8888, 565, 1555, 4444, X888 swizzled or linear; DXT1; DXT2/3 0x0e; DXT4/5 0x0f; else -1 (test `BitmapFlagsToD3DFormat`) |
| `createTextureFromBitmap` | `0x0003ec30 CreateTextureFromBitmap` | verified | 32-bit bitmaps only; A8R8G8B8 when swizzled, else LIN_A8R8G8B8; one copy when the pitches agree, else row by row (OpenMA: xgfx uploads at the unlock) |
| `parseTextureConversionOptions` | `0x0003f070 ParseTextureConversionOptions` | verified | assembly-level masks kept (e.g. "/dt:way" is `& ~6 | 1`, "/dt:stevenson" only ORs 7); strtok on a 511-character copy; true for an unknown option (test `ConversionOptions`) |
| `reportTextureOutOfMemory` | `0x0003f020 mgD3DTexture::ReportOutOfMemory` | verified | the texture manager's memory totalled (`0x0003b240`, E05, its result dropped), then Verify("%s Ran Out Of Memory!") |

### Vertex and index data

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `VertexGroup`, `vertexGroupHeap`, `VertexData::operator new` | `0x00040150`, `0x00040160` | verified | the abstract group's destructor; the heap "GraphRend\Geometry\Vertices\VertexGroup" with flag 0x1000 |
| `VertexData` constructor, destructor | `0x000406e0`, `0x000403e0`, `0x00040770` (deleting), `0x00040480` (thunk), `0x00039fd0` (the list push), `0x00039e10` (the node erased) | verified | in the manager's list at +0x0c (the node at +0x4c); the destructor leaves the list first, then unlocks and frees the pool buffer (E05, pending) |
| `setData`, `lock`, `unlock`, `fvf`, `count`, `stride` | `0x00040300`, `0x000402a0`, `0x000402d0`, `0x0002fbb0` (ICF, +0x20), `0x000c6eb0` (ICF, +0x28), `0x0006d530` (ICF, +0x2c) | verified | the lock flag at +0x1d; the memory from the pool's Lock (pending: null); setData copies count * stride bytes between a lock and an unlock |
| `create` | `0x00040790 VertexData::Create` | verified | once; the flags, the D3D FVF (E03's FVFFlagsToD3DFVF), the stride, the count, the pool buffer (pending), the data through slot 1 (test `CreateOnceAndTheLockFlag`) |
| `strideOf` | `0x00040380 VertexData::GetStride` | verified | 12, 12, 4, 4, 4, 8/16/24/32 for the UV flags, 4 for the point size (equal to fmt's rule for every combination: test `StrideOfEveryFlagCombination`) |
| `buildBuffer`, `bounds`, `setStream` | `0x00040180 VertexData::BuildBuffer`, `0x00040340`, `0x000404a0` | fixed | x87 (assembly read in review): the box of each vertex's first three floats; the minimum is kept only when it is less than the value (FCOMP, `test ah,5; jp`) and the maximum only when it is greater (`test ah,0x41; jnz`), so an unordered pair takes the vertex's value (the port had `<=`/`>=` the other way round, which kept the old bound for a NaN; test `BuildBufferKeepsTheComparisonsNaNPolarity`) (retail: the files' boxes are the positions'); SetStreamSource(0, buffer, stride) |
| `loadBinary` | `0x00040800 VertexData::LoadBinary` | deviation | 'VERS', 'info' (version 3) whose box is kept before anything else, 'data' read into the locked buffer; the original copies the whole payload, OpenMA no more than the buffer (retail: count, flags, stride and box of all 1,613 .geomVert match fmt) |
| `loadText`, `parseFlags`, `parsePoints`, `parseNormals`, `parseUvs` | `0x000408e0 VertexData::Load`, `0x000404c0`, `0x00040500`, `0x000405a0`, `0x00040640` | verified | [vertex info] num_verts (" %i") and flags (FVF names); the parts advance the write position by 12, 12, 8 and 8 whatever the layout; uv1 for either UV flag, uv2 for FVF_UV2; true whatever happened (a second unlock when BuildBuffer fails, as the original) (tests `TextParsers`, `LoadTextAlwaysSucceeds`) |
| `loadResource` | `0x00040a80 VertexData::LoadFile` (the interface's slot 4; Ghidra's function `0x00040a7c` starts at the four `nop`s before it) | verified | open (flags 9), ChunkIO then LoadBinary, otherwise the text form from the start; the device is the manager's (+4) |
| `unload`, `cloneResource` | `0x00011690`, `0x0021cca0` (ICF) | verified | the interface's slots 5 and 6 |
| `IndexList`, `indexListHeap`, `indexDataHeap`, `IndexData::operator new` | `0x00040ba0`, `0x00040bb0` | verified | the heaps "...\Indices\IndexList" (flag 0x1000) and "...\Indices\IndexData" (made by the constructor) |
| `IndexData` constructor, destructor | `0x00040e30 IndexData::IndexData`, `0x00040ee0`, `0x00041060` (deleting), `0x00040ed0` (thunk), `0x0003a010` (the list push), `0x00039df0` (the node erased) | verified | in the manager's list at +0x10 (the node at +0x28); the destructor leaves the list, takes the bytes off the IndexData heap and releases the buffer |
| `count`, `setData`, `lock`, `unlock`, `setIndices` | `0x0002fbd0` (ICF, +0x1c), `0x00040c30`, `0x00040c60`, `0x00040c80`, `0x00040ca0` | verified | setData writes the buffer without the lock flag; SetIndices(buffer, 0) |
| `create` | `0x00040bd0 IndexData::Create` | verified | once; the count kept, then D3DDevice_CreateIndexBuffer(count * 2) (xgfx); the indices through slot 2; the bytes charged; false without a buffer (test `CreateNeedsTheDevice`) |
| `loadBinary`, `loadText`, `parseFaces`, `loadResource` | `0x00040cb0 IndexData::LoadBinary`, `0x00040f80 IndexData::Load`, `0x00040d80 IndexData::ParseFaces`, `0x00041080 IndexData::LoadFile` | verified | 'INDX', 'vidx' (u8 1), 'nidx', 'data' (bounded copy, as for vertices); [face info] num_faces (count = faces * 3), [faces] " %i, %i, %i" cut to 16 bits, its result ignored; the original's Load opens the file again by name, the port parses the bytes LoadFile read (the same file) (tests `ParseFaces`; retail: every .geomFace's count, and on a device its indices, match fmt) |

### Meshes and the mesh manager

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `mgMeshBase` | `0x00041190`, `0x000411a0` | verified | 31 slots, slot meanings from mgMesh's implementations |
| `mgMesh` constructor, destructor, `meshHeap`, `operator new` | `0x000416f0`, `0x00041610`, `0x000416d0` (deleting), `0x000416b0` (thunk), `0x0003a050` (the list push), `0x00039e10`, `0x000396f0 MeshHeap::Alloc` | verified | the manager at +0x1c (and the resource's cache), an empty name; in the manager's list at +0x14 (node +0x4c); the destructor leaves the list, then releases the vertex group, index list, material and shader |
| `init`, `clone`, `copyFrom` | `0x000411c0`, `0x00041260` (slot 1), `0x000417a0` (slot 2) | verified | assembly read (copyFrom): manager, name, the two parts; a unique material (its interface's slot 7: E05, pending, false) cloned and its own reference dropped after setting it; a shader whose slot 6 says so cloned (VertexShaderRef's is false: shared); unique when the source is (slot 30) (test `MaterialUniquenessAndCopies`) |
| `setVertexData`, `setIndexData`, `setMaterial` | `0x000412b0`, `0x000412f0`, `0x00041330` (slots 4-6) | verified | the old part released before the new one is referenced (setting the same part again releases it first, as the original); the range becomes the whole part |
| `setVertexShader` | `0x000415a0` (slot 7) | verified | assembly read: the old reference released, the new one referenced; the shader's FVF compared with the group's by an assertion the retail build reduced to the two calls. OpenMA: the original calls a reference without a shader as if it were one (`0x000359c0` leaves the out value alone); the port skips the comparison then |
| `vertexData`, `indexData`, `material`, `vertexShader`, `name`, `type` | `0x00041360`, `0x00041390`, `0x000413c0`, `0x00041500`, `0x0002fbb0` (ICF), `0x00070b30` (ICF) (slots 8-13) | verified | with a new reference; the name's text; the type at +0x18 |
| `cacheStats` (base), `updateBounds`, `bounds`, `vertexCount`, `setVertexRange`, `firstVertex`, `drawnVertexCount`, `indexCount`, `setIndexRange`, `firstIndex`, `drawnIndexCount` | `0x000413f0`, `0x00041410`, `0x00041430`, `0x00041450`, `0x00041460`, `0x0007b4c0` (ICF), `0x0006d9a0` (ICF), `0x000414a0`, `0x000414b0`, `0x000414f0`, `0x0002d810` (ICF) (slots 14-24) | verified | BuildBuffer and the box called directly on the vertex data; a range must start at 0 or more and end inside the part (test `PartsRangesAndPrimitiveCounts`) |
| `refCount`, `addRef`, `release` | `0x0003c4e0`, `0x0003c4f0`, `0x0003c500` (slots 27-29, E05's ICF thunks), `0x0003a200`, `0x0003a210`, `0x00040490` | verified | RefCountedResource's through the interface |
| `isUnique` | `0x000411f0` (slot 30), `0x000416c0` (the interface's slot 7) | verified | with a material: true with a shader or a unique material; otherwise the resource's flag |
| `bind` | `0x00041520` (slot 31) | verified | the group's D3D FVF set when there is no shader reference (and it differs); otherwise the reference's shader, its extra reference dropped, Set(current), false when it refuses; the stream; the indices when present |
| `passParams` | `0x00105c20` (ICF `return 0`), `0x0003a170` (3) (slot 33) | verified | what the renderer passes to the material's passes |
| `loadResource`, `parseIni`, `cloneResource` | `0x00041ab0 mgMesh::LoadFile`, `0x00041880 mgMesh::ParseIni`, `0x00041220` | verified | assembly read (ParseIni): the folder pushed, [mesh] name, vertices, faces, material (" \"%[^\"]"), the parts found through the manager (FindOrLoad, pending G27) and the material through the renderer's slot 14 (E05, pending), the material's uniqueness passed on, the optional shader (renderer slot 72, its reference dropped); the parts' own references dropped. Until G27 lands no .mesh loads |
| `IndexedTriangleListMesh` | `0x00041bf0`, `0x00041c20`, `0x00041df0` (deleting), `0x00041de0` (thunk), `0x00041c40`, `0x00041c70`, `0x00041e10` | verified | type 0; index count / 3; DrawIndexedVertices(TRIANGLELIST, drawn / 3 * 3, the indices SetIndices gave + first) after the shader's Apply; the D3D global 0x2756a8 (the last SetIndices' data) is the mesh's own index data, which Bind set |
| `IndexedTriangleListMesh::cacheStats` | `0x00041c90` (a body without a Ghidra function; `0x00041d90` is inside it) | inferred | assembly read: a 3-entry LRU (index, age, hits; not used for the result) and a 15-entry FIFO whose shift is a 14-byte memmove (the original's), hits / triangles into out[0], 0 into out[1]. The FIFO is uninitialised stack in the original and entries 5-14 (and half of 4) are never written by the shift; OpenMA starts them at 0xffffffff, which no 16-bit index matches (test `VertexCacheStatistics`) |
| `IndexedTriangleStripMesh` | `0x00042260`, `0x00042290`, `0x00042300` (deleting), `0x000422f0` (thunk), `0x000422b0`, `0x000422d0`, `0x00042320` | verified | type 1; counts - 2; TRIANGLESTRIP of drawn + 2 indices |
| `LineMesh` | `0x00042140`, `0x00042170`, `0x000421e0` (deleting), `0x000421d0` (thunk), `0x00042190`, `0x000421b0`, `0x00042200` | verified | type 2; index count / 2; without indices the drawn vertex count - 1, drawn as a LINESTRIP from the first vertex; with them a LINELIST |
| `PointMesh` | `0x00042090`, `0x000420c0`, `0x000420f0` (deleting), `0x000420e0` (thunk), `0x00042110` | verified | type 3; POINTLIST of the vertex range |
| `PointSpriteMesh` | `0x00041e90`, `0x00041e50`, `0x00041f10` (deleting), `0x00041e80` (thunk), `0x00041e70`, `0x00041ff0`, `0x00041f30` | verified | assembly read: type 4, +0x50 = 1.0f (slot 3 sets it; nothing reads it), the shader reference of the declaration 0x345d54 and program 0x345cb0 (renderer slot 71) held directly; Bind: c0-c3 = transpose(world * view-projection), c80 = (0.5, 1, 0, 0) (the fast setters' registers 0x60 and 0xb0), then mgMesh's Bind and the stream again; Draw: LIGHTING 0, POINTSPRITEENABLE and POINTSCALEENABLE 1, Apply, c4 = (the display height as an unsigned int to float, 0, 0, 1), POINTLIST, the two states 0 |
| `MeshManager` constructor, destructor | `0x00039e30`, `0x00039ed0`, `0x00039fb0` (deleting) | verified | device +4, materials +8, three lists; the destructor deletes the meshes, then the vertex groups, then the index lists (each leaves its list) |
| `createResource`, `createMeshOfType` | `0x00039750` (slot 4), `0x00039b30` | verified | type 0 an indexed triangle list, 1 vertex data, 2 index data; the five mesh classes by type (0x50 bytes, 0x54 the point sprites) (test `TheFiveMeshTypes`) |
| `createMesh`, `find`, `clone`, `createVertexGroup`, `createIndexList`, `findVertexData`, `findIndexData` | `0x00039d10`, `0x00039ce0`, `0x00039ca0` (a body without a Ghidra function, in no unit; renderer slot 10), `0x000398f0`, `0x00039a20 IndexList::Create`, `0x000399f0 VertexData::FindOrLoad`, `0x00039b00 IndexData::FindOrLoad` | verified | renderer slots 8-12; createMesh: Init then a reference; clone: nothing when the out value is the mesh, else a new mesh of its type copying it with a reference; a count of 0 makes no vertex group; an index list that cannot be made is released (test `TheManagerKeepsItsObjects`). OpenMA: an unknown type fails rather than going on with a null mesh |
| `deleteAllMeshes`, `deleteAllVertexData`, `deleteAllIndexData` | `0x00039dc0`, `0x00039d60`, `0x00039d90` | verified | the front deleted until the list is empty |
| `FixedFunctionShader` | `0x0003b9f0`, `0x0003ba90`, `0x0003ba70` (deleting), `0x0003baa0` (slot 4) | verified | the shader of the declaration 0x345bdc and program 0x345b38 (renderer slot 58), its creation reference dropped, FVF 0x1003; the clone copies through slot 5 (test `FixedFunctionShader`) |

### The 2D layer's meshes

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `makeSpriteQuadMesh`, `makeSolidQuadMesh` | `0x00046ce0`, `0x00046e20` | verified | assembly read: FVF 0x1029 (rhw 0, the first vertex's colour 0x0fffffff) with a BASE material (mask | 1, bits & ~2 | 1), FVF 0x29 with a SOLID one (mask | 0x11, bits & ~2 | 0x101); the indices 0 1 2 3 2 1; an indexed triangle list; the parts' references dropped. The original's are Sprite2DMgr methods reading its renderer (+4) and keeping the locked vertices in a member (+0x14, +0x0c) as scratch; the port takes the renderer |
| `makeSpritePointMesh`, `makeSpriteLineMesh`, `makeSpriteLineLoopMesh` | `0x00047180`, `0x00047260`, `0x00047350` | verified | assembly read (the first two): one vertex and the index 0 (a point mesh), two vertices and 0 1 (lines), n vertices and the pairs i, i + 1 then n - 1, 0 (lines); SOLID |
| `createSolidQuadForPool`, `createSpriteQuadForPool`, `createLineLoopForPool`, `createLineForPool` | `0x00047470`, `0x00047480`, `0x00047490` (40 segments), `0x000474a0` | verified | SpriteBatch::Get (G01) and its renderer (Sprite2DMgr+4, E06): pending, so no mesh is made yet (test `FactoriesWithoutTheSpriteManager`) |
| `rotatedRectCorners` | `0x00046f60` | verified | x87 review (assembly): the angle wrapped (Math::WrapRadians2Pi) and stored as a float; w * 0.5f kept unrounded for the centre's x and stored for the corners, h * 0.5f stored before the centre's y; per corner (w/2, -h/2), (-w/2, -h/2), (w/2, h/2), (-w/2, h/2), z 0, Math::SinCos (floats) once each, x' = (cos x - sin y) + cx and y' = (cos y + sin x) + cy at 53 bits, each rounded once when stored; ulp-level (FSINCOS) (test `RotatedRectCorners`) |
| `SpriteMeshPool::fill`, `acquire`, `recycleAll`, `releaseAll`, destructor | `0x00047690`, `0x000476e0`, `0x00047890` (in no unit, between the pool's methods), `0x00047970`, `0x00047640` | verified | two deques (ready +0, in use +0x28), the count +0x50, the factory +0x54 (its constructor is E06's `0x00048990`); acquire hands out the first ready mesh and keeps `count` ready, making new ones while the pool holds fewer than 500, otherwise taking back the oldest in use (even the one just handed out); release recycles, then releases every ready mesh (slot 29) (tests `PoolAcquireRecycleRelease`, `PoolCapOfFiveHundred`) |
| std::deque | `0x000474b0`, `0x00047530`, `0x00047612` (its catch block), `0x00045f10` (E05's pop_front) | verified | STLport's deque internals (`_M_create_nodes`, `_M_initialize_map`): std::deque, whose order is the same |

### Other

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `parseBaseTiling` | `0x00042370` | verified | the material's +0xac / +0xb0 as arguments (its caller, MA 0x00043050, is E05's material loader); WRAP 1, MIRROR 2, CLAMP 3 looked for in that order (strstr), the last found winning; the extra strstr calls whose results the original drops are left out (test `BaseTiling`) |

### OpenMA

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ResourceCache::setFileManager`, `fileManager`, the accessors | - | openma | the file layer is a singleton in the original; the renderer gives its file manager to the texture and mesh managers (`mgD3DRenderer::setFileManager`) |
| null checks marked "OpenMA" | - | openma | where a pending part is null (no pool memory, no device, no material) |

## Not functions

`0x00039b2d` (the end of 0x39b00 decompiled again with 0x39b30's switch),
`0x00039cd0` (a jump target inside 0x39ca0), `0x0003b98b`, `0x00040337`,
`0x00040338`, `0x0004033c`, `0x00040378`, `0x0004037c`, `0x00040e2f`,
`0x00041e44`, `0x00041e48`, `0x00041e4c`, `0x00047175` (padding between
functions: `nop`s and `int3`s, read in the carved bodies), `0x0003f000` (the
switch tables of 0x3efa0, data; inferred from the function's end at
0x3effb) and `0x00041d90` (inside 0x41c90). `0x0003bb60` (clears the render
state cache's singleton) and `0x00046cd0` (clears Sprite2DMgr's) run only
from exception-unwinding funclets (MA 0x00220620, 0x00220c20/0x00220c60): the
port has no exceptions.

## Reassigned

| MA | What | To |
| --- | --- | --- |
| `0x00046b90` (named VertexData::CreateBuffer), `0x00234520 StaticInit_Object_367918` | the constructor of the vertex buffer pool at 0x367918 (pages of 0x8000 bytes, blocks 0x80-0x800, a dummy stream of 0x60 bytes, the "...\Vertices\VertexData" heap) and its static initialiser; every method of the pool (`0x00045910`-`0x00046b88`) is E05's | E05 (the pool's class) |

## Missing

Calls the unit makes through `E04Pending.cpp` (the owners replace them):

| MA | What | Owner |
| --- | --- | --- |
| `0x001ff670` | ResourceCache::FindOrLoadByCrc (slot 2 of the engine's cache root): every find by name | G27 (better here: it is the root's own slot) |
| `0x00046780`, `0x00045ac0`, `0x00045a40`, `0x00046680` | the vertex buffer pool's Alloc, Lock, Unlock, Free: until they land vertex data has no memory | E05 |
| `0x0003abc0`, `0x0003b240`, `0x0003ae00` | the texture manager's delete-all (ICF with MaterialManager), memory total, D3DFormatToString | E05 |
| `0x0003cdb0` (mgMaterial) | a material's resource interface (slot 7, the unique flag): E05's material is not a CachedResource yet | E05 |
| `0x000111d0` | SpriteBatch::Get and Sprite2DMgr's renderer (+4, set by `0x00048bf0`) | G01 / E06 |
| `0x001ff9c0`, `0x00202ca0`, `0x002030d0`, `0x001fd560` | TiffReader::Load, DitherImage and its end, mgBitmap::Swizzle | F:fmt (missing from the module) |
| `0x002760fb`, `0x0027621e` | D3DXLoadSurfaceFromSurface, D3DXFilterTexture (TIFFLoad's conversions) | D3DX (replaced library; no replacement yet) |

The unit's own functions called elsewhere were stubs in E03, E08, G02, G04
and G22; they are now direct calls (the renderer's managers, its slots 8, 11
and 66, the scene's meshes, the game's meshes). The renderer's slot 8 takes
the mesh type (E03 had a name), slot 11 the data pointer (E03 had an int),
and slot 66 the printer function.

## Tests

- `test_resource_cache.cpp`: the cache's load and failure, the resource's
  flags, the registry, the pending finder.
- `test_meshes.cpp`: the stride rule, vertex data's Create, lock and
  loaders, index data's parser and Create, the manager's lists, the five
  types, the parts and ranges and the counts of each class, uniqueness and
  copies, the vertex cache statistics (the 14-byte memmove), the
  fixed-function shader.
- `test_textures.cpp`: the conversion options, BitmapFlagsToD3DFormat, the
  manager's list and a texture's defaults, DumpStats's lines, base_tiling.
- `test_sprite_meshes.cpp`: the rotated rectangle, the mesh pool and its cap.
- `test_retail_textures_meshes.cpp` (`OPENMA_GAME_DATA`): every .geomVert
  and .geomFace of Mission01 and Common through LoadBinary against fmt (count,
  flags, stride, box; the box is the positions'), every Mission01 .mesh's
  indices inside its vertices, and on a device every .tif through LoadMGP
  (size, levels, format index, linear flag, data size, compression class)
  and every Mission01 .geomFace into an index buffer.

## Summary

verified 65, fixed 1, deviation 3, inferred 2, open 1, openma 2 (74 rows;
most rows cover several functions). Of the unit's 179 functions, 170 are
ported and cited in the code (3 of them STLport's deque internals, which
std::deque replaces), 5 are no code of their own, 2 run only while unwinding
exceptions and 2 are reassigned to E05 (above; the reassignment still has to
be made in the port plan's segments). Of its 16 bodies without a Ghidra
function, 6 are ported (0x40a80, 0x41c90 and the four deleting destructors
0x41df0, 0x420f0, 0x421e0, 0x42300) and 10 are no code of their own. Ported
too: 0x39ca0, 0x39fd0, 0x3a010, 0x3a050, 0x3b9b0 and 0x47890, which are in
no unit, and the foundation's resource roots and CRC registry (14 functions)
for want of them.
