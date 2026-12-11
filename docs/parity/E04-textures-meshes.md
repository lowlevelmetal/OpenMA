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
rectangle (MA 0x00046ce0-0x00047a1c); a material's `base_tiling` parser
(MA 0x00042370); and, moved here from unit E05 after wave 3 (the two units'
records each handed them to the other), the vertex buffer pool
(`VertexBufferPool`, the static object 0x367918, 0x98 bytes: MA
0x00045a00-0x00046b88, its constructor MA 0x00046b90 and static
initialiser MA 0x00234520) and the texture manager's Find, CreateTexture,
CreateRenderTarget, before-reset pass and memory total (MA
0x0003b0e0-0x0003b415). Maps: `render.md` 6, 8.1; `census.md` 4.1-4.4, 5;
`vtables.md` 7.4, 7.5, 9; `files.md` 5.3.

Original address ranges: 0x396f0-0x3a082, 0x3ad90-0x3adfc, 0x3b0e0-0x3bb6b,
0x3e790-0x3e7d4, 0x3e820-0x3fa54, 0x40150-0x42354, 0x42370-0x42476,
0x45a00-0x46cdb, 0x46f60-0x47173, 0x47470-0x47a1d, and the /OPT:ICF getters
0x6d530, 0x6d9a0, 0x70b30, 0x7b4c0, 0xc6eb0 and the static initialiser
0x234520 (217 functions in the plan's list after the move).

Placeholder classes named (vtables map 9): 0x2ea198 `MeshManager`, 0x2ea868
`FixedFunctionShader`, 0x2eaf54 `VertexGroup`, 0x2eaf9c `VertexData`, 0x2eb020
`IndexList`, 0x2eb0c8 `mgMeshBase`, 0x2eb168 `mgMesh`, 0x2eb248
`IndexedTriangleListMesh`, 0x2eb4e8 `IndexedTriangleStripMesh`, 0x2eb440
`LineMesh`, 0x2eb398 `PointMesh`, 0x2eb2f0 `PointSpriteMesh`; the roots
0x31a834 `ResourceCache` and 0x2e97d0 `CachedResource`.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/core/ResourceCache.h/.cpp` | 126 / 129 | P | the cache root, the cached resource, the CRC registry, File::GetCrc (merged with unit E05's copy at the wave 3 merge: E04's names, E05's FindOrLoadByCrc and File::GetCrc) |
| `src/engine/render/TextureManager.h/.cpp` | 95 / 273 | P | the texture manager: Find, CreateTexture, CreateRenderTarget, the before-reset pass, the memory total, DumpStats |
| `src/engine/render/mgD3DTexture.h/.cpp` | 204 / 586 | M | the texture, TextureHeap, LoadMGP, TIFFLoad, the conversion helpers (P); the D3DX loader's replacement (O) |
| `src/engine/render/VertexData.h/.cpp` | 177 / 329 | P | the vertex group and vertex data, their loaders |
| `src/engine/render/VertexBufferPool.h/.cpp` | 242 / 428 | M | the vertex buffer pool (P); xgfx's copies of its blocks, the contiguous memory and the OS heap's charges (O) |
| `src/engine/render/IndexData.h/.cpp` | 147 / 196 | P | the index list and index data, their loaders |
| `src/engine/render/mgMesh.h/.cpp` | 343 / 623 | P | the five mesh classes, MeshHeap |
| `src/engine/render/MeshManager.h/.cpp` | 125 / 198 | P | the mesh manager |
| `src/engine/render/FixedFunctionShader.h/.cpp` | 34 / 30 | P | the fixed-function shader reference |
| `src/engine/render/SpriteMeshes.h/.cpp` | 101 / 260 | P | the 2D layer's meshes, the mesh pool, the rotated rectangle |
| `src/engine/render/BaseTiling.h/.cpp` | 26 / 31 | P | a material's base_tiling key |
| `src/engine/render/E04Pending.h/.cpp` | 54 / 44 | O | the pending stubs (PLAN 4.7) |
| `src/engine/render/RegisterE04.cpp`, `E04.regunit` | 17, 1 | O | the unit's registration (static initialiser slot 33, the pool) |
| `tests/engine/render/test_{resource_cache,meshes,textures,sprite_meshes,vertex_buffer_pool}.cpp` | 1286 | O | unit tests |
| `tests/engine/render/test_retail_textures_meshes.cpp` | 404 | O | the retail data (`OPENMA_GAME_DATA`; the device part needs a backend) |

How the port holds the D3D objects: a texture's D3D texture is an
`xgfx::Texture` the texture owns (the original's lives over its mgBitmap's
memory for a PIC file); an index buffer is an `xgfx::IndexBuffer`; vertex
data keeps a buffer of the vertex buffer pool, a D3DVertexBuffer header over
a block of the pool's contiguous memory: the block holds the vertices (as
on the Xbox, whose GPU reads it) and xgfx draws from an `xgfx::VertexBuffer`
copy of it, made when it is first needed and refilled at every unlock. The
D3D device the original reaches globally is the `xgfx::Device` the managers
are made with (the renderer's; the pool uses the global one); without one
(unit tests) textures, index buffers and the copies are not made, and the
blocks still hold the vertices.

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
| `ResourceCache::findOrLoad` | `0x001ff670 ResourceCache::FindOrLoadByCrc` (slot 2) | verified | ported by unit E05 (see docs/parity/E05-materials.md) and kept at the wave 3 merge: File::GetCrc of the name (0 fails), the registry's resource for the CRC (a unique one, slot 7, cloned through slot 6; `cached` set; a new reference), else slot 1's resource filed under the CRC, its +8 set, a new reference. OpenMA: a failed clone returns null |
| `ResourceCache::forget` | `0x001ff630` (slot 3) | verified | the resource's CRC erased from the registry; true |
| `CachedResource` constructor, destructor | `0x00026880`, `0x000268b0`, `0x00026bc0` (deleting) | verified | CRC 0, the cache, not unique; the destructor calls the cache's slot 3 with itself (OpenMA: not without a cache) |
| `CachedResource::isUnique`, `setUnique` | `0x00026910` (slot 7), `0x00026920` | verified | the byte at +0x10 |
| `resource_registry::find`, `set`, `erase`, `clear` | `0x00027680`, `0x000276a0`, `0x000275a0`, `0x00027510` (the map's operator[] `0x00027600`) | verified | std::map (nothing iterates it); find inserts a null entry as operator[] does; set returns whether the resource is null; erase whether nothing was erased (test `TheRegistryByCrc`) |

### The texture manager and textures

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TextureManager` constructor, destructor | `0x0003b8b0`, `0x0003b910`, `0x0003b990` (deleting) | verified | the device at +4, the list at +8; the destructor deletes every texture through `0x0003abc0` (the /OPT:ICF body it shares with MaterialManager::DeleteAll): the front deleted until the list is empty |
| `TextureManager::createResource` | `0x0003ad90` (slot 4) | verified | a new texture (TextureHeap, 0x4c bytes) of the manager's device, as its resource interface |
| `TextureManager::forget`, `add` | `0x0003b860` (slot 3), `0x0003b9b0` | verified | the CRC forgotten, then the texture found in the list and erased (true when found); the texture joins the list's back when made. The list keeps each texture's resource interface beside it so that the destructor's call (after the texture's own destructor has run) compares interfaces, never casts |
| `TextureManager::dumpStats` | `0x0003b420 TextureManager::DumpStats` | verified | assembly read: Debug::Printf by default; per texture "%s, %s, %dx%d, %d, %d, %d" (name, D3DFormatToString of level 0's format (`0x0003ae00`, unit E05's), width, height, levels, bytes, references); the totals in KB (bytes / 1024 toward zero); shared = more than one reference; the classes by level 0's format: A8R8G8B8/X8R8G8B8 32, R5G6B5 16, A1R5G5B5/X1R5G5B5 15, A4R4G4B4 12, DXT1/3/5, the rest (the linear formats) other; the reference histogram 1-9 and >= 10 (a texture with 0 references is counted in a slot the original never prints); true when any memory is used (test `DumpStatsOfNoTextures`) |
| `TextureManager::find` | `0x0003b0e0 TextureManager::Find` (renderer slot 16, `0x00033ae0`) | verified | assembly read: FrameHashTable::Get around the work (once for an empty name, which returns true and leaves `out` alone); FindOrLoadByCrc (slot 2, type 0); when it gives nothing, _splitpath of the name, its extension compared with _stricmp to ".mgp" (then ".tif") and the other made with _makepath, FindOrLoadByCrc again (any other extension fails); the texture is the interface's object (address less 4), with the finder's reference only; false when neither loads, `out` untouched (test `TheManagerWithoutADevice`; retail: a Mission01 .tif found by its .MGP name and shared with its own name). OpenMA: a null name is taken as an empty one |
| `TextureManager::createTexture` | `0x0003b300 TextureManager::CreateTexture` (renderer slot 15 `0x00033af0` with usage 0; MipLevelDebug `0x00039490`) | verified | assembly read: more than one level and a side not a power of two (the 32-bit `x & (x - 1)`): one level; slot 4 (null name, type 0); when it makes nothing, the list walked (a count the retail build dropped) and the memory totalled (dropped), false; mgD3DTexture::Create(w, h, levels, format, usage, 0); made: slot 9 (a reference) into `out`, true; not: the interface's slot 0 with 1 (deleted), false, `out` untouched (retail: 64x48 with 3 levels is one linear level) |
| `TextureManager::createRenderTarget` | `0x0003b3b0 TextureManager::CreateRenderTarget` (renderer slot 61, `0x00034030`) | verified | assembly read: (width, height, linear, out); Renderer::Instance's display settings (slot 3, made by `0x000336b0`): depth mode 1 (16-bit) R5G6B5 (format index 3, linear 9), otherwise X8R8G8B8 (1, linear 7); CreateTexture with one level and usage index 1 (RENDERTARGET) (retail: formats 1 and 7). Fixed in passing: unit E03's slot 61 took (size, alpha, a3) and unit E05's InternalMaterial::SetTexture (`0x0003a4e0`, which passes the source's width, height and 0) passed (width, height != 0, 0); both now pass (width, height, linear) |
| `TextureManager::beforeReset` | `0x0003b210` (renderer slot 2, `0x00034af0`) | verified | every texture's slot 11 in list order, the answers ANDed without stopping (the textures' `0x00011690` answers true) |
| `TextureManager::memoryUsed` | `0x0003b240` (CreateTexture, ReportOutOfMemory `0x0003f020`) | verified | assembly read: per texture 0x20 plus the sizes of the levels (GetLevelCount) whose GetLevelDesc succeeds, then level 0's description asked once more (dropped); both callers drop the result (test: 0x20 for a texture without memory; retail: with its levels') |
| `textureHeap`, `textureDataHeap`, `textureSlackHeap`, `mgD3DTexture::operator new` | `0x0003e820 TextureHeap::Alloc` | verified | the three heaps made on first use; the instance charged to "Texture" (the memory is the C++ allocator's) |
| `mgD3DTexture` constructor, destructor | `0x0003f370`, `0x0003f420`, `0x0003f900` (deleting), `0x0003f410` (the interface's thunk) | verified | format index 5, everything else 0; the destructor's Release, then the cache forgets it |
| `lockRect`, `unlockRect`, `getSize`, `isLinear`, `format`, `name`, `dataSize` | `0x0003ea00`, `0x0003ea50`, `0x0003ef60`, `0x0003e7d0`, `0x00031b10` (ICF, +0x34), `0x00070b30` (ICF, +0x18), `0x0003eec0` | verified | slots 1-7; without a texture lock and size fail (D3DERR_INVALIDCALL); the data size is the levels' sizes. Deviation: unlockRect calls xgfx's UnlockRect, which uploads the level (the Xbox reads texture memory directly) |
| `beforeReset`, `afterReset` | `0x00011690` (slots 11, 12; ICF `return true`) | verified | the manager's before-reset pass (`0x0003b210`) calls slot 11 |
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
| `reportTextureOutOfMemory` | `0x0003f020 mgD3DTexture::ReportOutOfMemory` | verified | the texture manager's memory totalled (`0x0003b240`, its result dropped), then Verify("%s Ran Out Of Memory!") |

### Vertex and index data

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `VertexGroup`, `vertexGroupHeap`, `VertexData::operator new` | `0x00040150`, `0x00040160` | verified | the abstract group's destructor; the heap "GraphRend\Geometry\Vertices\VertexGroup" with flag 0x1000 |
| `VertexData` constructor, destructor | `0x000406e0`, `0x000403e0`, `0x00040770` (deleting), `0x00040480` (thunk), `0x00039fd0` (the list push), `0x00039e10` (the node erased) | verified | in the manager's list at +0x0c (the node at +0x4c); the destructor leaves the list first, then unlocks (`0x00045a40`, when locked) and frees (`0x00046680`, stride * count bytes) the pool buffer |
| `setData`, `lock`, `unlock`, `fvf`, `count`, `stride` | `0x00040300`, `0x000402a0`, `0x000402d0`, `0x0002fbb0` (ICF, +0x20), `0x000c6eb0` (ICF, +0x28), `0x0006d530` (ICF, +0x2c) | verified | the lock flag at +0x1d; the memory from the pool's Lock (`0x00045ac0`) and Unlock (`0x00045a40`); setData copies count * stride bytes between a lock and an unlock |
| `create` | `0x00040790 VertexData::Create` | verified | once; the flags, the D3D FVF (E03's FVFFlagsToD3DFVF), the stride, the count, the pool buffer (`0x00046780` of stride * count bytes, the 32-bit IMUL), the data through slot 1 (tests `CreateOnceAndTheLockFlag`, `VertexDataKeepsItsVertices`) |
| `strideOf` | `0x00040380 VertexData::GetStride` | verified | 12, 12, 4, 4, 4, 8/16/24/32 for the UV flags, 4 for the point size (equal to fmt's rule for every combination: test `StrideOfEveryFlagCombination`) |
| `buildBuffer`, `bounds`, `setStream` | `0x00040180 VertexData::BuildBuffer`, `0x00040340`, `0x000404a0` | fixed | x87 (assembly read in review): the box of each vertex's first three floats; the minimum is kept only when it is less than the value (FCOMP, `test ah,5; jp`) and the maximum only when it is greater (`test ah,0x41; jnz`), so an unordered pair takes the vertex's value (the port had `<=`/`>=` the other way round, which kept the old bound for a NaN; test `BuildBufferKeepsTheComparisonsNaNPolarity`) (retail: the files' boxes are the positions'); SetStreamSource(0, buffer, stride) (OpenMA: xgfx's copy of the pool's block; retail: bound with the vertices) |
| `loadBinary` | `0x00040800 VertexData::LoadBinary` | deviation | 'VERS', 'info' (version 3) whose box is kept before anything else, 'data' read into the locked buffer; the original copies the whole payload, OpenMA no more than the buffer (retail: count, flags, stride, box and vertices of all 1,613 .geomVert match fmt) |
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
| `mgMesh` constructor, destructor, `meshHeap`, `operator new` | `0x000416f0`, `0x00041610`, `0x000416d0` (deleting), `0x000416b0` (thunk), `0x0003a050` (the list push), `0x00039e10`, `0x000396f0 MeshHeap::Alloc` | verified | the manager at +0x1c (and the resource's cache), an empty name; in the manager's list at +0x14 (node +0x4c); the destructor leaves the list, then releases the vertex group, index list, material and shader. OpenMA: the mesh's creation order (`serial`), which the render queue's "by mesh" sort compares where the original compares mesh addresses (E08) |
| `init`, `clone`, `copyFrom` | `0x000411c0`, `0x00041260` (slot 1), `0x000417a0` (slot 2) | verified | assembly read (copyFrom): manager, name, the two parts; a unique material (its interface's slot 7, unit E05's) cloned and its own reference dropped after setting it; a shader whose slot 6 says so cloned (VertexShaderRef's is false: shared); unique when the source is (slot 30) (test `MaterialUniquenessAndCopies`) |
| `setVertexData`, `setIndexData`, `setMaterial` | `0x000412b0`, `0x000412f0`, `0x00041330` (slots 4-6) | verified | the old part released before the new one is referenced (setting the same part again releases it first, as the original); the range becomes the whole part |
| `setVertexShader` | `0x000415a0` (slot 7) | verified | assembly read: the old reference released, the new one referenced; the shader's FVF compared with the group's by an assertion the retail build reduced to the two calls. OpenMA: the original calls a reference without a shader as if it were one (`0x000359c0` leaves the out value alone); the port skips the comparison then |
| `vertexData`, `indexData`, `material`, `vertexShader`, `name`, `type` | `0x00041360`, `0x00041390`, `0x000413c0`, `0x00041500`, `0x0002fbb0` (ICF), `0x00070b30` (ICF) (slots 8-13) | verified | with a new reference; the name's text; the type at +0x18 |
| `cacheStats` (base), `updateBounds`, `bounds`, `vertexCount`, `setVertexRange`, `firstVertex`, `drawnVertexCount`, `indexCount`, `setIndexRange`, `firstIndex`, `drawnIndexCount` | `0x000413f0`, `0x00041410`, `0x00041430`, `0x00041450`, `0x00041460`, `0x0007b4c0` (ICF), `0x0006d9a0` (ICF), `0x000414a0`, `0x000414b0`, `0x000414f0`, `0x0002d810` (ICF) (slots 14-24) | verified | BuildBuffer and the box called directly on the vertex data; a range must start at 0 or more and end inside the part (test `PartsRangesAndPrimitiveCounts`) |
| `refCount`, `addRef`, `release` | `0x0003c4e0`, `0x0003c4f0`, `0x0003c500` (slots 27-29, E05's ICF thunks), `0x0003a200`, `0x0003a210`, `0x00040490` | verified | RefCountedResource's through the interface |
| `isUnique` | `0x000411f0` (slot 30), `0x000416c0` (the interface's slot 7) | verified | with a material: true with a shader or a unique material; otherwise the resource's flag |
| `bind` | `0x00041520` (slot 31) | verified | the group's D3D FVF set when there is no shader reference (and it differs); otherwise the reference's shader, its extra reference dropped, Set(current), false when it refuses; the stream; the indices when present |
| `passParams` | `0x00105c20` (ICF `return 0`), `0x0003a170` (3) (slot 33) | verified | what the renderer passes to the material's passes |
| `loadResource`, `parseIni`, `cloneResource` | `0x00041ab0 mgMesh::LoadFile`, `0x00041880 mgMesh::ParseIni`, `0x00041220` | verified | assembly read (ParseIni): the folder pushed, [mesh] name, vertices, faces, material (" \"%[^\"]"), the parts found through the manager (FindOrLoadByCrc) and the material through the renderer's slot 14 (unit E05's), the material's uniqueness passed on, the optional shader (renderer slot 72, its reference dropped); the parts' own references dropped |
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

### The vertex buffer pool

The static object at 0x367918 (0x98 bytes), moved here from unit E05 after
wave 3. Its fields: +0x00 page size 0x8000, +0x04/+0x08 the smallest and
largest block (0x80, 0x800), +0x0c/+0x10 their log2, +0x14 the bucket count,
+0x18 the header page size 0x8000, +0x1c the header size 0x20, +0x20 the
free headers' low-water mark 0x100, +0x24 the pages (a vector), +0x30 the
buckets (a vector of deques), +0x3c the free headers (a deque), +0x64-+0x6c
the large blocks' bytes, pages and count, +0x70 the buckets' statistics
(0x14 bytes each), +0x7c-+0x8c the headers' bytes, headers in use, header
page refills, allocations and frees, +0x90 the dummy buffer, +0x94 the
heap. The header's own fields after D3D's: +0x0c the bucket, +0x10 the
size, +0x14 the pages, +0x18 the last lock's flags (bits 0-2) and the lock
bit (8).

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `VertexBufferPool` constructor | `0x00046b90` (named VertexData::CreateBuffer); the containers' `0x00046a80`, `0x00045f60`, `0x000467e0`, `0x00046330`, `0x00045e20`, `0x00045da0`, `0x00045cc0`, `0x00046040`, `0x00046150`, `0x00046122` (its catch block), `0x000462b0`, `0x00045fd0`, `0x00045d70` | deviation | assembly read: the sizes above (Math::Log2OfPowerOfTwo: 7 and 11, five buckets), the containers and statistics empty, the dummy buffer (D3DDevice_CreateVertexBuffer2(0x60) after Renderer::Instance and FVFFlagsToD3DFVF(3), whose result is dropped), the heap "GraphRend\Geometry\Vertices\VertexData" made and charged the pool's 0x98 bytes. The STLport internals (the vector of deques and its fill and copies, the deque's map, nodes and catch block, the statistics' vector and fill) are std::vector and std::deque. Deviation: the dummy is made with the device when Free first needs it (xgfx makes no buffer without one); a second construction (a relaunch) finds the heap CreateHeap says exists (test `Construction`) |
| destructor, `reset` | `0x00046a00`, `0x000461d0`, `0x00045ea0` (the deque's clear), `0x00046860`, `0x000467b0` (the buckets' destructors), `0x00117ac0`, `0x0006f040` | verified | Reset: every page given back with the header page's size (taken off the pool's heap, put back on "OS", MmFreeContiguousMemory), the buckets and the free headers emptied, every statistic zeroed; then the dummy released and the containers freed. A large block still in use stays charged (test `DestructionGivesThePagesBack`). OpenMA: the pages' vector is emptied too (the original's keeps the freed addresses) |
| `instance`, `constructGlobal` | `0x00234520 StaticInit_Object_367918` (static initialiser slot 33), `0x00237fc0` (its atexit destructor) | verified | the pool made in slot 33 (`registerE04`); the atexit destructor is not registered (nothing to give back at the end of the process). OpenMA: made on first use when the registration has not run (unit tests); a second run of the initialiser (a relaunch) remakes a pool with no buffer in use and keeps one with buffers |
| `alloc` | `0x00046780` | verified | assembly read: TakeHeader, TakeBlock, Register over the block, the allocation counted; the header returned |
| `takeHeader`, `refillHeaders` | `0x000464c0`, `0x00046400`, `0x00045b50` (the deque iterator's +=, by 0), `0x00045f10` (pop_front) | deviation | assembly read: a header page (0x8000 / 0x20 headers, made read-write: XPhysicalProtect PAGE_READWRITE) added when no more than 0x100 headers are free (unsigned), the refill counted; the front taken and popped (test `HeaderPagesAtTheLowWaterMark`). Deviation: the headers are C++ objects in a page of their own, charged to the heaps as the original's 0x8000 bytes |
| `takeBlock`, `refillBlocks`, `bucketOf` | `0x000465a0`, `0x00046400`, `0x00045a00` | verified | assembly read: the bucket of the size: BSR, plus one when a lower bit is set, less 7, at least 0 (BSR of 0 leaves EAX, which holds the size 0, as it was on the Pentium III: bucket 0, where Ghidra's pseudocode has 31); a bucket's block: the front of its deque (popped), the bucket first filled when empty with a page of 1 << (7 + bucket)-byte blocks pushed in address order and the fill counted; a large block (bucket 5 and up): the size rounded up to 4 KiB of contiguous memory (16-byte alignment); pages and large blocks taken off "OS" and charged to the pool's heap; the bucket and the size into the header (tests `BucketOfASize`, `AllocFromABucket`, `LargeBlocks`) |
| `registerBuffer` | `0x00045a60` | verified | assembly read: XGSetVertexBufferHeader(0, 0, 0, 0, header, 0), D3DResource_IsBusy (dropped), D3DResource_Register(header, block); the 4 KiB pages [block, block + size) spans, from the address's low 32 bits (the port's pages are 4 KiB-aligned as the Xbox's); the state 2 |
| `lock`, `unlock` | `0x00045ac0`, `0x00045a40` | deviation | assembly read: Lock: D3DResource_BlockUntilNotBusy unless the flags are 1; a large block whose last flags differ: XPhysicalProtect of its pages (flags 2 PAGE_READWRITE and PAGE_WRITECOMBINE, 1 PAGE_READONLY, 4 PAGE_READWRITE, else 0) and the flags kept; the lock bit set; the block's address (bit 31 set, the cached view). Unlock clears the lock bit, true. Deviation: the host has no page protection and nothing to wait for (xgfx uploads a changed buffer before the next draw that reads it); an unlock after a lock copies the block into xgfx's buffer (made then when there is a device), as the Xbox's GPU reads the block itself (test `LargeBlocks`) |
| `free` | `0x00046680`, `0x00182400` (the deque's push_back when a node is added) | verified | assembly read: the lock bit cleared; stream 0 bound to the dummy buffer (stride 0x18) when it is this buffer (Renderer::Instance, D3DDevice_GetStreamSource, SetStreamSource); a bucket's block to the back of its bucket; a large one: BlockUntilNotBusy, `bytes` rounded up to 4 KiB taken off the pool's heap and put back on "OS", MmFreeContiguousMemory; the header to the back of the free headers; the free counted (tests `AllocFromABucket`, `LargeBlocks`; retail: the dummy bound when bound vertex data goes) |
| `countAlloc`, `countFree` | `0x00045bc0`, `0x00045c40` | verified | the header bytes (0x20 each), the headers in use, the allocations or frees; a bucket's bytes, count and allocations or frees; a large block's bytes, pages and count. Nothing in the executable reads them (the references to 0x367918 are VertexData's and the initialisers') |
| `kDequeNodeEntries` | `0x00045a50` | verified | the deque's buffer size: 0x20 pointers to a node (STLport) |

### The 2D layer's meshes

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `makeSpriteQuadMesh`, `makeSolidQuadMesh` | `0x00046ce0`, `0x00046e20` | verified | assembly read: FVF 0x1029 (rhw 0, the first vertex's colour 0x0fffffff) with a BASE material (mask | 1, bits & ~2 | 1), FVF 0x29 with a SOLID one (mask | 0x11, bits & ~2 | 0x101); the indices 0 1 2 3 2 1; an indexed triangle list; the parts' references dropped. The original's are Sprite2DMgr methods reading its renderer (+4) and keeping the locked vertices in a member (+0x14, +0x0c) as scratch; the port takes the renderer |
| `makeSpritePointMesh`, `makeSpriteLineMesh`, `makeSpriteLineLoopMesh` | `0x00047180`, `0x00047260`, `0x00047350` | verified | assembly read (the first two): one vertex and the index 0 (a point mesh), two vertices and 0 1 (lines), n vertices and the pairs i, i + 1 then n - 1, 0 (lines); SOLID |
| `createSolidQuadForPool`, `createSpriteQuadForPool`, `createLineLoopForPool`, `createLineForPool` | `0x00047470`, `0x00047480`, `0x00047490` (40 segments), `0x000474a0` | verified | SpriteBatch::Get (`0x000111d0`, unit E06's) and its renderer (Sprite2DMgr+4, set by `0x00048bf0`); without a renderer no mesh is made (test `FactoriesWithoutTheSpriteManager`) |
| `rotatedRectCorners` | `0x00046f60` | verified | x87 review (assembly): the angle wrapped (Math::WrapRadians2Pi) and stored as a float; w * 0.5f kept unrounded for the centre's x and stored for the corners, h * 0.5f stored before the centre's y; per corner (w/2, -h/2), (-w/2, -h/2), (w/2, h/2), (-w/2, h/2), z 0, Math::SinCos (floats) once each, x' = (cos x - sin y) + cx and y' = (cos y + sin x) + cy at 53 bits, each rounded once when stored; ulp-level (FSINCOS) (test `RotatedRectCorners`) |
| `SpriteMeshPool::fill`, `acquire`, `recycleAll`, `releaseAll`, destructor | `0x00047690`, `0x000476e0`, `0x00047890` (in no unit, between the pool's methods), `0x00047970`, `0x00047640` | verified | two deques (ready +0, in use +0x28), the count +0x50, the factory +0x54 (its constructor is E06's `0x00048990`); acquire hands out the first ready mesh and keeps `count` ready, making new ones while the pool holds fewer than 500, otherwise taking back the oldest in use (even the one just handed out); release recycles, then releases every ready mesh (slot 29) (tests `PoolAcquireRecycleRelease`, `PoolCapOfFiveHundred`) |
| std::deque | `0x000474b0`, `0x00047530`, `0x00047612` (its catch block), `0x00045f10` (the pool's deque pop_front, which the 2D layer's pool shares) | verified | STLport's deque internals (`_M_create_nodes`, `_M_initialize_map`): std::deque, whose order is the same |

### Other

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `parseBaseTiling` | `0x00042370` | verified | the material's +0xac / +0xb0 as arguments (its caller, MA 0x00043050, is E05's material loader); WRAP 1, MIRROR 2, CLAMP 3 looked for in that order (strstr), the last found winning; the extra strstr calls whose results the original drops are left out (test `BaseTiling`) |

### OpenMA

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ResourceCache::setFileManager`, `fileManager`, the accessors | - | openma | the file layer is a singleton in the original; the renderer gives its file manager to the texture and mesh managers (`mgD3DRenderer::setFileManager`) |
| null checks marked "OpenMA" | - | openma | where a part is null (no pool memory, no device, no material) |
| `VertexBufferPool::d3dBuffer`, `upload`, `dummyFor`, `releaseDeviceObjects`; `xgfx::Device::GetStreamSource` | - | openma | xgfx's copy of a pool block (made and filled when first bound or unlocked with a device); the dummy made with the device; the device's objects let go of by `mgD3DDevice::release` (`0x00037350`) while the RHI still exists; xgfx's D3DDevice_GetStreamSource, which Free asks |
| `ContiguousMemory`, `allocContiguous`, `chargeOs`, `unchargeOs` | `0x002631e0` D3D_AllocContiguousMemory, `0x000113e0`, `0x00011440` (the App's hooks) | openma | page-aligned, zeroed memory; the hooks App::HookContiguousMemory (`0x00011490`) installs on the kernel's contiguous allocator charge "OS" (and "OS\Slack" the rest of the last page) for what it gives and take the whole pages off when it is freed; the port installs no hook (GameMain), so the pool charges what the hook would have and its own moves off "OS" leave the heaps as the original's |
| `World::initRenderLink`'s file manager | `0x000c6cb0` (unit G02's) | openma | the renderer (and through it the texture, material and mesh managers) is given the World's file manager: the original's file layer is a singleton. Without it no texture loads in the game (App::Init failed at the fonts' pages) |

## Not functions

`0x00039b2d` (the end of 0x39b00 decompiled again with 0x39b30's switch),
`0x00039cd0` (a jump target inside 0x39ca0), `0x0003b98b`, `0x00040337`,
`0x00040338`, `0x0004033c`, `0x00040378`, `0x0004037c`, `0x00040e2f`,
`0x00041e44`, `0x00041e48`, `0x00041e4c`, `0x00047175`, `0x0003b20d` (padding between
functions: `nop`s and `int3`s, read in the carved bodies), `0x0003f000` (the
switch tables of 0x3efa0, data; inferred from the function's end at
0x3effb) and `0x00041d90` (inside 0x41c90). `0x0003bb60` (clears the render
state cache's singleton) and `0x00046cd0` (clears Sprite2DMgr's) run only
from exception-unwinding funclets (MA 0x00220620, 0x00220c20/0x00220c60): the
port has no exceptions.

## Reassigned

None. The unit's first branch handed the vertex buffer pool's constructor
and static initialiser to unit E05, whose branch handed the pool and the
texture manager's methods in its range back; after wave 3 the plan gives all
of them to this unit (PLAN.md section 5, E04 "moved here"), which ports them
above.

## Missing

Calls the unit makes through `E04Pending.cpp` (the owners replace them):

| MA | What | Owner |
| --- | --- | --- |
| `0x001ff9c0`, `0x00202ca0`, `0x002030d0`, `0x001fd560` | TiffReader::Load, DitherImage and its end, mgBitmap::Swizzle | F:fmt (missing from the module) |
| `0x002760fb`, `0x0027621e` | D3DXLoadSurfaceFromSurface, D3DXFilterTexture (TIFFLoad's conversions) | D3DX (replaced library; no replacement yet) |

The unit's own functions called elsewhere were stubs in E03, E08, G02, G04
and G22; they are now direct calls (the renderer's managers, its slots 8, 11
and 66, the scene's meshes, the game's meshes). The renderer's slot 8 takes
the mesh type (E03 had a name), slot 11 the data pointer (E03 had an int),
and slot 66 the printer function. The texture manager's methods were stubs
in E03 (`E03Pending`: Find, CreateTexture, CreateRenderTarget, the
before-reset pass) and the pool's and the memory total in this unit
(`E04Pending`: Alloc, Lock, Unlock, Free); they are now direct calls, with
slot 61 taking (width, height, linear).

## Tests

- `test_resource_cache.cpp`: the cache's load and failure, the resource's
  flags, the registry, the pending finder.
- `test_meshes.cpp`: the stride rule, vertex data's Create, lock and
  loaders, index data's parser and Create, the manager's lists, the five
  types, the parts and ranges and the counts of each class, uniqueness and
  copies, the vertex cache statistics (the 14-byte memmove), the
  fixed-function shader.
- `test_textures.cpp`: the conversion options, BitmapFlagsToD3DFormat, the
  manager's list and a texture's defaults, the manager without a device
  (Find of an empty name, nothing else found, CreateTexture and
  CreateRenderTarget failing, the memory total, the before-reset pass),
  DumpStats's lines, base_tiling.
- `test_vertex_buffer_pool.cpp`: the construction and heap, the bucket of a
  size, allocations from a bucket (the pages, the first-in-first-out reuse
  of blocks and headers, the statistics, the heaps), large blocks (their
  pages, the lock's flags, the heaps), the header pages' low-water mark, the
  destruction, vertex data's vertices in the pool.
- `test_sprite_meshes.cpp`: the rotated rectangle, the mesh pool and its cap.
- `test_retail_textures_meshes.cpp` (`OPENMA_GAME_DATA`): every .geomVert
  and .geomFace of Mission01 and Common through LoadBinary against fmt (count,
  flags, stride, box and the vertices in the pool's block; the box is the
  positions'), every Mission01 .mesh's indices inside its vertices, and on a
  device every .tif through LoadMGP (size, levels, format index, linear flag,
  data size, compression class), every Mission01 .geomFace into an index
  buffer, Find through the .mgp/.tif swap and the cache, CreateTexture,
  CreateRenderTarget (formats 1 and 7), the memory total, and vertex data
  bound as stream 0 (xgfx's copy) and replaced by the dummy when it goes.

## Summary

verified 79, fixed 1, deviation 6, inferred 2, open 0, openma 5 (93 rows;
most rows cover several functions). Of the unit's 222 functions (after the
plan moved the vertex buffer pool and the texture manager's methods here
from unit E05), 214 are ported (213 cited in the code and the 2D pool
deque's catch block 0x47612; 22 of them STLport's container internals,
which std::vector and std::deque replace; with them the pool's constructor
and static initialiser, which the first branch had reassigned), 6 are no
code of their own (padding and a function decoded
again) and 2 run only while unwinding exceptions. Of its 17 bodies without a
Ghidra function, 7 are ported (0x39ca0, 0x40a80, 0x41c90 and the four
deleting destructors 0x41df0, 0x420f0, 0x421e0, 0x42300) and 10 are no code
of their own. Ported too: 0x39fd0, 0x3a010, 0x3a050, 0x3b9b0 and 0x47890,
which the plan's first lists had in no unit, and the foundation's resource
roots and CRC registry (14 functions) for want of them. No pending stub to
the unit's own functions is left in the tree.
