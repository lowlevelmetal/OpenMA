# Parity record: E13 (the terrain engine)

## Scope

Unit E13 of the port plan: the terrain engine (`Terrain`, 0x51dc bytes,
constructor `0x000662b0`): the heightfield of 8-bit samples with its row
table and height palette, the physics height sampler and the slope sampler,
the ray casts, the cells of 16 x 16 quads with their culling and the
streaming of their meshes through a pool, the cells' vertices, smoothed
normals and shared strip indices, the material, the terrain-conforming
patch meshes of the decals, and the profiling counters (0x70 bytes); the
terrain's scene node (`TerrainSceneNode`, vtable 0x31fee8, 47 slots, 0x180
bytes; its render item 0x31febc at +0x160 and Subject 0x31fed8 at +0x14) and
the wireframe overlay's vertex shader (vtable 0x2ecff4, 8 slots, 0x18
bytes; the class the maps called GoGuiRenderNode, see "Names"). Maps:
`local/re/maps/world.md` 1, 2, 10.1-10.3; `numerics.md` 7.2; `_critic.md`
1.4.1 (which world.md corrects).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/terrain/Terrain.h` | 408 | P | the Terrain class |
| `src/engine/terrain/Terrain.cpp` | 1065 | P | lifetime, settings, palette and row table, cells and their streaming, materials, Render |
| `src/engine/terrain/TerrainSampling.cpp` | 455 | P | GetHeight, GetHeightAndNormal, the sample lookup, the ray casts |
| `src/engine/terrain/TerrainMesh.cpp` | 636 | M | the cell vertices, normals and indices, the patches (P); the scratch memory used while a lock gives no vertex memory (O) |
| `src/engine/terrain/TerrainStats.h/.cpp` | 55 / 63 | M | the profiling counters (P), their clock (O) |
| `src/engine/terrain/TerrainVertexShader.h/.cpp` | 54 / 75 | P | the wireframe overlay's shader |
| `src/engine/terrain/TerrainSceneNode.h/.cpp` | 96 / 130 | P | TerrainSceneNode |
| `src/engine/terrain/RegisterE13.cpp`, `E13.regunit` | 35 / 1 | P | the static initialisers of slots 35-38 |
| `tests/engine/terrain/test_{terrain_heights,terrain_cells,retail_terrain}.cpp`, `TerrainTestSupport.h` | 1010 | O | unit tests; `test_retail_terrain.cpp` is gated on `OPENMA_GAME_DATA` |

Edits outside the unit: `fmt::allocatePic` (`src/fmt/PicImage.h/.cpp`, the
foundation's `mgBitmap::Allocate` made callable for the flat default
heightfield) and the renderer's slot 8 (`mgD3DRenderer::createMesh`, unit
E03's, with E03's stub): its first parameter is the mesh type MeshManager
switches on (MA `0x00039b30`: 0 a triangle list, 1 a strip, 2 the
wireframe's), not a name. The other units' stubs into this unit are gone:
unit G02's `BlobShadow::buildRecords` (MA `0x000cdf20`) calls the world
sizes and GetHeight on the terrain it is given (a copy of the caster's
position receives the height; no terrain reads as zero sizes and height, as
the stubs did), and unit G04's `MACorporal::alignToTerrain` (MA
`0x000e7e70`) calls GetHeightAndNormal on a copy of the body's position, on
the terrain global MA 0x387d38, which MATerrain::Activate (`0x000dea40`,
unit G17) makes and `MATerrain::terrain` answers.

Original address ranges: 0x5ff00-0x6101d, 0x61180-0x611b7, 0x611f0-0x681ca,
0x213490-0x2134b6, 0x2134d0-0x213865, 0x234560-0x2345b9 (138 functions), and
`0x000681d0` (TerrainVertexShader::SetColor), which E14 reassigned here. The
whole translation unit `0x0005ff80`-`0x00067400` is compiled without
optimisation (/Od): each statement is evaluated on the x87 stack and rounded
when it is assigned; the port writes it statement by statement with float
locals and X87 temporaries. Its COMDAT functions (the face and smooth
normals, the patch positions, the unlit and debug vertex fills) are
optimised and keep their own spills, read in the listing.

What the terrain draws goes through other units' classes: the vertex groups,
index lists and meshes (E04) and the materials (E05), called directly
since the wave 3 merge, as is the renderer (E03). The vertex buffer pool is
not ported yet, so a vertex group has no memory and nothing is drawn; the
fills then write into scratch memory (OpenMA), so the cells' bounds come out
as the original's. Where the original dereferences a material, a renderer or a
camera it assumes, the port checks for null (OpenMA, commented). Gameplay
(the samplers and the ray casts) does not depend on any of it.

Frame rate (PLAN 4.11): the terrain is static and drawn with the identity
world matrix; nothing needs blending. Cell visibility, and so the streaming
of cell meshes, is decided while drawing, as in the original; it feeds no
game state.

## Functions

### Lifetime and settings

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Terrain::Terrain` | `0x000662b0 Terrain::Terrain` | verified | the vectors (+0x8d0, never filled, not kept; +0x8f8 the mesh pool), ClearFields, Renderer::GetChecked into +0x848, the statistics (operator new 0x70), an empty mgBitmap from the "mgCore\Graphics\Bitmap" heap (`0x001fc6e0`, `0x001fb900`), SetDefaults |
| `Terrain::~Terrain` | `0x00067900 Terrain::~Terrain` | verified | Shutdown when initialised, free(+0x84c), the mesh pool released (`0x00065a60`), the statistics (`0x00066440`) and the bitmap (its slot 0) deleted, the two vectors (`0x00065d70`, `0x00065cd0`) |
| `Terrain::clearFields` | `0x00062320 Terrain::ClearFields` | verified | x87: no arithmetic. Every field zero (the UV rectangle through the ICF Vector2 constructor `0x00197b70`, three Vec3s through `0x0002a0c0`); the material mode 0; the returned 0x400 is not used |
| `Terrain::setDefaults` | `0x000613b0 Terrain::SetDefaults` | verified | 1024 x 1024 quads, -20/100, spacing 4.0, cell size 32, detail multiplier 32, blend 0x3ea8f5c3 (0.33f), UV rectangle (0, 1, 1, 0), mode -1, +0x8e4/+0x8e8 1, +0x8dc 0, the wireframe colour bytes from MA 0x346404-0x346407 (ff ff 00 ff), flag 0x40 |
| `Terrain::initialize` | `0x00064cf0 Terrain::Initialize` | verified | x87: none. Flag bit 31, LoadHeightCurve(+0x890), EnsureHeightRows, EnsureMaterial(&+0x858), RebuildCellBounds |
| `Terrain::shutdown` | `0x00066a90 Terrain::Shutdown`, `0x0005ff60` (unnamed, five times) | verified | x87: none. DestroyCells, ReleaseMaterial on +0x858 and +0x874, FreeRowTable, ReleaseDebugMeshes, the five names freed, ClearFields, SetDefaults, bit 31 cleared; returns whether it was initialised |
| `Terrain::setSize` | `0x00066ce0 Terrain::SetSize` | verified | x87: none. Only the editor's MATerrain::SetAttribute (`0x000df080`, not ported) calls it; ported for completeness. The "Illegal Breadth/Depth" messages go to the debug output, which retail compiles to nothing (`0x00011690`) |
| `Terrain::setSampleSpacing` | `0x00066dc0 Terrain::SetSampleSpacing` | verified | x87: the float compare only (`!=`, a NaN differs). InvalidateCells before the store |
| `Terrain::setMinHeight`, `setMaxHeight` | `0x00066e00 Terrain::SetMinHeight`, `0x00066e40 Terrain::SetMaxHeight` | verified | x87: the compare only. InvalidateCells, the store, RebuildHeightPalette, RebuildCellBounds |
| `Terrain::setCellVerts` | `0x00066e80 Terrain::SetCellVerts` | verified | x87: none. DestroyCells, the store, RebuildCellBounds, UpdateMaterial |
| `Terrain::setLighting` | `0x00066ed0 Terrain::SetLighting` | verified | bits 1 and 2 cleared, bit 1 when lit, InvalidateCells (IsLit's answer unused) |
| `Terrain::setHeightBitmap`, `buildRowTable` | `0x00066f10 Terrain::SetHeightBitmap` | verified | x87: none. DestroyCells, the copy (`0x001fd670`), the sample counts from the bitmap when they differ, the row table (`rows[N - j]` = bitmap row j through `0x001fbad0` PixelAddress), BuildCells, RebuildCellBounds. The bytes-per-pixel read and the two PopCount32 checks are asserts the build drops |
| `Terrain::setBaseTexture`, `setDetailTexture`, `setDetailTexture1`, `setTexture` | `0x000670e0`, `0x000671a0`, `0x00067260`; `0x00062ff0` (named String::EqualsCStr), `0x0005ff00` (its byte compare) | verified | unless the name equals the one held (same length and bytes): the name replaced (`_strdup`), the texture released (slot 10) and found through the renderer (slot 16), InvalidateCells, UpdateMaterial |
| `Terrain::setDetailModulate` | `0x00064560 Terrain::SetDetailModulate` | verified | flag 0x10; only mode 2 (DETAIL) is updated (DETAIL_BLENDED keeps its old flag until the next update, as in the original) |
| `Terrain::setDetailParams` | `0x00067320 Terrain::SetDetailParams` | verified | x87: the compares only. Editor-only caller, as SetSize |
| `Terrain::vertexDims`, `sampleSpacing`, `minHeight`, `maxHeight`, `worldSizeX`, `worldSizeZ`, `cellVerts`, `isLit` | `0x000611f0 Terrain::GetVertexDims`, `0x00061220`, `0x00061240`, `0x00061260`, `0x00061280 Terrain::GetWorldSizeX`, `0x000612a0 GetWorldSizeZ`, `0x000612c0 GetCellVerts`, `0x000612e0 IsLit` | verified | the world sizes FILD x FMUL unrounded (X87 returns) |
| `setDetailMultiplier`, `setDetailBlend` | (MATerrain::ApplySettings `0x000de8a0`, unit G17, writes +0x888 and +0x88c) | openma | the field writes G17 makes |

### The heightfield and the samplers

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Terrain::loadHeightCurve` | `0x00062220 Terrain::LoadHeightCurve` | verified | x87: `i` FILD, FDIV by the float 255.0 (MA 0x2e8518), FSTP to a float local, copied: one rounding. The name is never set in retail (null): the linear curve, then the palette, false. The text-file branch (`fopen "rt"`, `"%d\n"` then that many `"%f\n"`) reads a host file whole; how it treats malformed text and more than 256 values (the original writes past its array) is inferred |
| `Terrain::rebuildHeightPalette` | `0x00060ee0 Terrain::RebuildHeightPalette` | verified | x87: `(max - min) * curve[i] + min` on the stack, one FSTP float |
| `Terrain::ensureHeightRows`, `paletteIndexOf` | `0x00060b40 Terrain::EnsureHeightRows`, `0x0005ff20` (unnamed) | deviation | without a row table: the flat L8 bitmap of `mgBitmap::Allocate(w, h, 5, ...)` (`fmt::allocatePic`, 64-byte pitch) filled with the first palette index i with `0 < palette[i + 1]` (ordered compare; count 255 when none), the table built. The branch for a named height map (WinBMP::LoadBMP through StreamIO, `0x001fe1e0`, fmt-owned) is not ported: fmt has no BMP reader and the name is never set in retail; the port logs and makes the flat bitmap. The padding of the flat bitmap is zero (the heap's contents in the original) |
| `Terrain::freeRowTable` | `0x00060ea0 Terrain::FreeRowTable` | verified | |
| `Terrain::sample` | the row-table reads of `0x000628a0`, `0x00062ad0`, `0x000625d0` and the fills | deviation | `rows[row][col]` as an offset into the bitmap's bytes with its pitch and padding (column -1 reads the previous bitmap row's last padding byte, as the original: world.md 2.4 quirk 3). The original reads memory before its row table for row -1 (GetHeight's first 2 m at the -z edge) and after it for row N + 1 (RayHitsCell's origin exactly on the +z edge): the port reads the nearest row; a byte outside the bitmap is 0 |
| `Terrain::getHeight` | `0x000628a0 Terrain::GetHeight` | verified | x87 (read in the listing): x/s and z/s FSTP float; bounds against FILD (N - 1), reject when `f < 0` (TEST 5/JNP) or `N - 1 <= f` (TEST 0x41/JNP), so a NaN passes; the cell `bits(float((f - 0.5f) + 2^23)) - 0x4b000000` (FST then FADD, one rounding); the fractions recomputed exactly; `tx > tz` picks the first branch (TEST 0x41/JNZ); the midpoint FST to a float local and the unrounded value used, `((mid - h) + (mid - h)) + h` FSTP; a, b, h each FSTP; p.y and the return are the stored h. Checked bit for bit against an independent reference of world.md 2.4 on 70 retail heightfields and at every mech path node (median +2.000) |
| `Terrain::getHeight` / `getHeightAndNormal` with a NaN | the same | deviation | OpenMA: a NaN coordinate is outside (height 0). The original lets it through the bounds and indexes memory with its bit pattern (GetHeight) or with ftol's 0x80000000 (GetHeightAndNormal) |
| `Terrain::getHeightAndNormal` | `0x00062ad0 Terrain::GetHeightAndNormal`; `0x001f58e0 Math::Floor`, `0x0002ddc0 Vec3::Set`, `0x000300e0 Vec3::Sub`, `0x00048f60` (a Vector3 cross COMDAT in E06's range), `0x00037c50 Vector3::Normalize` | verified | x87 (read in the listing): as GetHeight with bounds `[0, N)` and the cell `ftol(Math::Floor(f))`; five empty Vec3 constructors; the corners in index units plus the spacing, each coordinate a by-value float (`float(ix + s)`); `tx > tz`: `(p0 - p1) x (p2 - p1)` with p0 (ix, h00, iz), p1 (ix+s, h10, iz), p2 (ix+s, h11, iz+s); else `(p2 - p1) x (p0 - p1)` with p1 (ix, h01, iz+s); the cross one rounding per component (core's `Vec3::cross`); Normalize's length discarded (FSTP ST0); outside, the normal is not written. No initialised test (the original has none) |
| `Terrain::sampleIndexAt` | `0x0005ff80` (unnamed) | verified | x87: `maxX = N_x * s` (FILD, FMUL, unrounded); `t = maxX > p.x ? p.x : float(maxX)`, then `0 > t ? 0 : t` (the original evaluates the inner expression twice; NaN gives maxX); z alike (FCOMPP order); `ftol(x / s)`, `ftol(z / s)` |

### Ray casts

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Terrain::rayHitsCell` | `0x000625d0 Terrain::RayHitsCell` | verified | x87: the origin's x and z clamped as `sampleIndexAt` and compared for equality (TEST 0x44; a NaN fails); the corners `(float(ix s), P, float(iz s))`, `(x0, P, float(z0 + s))`, `(float(x0 + s), P, float(z0 + s))`, `(float(x0 + s), P, z0)` (`0x0002a0c0`, by-value floats); `0x001f9170` (E18's `rayTriangle`) on (v0, v1, v2) and (v0, v2, v3), both always; a hit by either |
| `Terrain::rayMarchStep`, `marchStep`, `lastHitPoint` | `0x000642b0 Terrain::RayMarchStep`; globals MA 0x368410 (the step), 0x3684ac (the last hit point, guard bit 0x3684b8) | fixed | x87 (read in the listing): `dir.y >= 0.995f` (MA 0x2ecd98; TEST AH,1, so a NaN direction marches): the ground under the origin, 1 when `origin.y >= ground` (a NaN gives 0). Else the point `origin + dir t` (`0x000610a0` scaled copy, `0x00037bf0` add: each component rounded) and its ground; above or NaN (TEST 0x41/JP): 2 when `y > max` and `dir.y >= 0` (ordered) or `y < min` and `dir.y <= 0`, else 0. Review fix: the three compares had the opposite NaN polarity (`!(dir.y < 0.995f)`, `origin.y < ground ? 0 : 1`, `!(dir.y < 0)`); test `TerrainRay.MarchStepAndIntersectNaNPolarity`. At or below: lo = float(t - step), hi = t, step /= 2.0f (MA 0x2eaa64), mid = float(t - step); bisect (at or below: hi = mid, else lo = mid; mid = float((lo + hi) / 2); step /= 2) while `step > 0.01` (a double, MA 0x2ecd90); the last ground point kept, *hitT = mid, 1. The two debug prints (and Vec3::Length `0x00061130` for one) go to the debug output, nothing in retail |
| `Terrain::rayIntersect` | `0x00064d50 Terrain::RayIntersect` | fixed | x87 (read in the listing): GetHeight under the origin; when it is at or above the origin's y (TEST 1/JNZ: a NaN goes on), *length = 1e-6f (0x358637bd), hit (review fix: the port treated a NaN as under the ground). RayHitsCell on the ray. The box `0x001f8600 OBB::SetAxisAligned(centre, centre.x, float((max - min) / 2), centre.z)` with centre `(float(N_x s / 2), float((max - min) / 2 + min), float(N_z s / 2))`; a copy of the ray with |dir.x|, |dir.z| at least 0.0002f (`0x001f5870 Math::Abs` twice, `float(sign * size)`); E18's box test (`0x001f9150`) on it and on it started 1000 back (`0x00061160` SubAssign); "bombed (really) early" messages are debug output. The sign floats, step vectors, `0x001f58b0 Math::Modf` of origin/s times s (`0x00043d40`), the planes through `0x001f6f40 Plane::Set` (normal the negated step, `0x00048f40`; point the cell face, `+ step * s` when the sign is positive), the next faces, the far edges (x = N_x s or 0); the two Plane::Distance results (`0x000611c0`) the original computes are unused and not computed. `0x001f90e0` for each; txDelta and tzDelta stored differences; no far crossing gives 1e38 (0x7e967699). The walk exactly as the listing branches (txDelta < tzDelta: march the x crossings while `txDelta != 0 && tx <= tz`, then the z one; and symmetrically), the global step set to the delta of the axis marched. At the end: Ray::Set(PointAt(*length), -dir) on the original ray (`0x001f7d50`, `0x001f7d20`) and RayHitsCell from there; a hit nearer than *length makes `*length = *length - *length` (0: the original subtracts the length from itself; kept) |

### Cells and their streaming

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Terrain::buildCells` | `0x00066760 Terrain::BuildCells`; `0x00062200 TerrainCell::TerrainCell` (via `0x00015fd0`) | verified | only when initialised: the cell counts N / cv (integer division), the records made once and cleared, the shared index list (banded with flag 0x40), every cell's mesh made, flagged (bit 0) and released to the pool, RebuildCellBounds. OpenMA: a cell size of 0 (a division by zero in the original) makes no cells; an array smaller than the counts (the original writes past it) grows |
| `Terrain::rebuildCellBounds` | `0x000640f0 Terrain::RebuildCellBounds` | verified | as BuildCells without the meshes: ComputeCellBounds and bit 0 for each |
| `Terrain::computeCellBounds` | `0x00063e70 Terrain::ComputeCellBounds` | verified | x87 (read in the listing): the centre's x and z `float(cv s 0.5 + origin)`; the samples of rows `min(z0 + r, N - 1)` (the far edge repeats row N - 1) and columns x0..x0+cv, max then min (`h > max`, `h < min`, ordered); minY, midY = float((min + max) 0.5), maxY; `k = float(((cv 0.5) 0.5 cv) 2)` (FILD, FMUL, FMUL, FIMUL, FADD ST0), `k = float(s s k)`; `dy = maxY - midY` stored with a non-popping FST and the square `dy * float(dy)`; radius = float(SqrtClamped(float(dy² + k))); the centre (x, midY, z) |
| `Terrain::cellOrigin` | `0x00062f20 Terrain::GetCellOrigin` | verified | x87: the column and row FILD, FSTP float; the first sample `ftol(c) cv`; size = float(cv s); x and z float(c size) each; Vec3::Set. OpenMA: no cells (a division by zero in the original) fails |
| `Terrain::cellCenter` | `0x00060f40 Terrain::GetCellCenter` | verified | |
| `Terrain::destroyCells` | `0x00066940 Terrain::DestroyCells` | verified | only when initialised: each cell's mesh released, the pool released, the records deleted, the index list released until no reference is left |
| `Terrain::invalidateCells` | `0x000669e0 Terrain::InvalidateCells` | verified | as DestroyCells keeping the records; then the material's shading (gouraud lit, else none) |
| `Terrain::releaseMeshPool` | `0x00065a60` (unnamed), `0x000659d0`, `0x00065930` (STLport erase), `0x00061310`, `0x00061320` (begin, end) | verified | every pooled mesh's slot 29, its wireframe mesh's when there is one, then the pool emptied |
| `Terrain::updateCellVisibility` | `0x00066b60 Terrain::UpdateCellVisibility` | verified | x87: none of its own. Sphere::Set(centre, radius), `0x001f9490 Frustum::ClassifySphere`; outside: the first miss sets bit 31, the second releases a mesh (and clears the bit; without a mesh the bit stays); false. Inside or cut: a mesh made when there is none, bit 31 cleared, true |
| `Terrain::createCellMesh` | `0x000648d0 Terrain::CreateCellMesh` | verified | read in the listing. The timer started; from the pool: the last (mesh, wireframe) pair, its vertex group (mesh slot 8) refilled (not created) and released (slot 9). Else FillCellVertices (created), the index list, EnsureMaterial, all three evaluated; renderer slot 8 with type 1 (strips, flag 0x40) or 0; with flag 0x10000000 the wireframe material, a mesh of type 2 over the same parts, and a TerrainVertexShader (its FVF from the vertex group's slot 4, the colour +0x8ec, +0x14 = 2.0f from MA 0x346418) set on it (slot 7); the vertex group released. A failure releases what was made (the shared index list until no reference is left, the material through ReleaseMaterial: both as the original, on that path) and returns null leaving the timer on the stack. The record takes the meshes, its flags `&= 2`, the bounds recomputed when non-zero; meshes made counted and timed |
| `Terrain::releaseCellMesh` | `0x00066590 Terrain::ReleaseCellMesh`; `0x000663b0` (STLport push_back) | verified | with a mesh: timed; to the pool while it holds fewer than 32 (MA 0x3463f4), else released (both meshes) with the "TOO MANY VERTEX BUFFERS" message once (flag MA 0x3684bc; debug output); the record's meshes cleared; counted |
| `Terrain::render` | `0x000673c0 Terrain::Render` | verified | read in the listing. Only when initialised. The statistics' frame bookkeeping (frame 0: the pool size, reset, a timer; else the last frame's cycles from the timer, reset, a new timer), the draw timer; identity world matrix (`0x00038180`, renderer slot 29); the wireframe material's opacity 0.4f (0x3ecccccd) when there is one; the active camera's frustum (slots 37 and 11); per cell UpdateCellVisibility, a visible cell drawn (slot 32, or 31 with the params) and listed for the wireframe; with flag 0x10000000 the identity again, Z bias 100 and the wireframe meshes. The release totals summed into MA 0x3684c0/0x3684c8 (`totalReleaseCycles`, `totalReleasedMeshes`), the frame count, every 128th frame the pool size. The report (cells in frustum, fps, polygons per second, the totals) is debug output. OpenMA: without a renderer or an active camera nothing is drawn |

### Vertices, normals and indices

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Terrain::fillCellVertices` | `0x00063a30 Terrain::FillCellVertices` | verified | flag 0x20000000 the debug path, else flag 2 the lit path, else the unlit one |
| `Terrain::fillCellVerticesLit` | `0x000636d0 Terrain::FillCellVerticesLit`; `0x00061020`, `0x00061040`, `0x00061060`, `0x00061080` (Vector2 operations) | verified | x87 (read in the listing): renderer slot 11 (0x2003, (cv+1)²) when creating; Lock(2); the UV steps `float((u1 - u0) / N_x)` (FIDIV), the start `float(x0 du + u0)`; the detail origin `start * mult`; per vertex Vec3::Set(float(origin.x + xAcc), P, float(origin.z + zAcc)), uv0 = start + offsets, uv1 = uv0 * mult - detail origin (each component one rounding per operation); the accumulators FSTP float; rows `min(z0 + r, N - 1)`; max then min of y; the cell's bounds; ComputeSmoothNormals into +0xc with stride 40; Unlock. The detail UV starts at 0 in every cell, so where cellVerts * mult / N is not whole the detail textures' pattern breaks along every cell edge: Mission01 (TerrainDetailMult 65, 16-quad cells, 256 quads) breaks by 1/16 of a tile in u and v, the seams on its ravine cliff, which go when the two detail textures are held constant and stay when the base and the overlay's target are. The original's picture (`0x000673c0` Terrain::Render sets no texture transform per cell): tests/engine/terrain `TerrainCells.DetailUvStartsAgainInEveryCell` |
| `Terrain::fillCellVerticesUnlit` | `0x00063420 Terrain::FillCellVerticesUnlit` | verified | x87 (read in the listing in review; an optimised COMDAT): renderer slot 11 (0x2001, (cv+1)²) when creating; Lock(2), then the statistics' timer; the UV steps `float((u1 - u0) / float(N))` and the cell's start UV `float(float(start) du + u0)` stored once before the loops; per vertex y, z = float(origin.z + zAcc), x = float(origin.x + xAcc), uv0 = float(uAcc + start) each, uv1 = float(mult uv0) each (no detail origin); the accumulators stored per step; `y > max`, `y < min` (ordered); midY = float((max + min) 0.5); the unlit count (+0x10) and cycles (+0x30); Unlock. Reached only by an unlit terrain, which no level is |
| `Terrain::fillCellVerticesDebug` | `0x000631d0 Terrain::FillCellVerticesDebug` | verified | x87 (read in the listing): format 9 (16 bytes); the x and z sums on the stack (unrounded); the colour white, then bytes 3, 2, 1, 0 each `ftol(byte * shade)` with `shade = ((h - min) / (max - min)) * 0.75f + 0.1f` (MA 0x2eb7c4, 0x2e8678), the alpha 0xff; bounds as the others. Used for a terrain without a base texture (mode 0); no level is |
| `Terrain::buildCellIndexBuffer`, `writeCellIndices`, `cellIndexCount` | `0x00060630 Terrain::BuildCellIndexBuffer` | verified | x87: none. Made once (renderer slot 12 with the count and no indices), zeroed, the bands of 13 rows (start `min((cv+1)(b+1) 13, (cv+1) cv)`, rows `min(cv - 13b, 13)`), the lead-in, one strip per column with the joins, the band joins; the count `4k + 2cv + 2cv² + 2cv k + 4k(cv - 1) - 2 + 2k`. Tests: every quad's two triangles on the (x, z)-(x+1, z+1) diagonal, nothing else, for cv 1..32 |
| `Terrain::buildCellIndexBufferRows`, `writeCellIndicesRows`, `cellIndexCountRows` | `0x00060360` (named Terrain::BuildCellIndexBufferRows) | verified | x87: none. Bands of 12 columns: a row of degenerate triangles, then two triangles per quad; the count `6cv² + 3cv`. Only without flag 0x40, which SetDefaults always sets |
| `Terrain::computeRowFaceNormals` | `0x000614a0 Terrain::ComputeRowFaceNormals` | verified | x87 (read in the listing; the unrolled and the remaining loop store alike): the two position rows (+0x904 row z, +0x1528 row z + 1), rows and columns clamped to [0, N], x by two float accumulators from float(x s); per quad e1 = b0 - a0 unrounded, e2 = b1 - a1 stored, d = b1 - a0 with dx, dy stored and dz stored by a non-popping FST; n0 = (dz e1y - dy e1z, e1z dx - dz e1x, dy e1x - e1y dx) with the unrounded dz in its first product only, n1 = (dz e2y - dy e2z, e2z dx - dz e2x, dy e2x - e2y dx), each one rounding. The fixed arrays of 259 entries grow in the port |
| `Terrain::computeSmoothNormals` | `0x00061e00 Terrain::ComputeSmoothNormals` | verified | x87 (read in the listing): the face rows above and below (+0x214c, +0x3994) swapped per row; per vertex the 8 terms (above-left both, above-right first doubled, below-left first doubled, below-right both) with the listing's stores: x after 2, 3, 4 and 5 terms, y after 1, 4 and 5, z after 1, 2 and 5; `(z² + y²) + x²` as the float argument of SqrtClamped; `!(len > 1e-6f)` (FCOM, TEST 0x41) gives 0, else 1.0f / len unrounded; each component float(c / len) |
| `Terrain::patchVertexCount`, `patchIndexCount` | `0x00060260 Terrain::PatchVertexCount`, `0x00060290 Terrain::PatchIndexCount` | verified | |
| `Terrain::patchExtent` | `0x000602c0 Terrain::GetPatchExtent` | verified | the samples under both corners (`0x0005ff80`); (hi + 1) - lo |
| `Terrain::buildPatchIndexStrip`, `writePatchIndices` | `0x00060100 Terrain::BuildPatchIndexStrip` | verified | the list's slot 1 (unknown, result unused), Lock, one strip per column, the joins, Unlock |
| `Terrain::fillPatchPositions` | `0x00061b70 Terrain::FillPatchPositions` | verified | x87 (read in the listing): float(x s), float(z s); the x and z sums on the stack; the unrolled loop (columns / 4 groups of four) with the row's z sum stored to float, the rest with it unrounded; y = (yOffset + P) - origin.y unrounded until the store; rows not clamped |
| `Terrain::fillPatchVertices` | `0x00062060 Terrain::FillPatchVertices` | verified | the vertex group's slot 5 (unused) and stride (slot 6), Lock(2), the first sample under `min`, the positions, the smooth normals into +0xc when the FVF has a normal (bit 2), Unlock. OpenMA: without vertex memory (no vertex buffer pool yet) nothing is written |
| `Terrain::buildPatchMesh` | `0x00062150 Terrain::BuildPatchMesh` | verified | the extent, the mesh's vertex group (slot 8) filled and released, its index list (slot 9) written and released |
| `lockOrScratch` (TerrainMesh.cpp) | | openma | the vertex memory of a lock, or scratch memory while a lock gives none (no vertex buffer pool yet), so the fills' bounds stay the original's |

### Materials

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Terrain::ensureMaterial` | `0x00064770 Terrain::EnsureMaterial` | verified | only when initialised; with no material the three textures found (slot 16) and stored without releasing the ones held, UpdateMaterial, the shading (`0x00061350`: 3 lit, 1 not); *out = the material |
| `Terrain::updateMaterial` | `0x00063aa0 Terrain::UpdateMaterial` | verified | read in the listing. The mode from the textures (3, 2, 1, 0); a new mode releases the material (slot 14) and makes one of that type (renderer slot 13). Each mode sets the material's own state to the defaults (`0x0003d550` on the pointer slot 5 returns, E05) and slot 15 with {base, detail, detail 1, level, modulate} (3), {+0x00 unset, !modulate at +0x04, base, detail, level} (2: E05's DETAIL block, read again in the listing at the wave 3 merge), the base binding (1, `0x00033720`); flag 0x20000000 cleared; mode 0: white diffuse, shading 1, opacity 1 with normal blend, the flag set. OpenMA: no material (no renderer, tests) skips the material's calls |
| `Terrain::releaseMaterial`, `releaseTextureSlot` | `0x00060a70` (named Terrain::ReleaseMaterial), `0x00060a30` (named Terrain::ReleaseTextureSlot) | verified | only when initialised and given one: slot 14; the terrain's own material also releases the detail textures unless they are the base, then the base; mode -1 |
| `releaseIndexList`, `releaseVertexGroup` | `0x000609f0` (named Terrain::ReleaseIndexBuffer), `0x00060320` (unnamed) | verified | the list released until no reference is left; the group once, cleared when it was the last |
| `setShading`, `setOpacity`, `createFlatMaterial`, `Terrain::wireframeMaterial` | `0x00061350` (unnamed), `0x000630c0` (named Material::SetOpacity), `0x00063150` (named Terrain::CreateFlatMaterial), `0x00063de0 Terrain::GetWireframeMaterial` | fixed | read in the listing. Shading: a copy of the state with bits 1:0 and mask bit 0 (the local's constructor `0x0003d530` is overwritten). Opacity: SetBlend(mode) (E03's), alpha and mask 0x40 when `opacity != 1 && mode != 1` and the opacity is neither below 0 nor above 1 (doubles; a NaN passes). Review fix: the port's `0 <= opacity && opacity <= 1` rejected a NaN. Flat material: a SOLID material, its state's defaults, the opacity with blend 2 unless 1.0f, the colour as diffuse (slot 6). Wireframe: made once from +0x8ec with alpha 0x3f, opacity 1, shading 3, opacity 0.5f with blend 2 |
| `Terrain::releaseDebugMeshes` | `0x00060f80` (named Terrain::ReleaseDebugMeshes) | verified | +0x8b4..+0x8bc released (slot 29) and cleared; nothing makes them |

### Statistics

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TerrainStats::TerrainStats`, `now` | `0x00067f50` (unnamed), `0x00067d30` (its deque's construction), `0x0002cff0 Cpu::MeasureCyclesPerSecond` (global MA 0x3684d0) | deviation | the counters zero; OpenMA: the time stamp counter is a steady clock's nanoseconds, its rate 1e9 |
| `TerrainStats::resetFrame` | `0x00067c80` (unnamed) | verified | +0x04..+0x34 zero; the frame count, the last frame's cycles and the rate stay |
| `TerrainStats::startTimer`, `stopTimer` | `0x00067ef0`, `0x00067e40` (unnamed); `0x000d3bc0` (deque push_back aux), `0x00063050` (deque iterator) | deviation | the count pushed; popped as the elapsed count. OpenMA: the clock as above; the deque is a vector; popping an empty stack gives 0 (the original reads before its deque) |

### TerrainVertexShader (vtable 0x2ecff4)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TerrainVertexShader::TerrainVertexShader` | `0x00068000 TerrainVertexShader::TerrainVertexShader` | verified | VertexShaderRef's constructor (`0x000357f0`); when the FVF differs from the held 0: the program at MA 0x346420 (read from the user's executable) through renderer slot 59, held (`0x00035990`), then its slot 1 (AddRef: the creation reference is kept too, unlike the overlay quad shader `0x0003c170`, which calls slot 2); then its own AddRef (`0x0002d770`) |
| `~TerrainVertexShader` | slot 0 `0x00068080`, `0x00067ff0` (named GoGuiRenderNode::dtor) | verified | VertexShaderRef's |
| `TerrainVertexShader::apply` | slot 7 `0x000680a0` (named GoGuiRenderNode::ApplyRenderStates) | verified | read in the listing: VertexShaderRef's apply (`0x00035980`); c16 = bytes +0x12, +0x11, +0x10, +0x13 times 1/255 (MA 0x2e97f4), each stored; c17 = +0x14 four times; c10 = the active camera's position (slot 6) with w 1.0f; c19 = 0.004f four times (0x3b83126f); slot 60 for each. OpenMA: no camera leaves c10 at the origin |
| `TerrainVertexShader::setColor` | `0x000681d0` (reassigned from E14) | verified | the D3DCOLOR's bytes 2, 3, 1, 0 at +0x12, +0x13, +0x11, +0x10, then +0x13 = `ftol(alpha * 0.25f)` (MA 0x2eba2c) |
| `TerrainVertexShader::setWidth` | `0x00070b20` (an /OPT:ICF setter of +0x14, named MoeTreeNode::SetOwner) | verified | |

### TerrainSceneNode (vtable 0x31fee8)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TerrainSceneNode::TerrainSceneNode` | `0x002136b0 TerrainSceneNode::TerrainSceneNode` | verified | x87 (read in the listing): SceneNode's constructor, +0x164 the scene manager (World +0x14), +0x168 null, +0x16c the renderer (World +0x28), +0x170 the terrain, type 10; the name string "Terrain" assigned without its hash; half extents `N_z s 0.5`, `(max - min) 0.5`, `N_x s 0.5` with x FSTP float, y FST (non-popping) and z stored for the centre while the sum `(x² + y²) + z²` takes the stored x and the unrounded y and z, as the float argument of SqrtClamped; Sphere::Set; a SphereVolume (`0x001fa7c0`, "Math\Volume" heap) through SetBoundingVolume(volume, 0); flag bit 8 cleared |
| `~TerrainSceneNode` | slot 0 `0x002135b0`, `0x00213490`; the thunks `0x00213590` (Subject), `0x002135a0` (render item) | verified | SceneNode's; the terrain is not deleted |
| `TerrainSceneNode::getInterface` | slot 10 `0x0020e410` (an /OPT:ICF body) | verified | interface 1, the render item at +0x160 |
| `TerrainSceneNode::testFrustum` | slot 19 `0x00213580` (an /OPT:ICF body shared with SkyNode) | verified | 2 |
| `TerrainSceneNode::rayIntersect` | slot 25 `0x00213530` (named TerrainSceneNode::SegmentTest) | verified | the terrain's ray cast; a hit beyond the length given restores it and is no hit; else *hit = this. The original returns the flag in AL; E07's slot is void and nothing in the port reads it |
| `TerrainSceneNode::intersect` | slot 26 `0x002134d0` (named TerrainSceneNode::RayQuery) | fixed | read in the listing: the query's ray (+0x04) with its length (+0x1c); a hit fails only when its distance is beyond the query's (`>`, so a NaN distance hits), else fills type, node, leaf (both this) and distance. Review fix: the port's `!(length <= query.length)` rejected a NaN |
| `TerrainSceneNode::render`, `shadowLight`, `setShadowLight` | render item slot 1 `0x002135d0 TerrainSceneNode::Render`; +0x168 written by `0x000ccc00 BlobShadow::Init` (unit G02) through MATerrain +0x98 | fixed | read in the listing: with a shadow light at +0x168 (BlobShadow::FindShadowLight `0x000ccba0`: the first visible light child of the scene root of kind 2) and material mode 3, the light's slot 48 (LightNode::SetOn `0x0005bea0`, unit E10, an E13 stub) with false and its slot 29 (SceneNode::UpdateTransforms) with true, the scene's global light colour saved and set to the bytes (0, 0, 0, 0xff); Terrain::Render(null); then slot 48 with true, slot 29 with true and the colour restored; both tests read the mode anew. Review fix: the port had taken +0x168 for a renderer (slots 48 SetFogEnable and 29 SetWorldMatrix) that nothing sets; it is the shadow light, set whenever a level has shadow casters. G02/G17 call `setShadowLight` where BlobShadow::Init stores it (G02's `Terrain_SetShadowLight` stub) |
| `prepare`, `renderShadowVolume`, `renderProjectedShadow`, `renderLightmapPass` | render item slots 2 `0x002134c0`, 3 `0x00203230`, 4 `0x0021cca0`, 5 `0x00011690` (/OPT:ICF bodies) | verified | true, true (RenderItem's default), false, true (RenderItem's default) |
| `TerrainSceneNode::isTransparent` | render item slot 6 `0x00213690` (unnamed) | verified | `(accum.bits << 27) >> 29 & 7` (bits 4:2, without the mask) is 2 or 3 |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerE13`, `constructTerrainStatic`, `constructTerrainPlane` | `0x00234560 StaticInit_Object_368414`, `0x00234570 StaticInit_Object_368444` (both `0x00061180`, named TerrainStatic::ctor: four empty Vec3 constructors), `0x00234580 StaticInit_Object_368474`, `0x002345a0 StaticInit_Object_368490` (two empty constructors each) | verified | the objects (0x30, 0x30, 0x1c, 0x1c bytes) have empty constructors and no reader in the executable other than these stubs (xrefs); the slots 35-38 are registered and construct nothing |

## Owned elsewhere, replaced, or reassigned

| MA | What | Where |
| --- | --- | --- |
| `0x00061300`, `0x00061340`, `0x00065c90`, `0x00065930`, `0x000659d0`, `0x00061310`, `0x00061320`, `0x000645d0`, `0x000646a0`, `0x00065b30`, `0x00065d70`, `0x00065f30`, `0x000663b0` | STLport `vector<pair<mgMesh*, mgMesh*>>` (the pool: allocator, construction, erase, begin/end, uninitialised copy and fill, deallocate, destruction, insert overflow, push_back) | replaced by `std::vector` |
| `0x00065ab0`, `0x00065eb0`, `0x00065a30`, `0x000664f0` | STLport `vector<int>` / 4-byte elements (destruction, deallocate, push_back; also called by G02, G04, G13, E17, E18) | replaced by `std::vector` (their callers use `std::vector`) |
| `0x00065a00`, `0x00065e10`, `0x000679b0`, `0x00067a00`, `0x00067a40`, `0x00067a80`, `0x00067c18`, `0x00067c40` | STLport `vector<Vec3>` (deallocate, destruction, copy, uninitialised copy and fill, insert overflow and its unwinding funclet, push_back; callers in E11, E18, G13, G15) | replaced by `std::vector` |
| `0x00065cd0` | STLport `vector` of 0x110-byte records (Terrain +0x8d0's destruction) | not kept (nothing fills the vector) |
| `0x00065b90`, `0x00065c40`, `0x00066220`, `0x00066440`, `0x00066580`, `0x00067cb0`, `0x00067d30`, `0x00067e12`, `0x00063050`, `0x000d3bc0` | STLport `deque<int64>` (the statistics' timer stack: iteration, node deallocation, destruction, map allocation, construction, unwinding, iterator increment, push_back aux) | replaced by `std::vector` in `TerrainStats` |
| `0x00062fd0` | an STLport iterator-like constructor (`*this = p; return this`; only G13's `0x0011d930` calls it) | replaced by the standard library where G13 uses it |
| `0x0005ff00`, `0x00062ff0` | the string compare (`char_traits` compare, String::EqualsCStr) | `std::string_view` equality in `Terrain::setTexture` |
| `0x00048f60`, `0x00048f40`, `0x00049e50` | Vector3 cross, negation and the OBB vtable constructor (COMDATs in unit E06's range) | core's `Vec3::cross`, `Vec3::operator-`, `ma::Obb` |
| `0x00043d40`, `0x0004c6a0` | Vector3 scale in place and scaled copy (COMDATs in E05's and E07's ranges) | core's `Vec3::operator*=`, `operator*` |
| `0x00037bf0`, `0x00038180` | Vector3 add, Matrix4::SetIdentity (unit E03) | E03's `vec3Add`, `setIdentity`, called |
| `0x0002a0c0`, `0x0002ddc0`, `0x000300e0`, `0x00061020`-`0x00061160`, `0x000611c0`, `0x001f5870`, `0x001f58b0`, `0x001f58e0`, `0x001f5c80`, `0x001f6f40`, `0x001f7d20`, `0x001f7d50`, `0x001f8600`, `0x00037c50` | the core math the plan gives the foundation | core (`Vec3`, `Plane`, `Ray`, `Obb`, `math::`) |
| `0x001f9170`, `0x001f90e0`, `0x001f9150`, `0x001f9490`, `0x001fac70`, `0x001fa7c0` | the intersection tests, the frustum test, Sphere::Set, SphereVolume (unit E18) | E18's, called |
| `0x001fb900`, `0x001fbab0`, `0x001fbad0`, `0x001fbb10`, `0x001fbb20`, `0x001fc6e0`, `0x001fcf90`, `0x001fd670` | mgBitmap (fmt) | `fmt::PicImage` and `fmt::allocatePic` |
| `0x00197b70` | an /OPT:ICF Vector2 constructor (named ReticleCaster::ReticleCaster, unit G14) | written as the values |
| `0x00011240`, `0x000119a0`, `0x00011a00`, `0x00011a10` | colour copy, placement new, string size and data (unit G01's range) | written inline |
| `0x00011690`, `0x000117e0` | the debug output and an empty report (nothing in retail) | omitted, commented where called |
| `0x000681d0` | TerrainVertexShader::SetColor, in E14's range | reassigned to E13 (E14's record) |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the vertex buffer pool (`0x00045a00`-`0x00046b88`) | vertex memory for the cells, so that the terrain draws | unassigned between E04 and E05 |
| `0x001fe1e0` (fmt-owned) | WinBMP::LoadBMP, for a named height map | a BMP reader in fmt; never used by the retail data |
| a hardware reference | GetHeight's results are checked against an independent reference of the x87 sequence (world.md 2.4), not against the console | a dump from the original |

## Names

Corrections for `local/re/names/_merged.tsv`: `0x00067ff0`
TerrainVertexShader::~TerrainVertexShader (was GoGuiRenderNode::dtor),
`0x00068080` TerrainVertexShader::`scalar deleting dtor', `0x000680a0`
TerrainVertexShader::Apply (was GoGuiRenderNode::ApplyRenderStates),
`0x000681d0` TerrainVertexShader::SetColor, `0x0005ff80`
Terrain::SampleIndexAt, `0x0005ff20` Terrain::PaletteIndexOf, `0x00060320`
Terrain::ReleaseVertexGroup, `0x00061350` Terrain::SetMaterialShading,
`0x000630c0` Terrain::SetMaterialOpacity, `0x00061220`
Terrain::GetSampleSpacing, `0x00061240` Terrain::GetMinHeight,
`0x00061260` Terrain::GetMaxHeight, `0x00065a60` Terrain::ReleaseMeshPool,
`0x00067f50` TerrainStats::TerrainStats, `0x00067c80`
TerrainStats::ResetFrame, `0x00067ef0` TerrainStats::StartTimer,
`0x00067e40` TerrainStats::StopTimer, `0x00066440`
TerrainStats::~TerrainStats, `0x00213490`
TerrainSceneNode::~TerrainSceneNode, `0x00213580`
TerrainSceneNode::TestFrustum (an ICF "return 2"), `0x00213690`
TerrainSceneNode::IsTransparent, `0x002134d0` TerrainSceneNode::Intersect
(was RayQuery; slot 26), `0x00213530` TerrainSceneNode::RayIntersect (was
SegmentTest; slot 25); and the `maybe_` prefixes of `0x00060360`,
`0x000609f0`, `0x00060a30`, `0x00060a70`, `0x00060f80`, `0x00063150`,
`0x00063de0`, `0x00061180`, `0x00062200` confirmed.

## Review

Read again in the listing by the unit's reviewer (operation order, float
stores, constants, compare polarity, slots): `0x000628a0` GetHeight,
`0x00062ad0` GetHeightAndNormal, `0x0005ff80` SampleIndexAt, `0x0005ff20`
PaletteIndexOf, `0x000625d0` RayHitsCell, `0x000642b0` RayMarchStep,
`0x00064d50` RayIntersect, `0x00062f20` GetCellOrigin, `0x00063e70`
ComputeCellBounds, `0x00062220` LoadHeightCurve, `0x00060ee0`
RebuildHeightPalette, `0x00060b40` EnsureHeightRows, `0x000636d0`
FillCellVerticesLit, `0x00063420` FillCellVerticesUnlit, `0x000631d0`
FillCellVerticesDebug, `0x000614a0` ComputeRowFaceNormals, `0x00061e00`
ComputeSmoothNormals, `0x00061b70` FillPatchPositions, `0x000648d0`
CreateCellMesh, `0x00066590` ReleaseCellMesh, `0x00066b60`
UpdateCellVisibility, `0x000673c0` Render, `0x000630c0` and `0x00063150`
(opacity, flat material), `0x00066dc0` SetSampleSpacing, `0x00067320`
SetDetailParams, `0x00068000`, `0x000680a0` and `0x000681d0` (the
wireframe shader), `0x002136b0`, `0x002134d0`, `0x00213530` and
`0x002135d0` (the scene node), and the constants they load. Fixed: the NaN
polarity of RayMarchStep's three compares, RayIntersect's under-the-ground
test, the scene query's distance test and the material opacity's range
tests; TerrainSceneNode +0x168 (the blob shadows' light, not a renderer);
the unlit fill read in the listing (its start UV is stored once).

## Summary

verified 68, fixed 5, deviation 5, inferred 0, open 0, openma 2 (80 rows;
most rows cover more than one function); 17 rows owned elsewhere, replaced
or reassigned; missing 3.

Tests: the samplers bit for bit against an independent reference of
world.md 2.4 on synthetic heightfields (padding bytes included) and on all
50 retail level heightfields (5000 random points each), the 27147 nodes of
the 20 mech path graphs (median height above the ground exactly 2.000;
17781 of them exactly), GetHeightAndNormal's normal against the triangle's
geometric normal, the ray casts (straight down, from under the ground, a
slanted ray marched and bisected to 0.01, a ray going up given up), the
cells' origins, bounds and visibility marks, both index builders and the
patch strips covering every quad with the sampler's diagonal, the patch
positions, the smooth normals of flat and sloped ground, the scene node's
constructor and queries, the shader's colour rule, the statistics' timer
stack and a draw without a camera.
