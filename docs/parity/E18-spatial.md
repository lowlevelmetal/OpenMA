# Parity record: E18 (math library part 2: intersection tests, bounding volumes; the spatial database)

## Scope

Unit E18 of the port plan: the second half of the engine math library
(0x001f8a80-0x001fb900 and 0x0021ed50-0x0021efe0: plane, ray, sphere,
triangle, box and mesh tests, the frustum's sphere test and corners, the 2D
circle tests), the scene's bounding volumes (CompoundVolume, SphereVolume,
OBBVolume and their abstract base) and the spatial database
(0x00203210-0x002063ea: the SDS interface, DummySDS, the loose quadtree
LQTSDS with LooseQuadTree and QuadHeap).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/spatial/Sphere.h/.cpp` | 43 / 55 | P | `Sphere::Set`, `Merge`, `TransformCenter` 0x001fac70-0x001facf2 |
| `src/engine/spatial/Intersect.h/.cpp` | 127 / 541 | P | the tests 0x001f8d40-0x001fa740 |
| `src/engine/spatial/Circle.h/.cpp` | 46 / 61 | P | `Circle::Classify` 0x0021ee90, the 2D ray test 0x0021ef00 |
| `src/engine/spatial/Frustum.h/.cpp` | 58 / 73 | P | 0x001f9440, 0x001f9490, 0x0021ed50 |
| `src/engine/spatial/BoundingVolume.h/.cpp` | 211 / 304 | P | the volume classes (vtables 0x2eba88, 0x31a620, 0x31a638, 0x31a650) |
| `src/engine/spatial/SDS.h` | 68 | P | the interface (vtable 0x31aa04), the handles |
| `src/engine/spatial/DummySDS.h/.cpp` | 63 / 103 | P | DummySDS (vtable 0x31aa30) |
| `src/engine/spatial/LQTSDS.h/.cpp` | 86 / 205 | P | LQTSDS (vtable 0x31aaa0), its handles, `SDS::BoundingCircleXZ` |
| `src/engine/spatial/LooseQuadTree.h/.cpp` | 70 / 100 | P | LooseQuadTree |
| `src/engine/spatial/QuadHeap.h/.cpp` | 160 / 395 | P | QuadHeap, QuadHeapCell, the level statistics |
| `src/engine/spatial/E18Pending.h/.cpp` | 17 / 15 | O | the unit's `MA_PENDING` stubs |
| `tests/engine/spatial/*` | 821 | O | unit tests on synthetic shapes and layouts (no retail data needed) |

Classes: `BoundingVolume` (vtable 0x2eba88, 6 slots; the analysis called
it "Sphere": it is the volumes' abstract base, its slot 0 the base's scalar
deleting destructor 0x0004c7b0, its destructor body 0x001fb430), `SphereVolume`
(0x31a638, 0x24 bytes), `OBBVolume` (0x31a650, 0x94 bytes), `CompoundVolume`
(0x31a620, 0x20 bytes).

Classes of the spatial database: the interface `SDS` (vtable 0x31aa04,
11 slots, `Class_31aa04` in the analysis), `DummySDS` (0x31aa30), `LQTSDS`
(0x31aaa0, 0x24 bytes), `LooseQuadTree` (0x20 bytes), `QuadHeap` (0x40c
bytes), `QuadHeapCell` (0x10 bytes) and the handle `LQTHandle` (0x1c bytes).
E18 registers no class and has no static initialiser, so it has no
`.regunit`.

Numerics: every function that loads, stores or compares a float was read in
assembly (objdump of carved ranges, REA `procedure_assembly`); the
integer-only functions of the spatial database (cell flags, lists, sizes)
were read in pseudocode, and the Morton walks of CellRef and
GatherLevelStats in assembly. The ports keep x87 intermediates in `X87` and
round where the original stores (`FSTP`/`FST` dword, by-value float
arguments, the `FILD`/`FSTP` of a cell count); `_ftol` is core's `ftol32`.
Comparisons keep the original's polarity, so NaNs take the same branches;
each NaN-relevant branch is noted in the header comments.

x87 review list: `0x001f8f00` and `0x0021ef00` (FSQRT through Math::Sqrt)
were read store by store (rows below); `0x001fb780` is core's (below). The
FastLength3 callers `0x001fb2d0`, `0x001fb320` and the `_ftol` callers
`0x00204600`, `0x002048d0`, `0x002056b0` were read in assembly.

## Functions

### Math library and volumes

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Sphere::set` | `0x001fac70 Sphere::Set` | verified | |
| `Sphere::merge` | `0x001face0 Sphere::Merge` | verified | offset stored as floats, dr unrounded; merge when !(dr² >= s) (NaN merges), copy when dr >= 0; centre x unrounded product, y and z through spills; radius ((r + r') + len) * 0.5f |
| `Sphere::transformCenter` | `0x001faca0` (unnamed) | verified | Matrix4::TransformPoint (core) |
| `planePlaneIntersection` | `0x001f8d40` (unnamed) | verified | aa, ab, bb, det stored; \|det\| < 1e-6f (0x2ea0d0) fails; c1, c2 through the unrounded reciprocal, stored; point sums with the original's spills; Vec3::Cross (0x000610d0, core's `cross`), Ray::Set |
| `spheresOverlap` | `0x001f8eb0` (unnamed) | verified | all on the stack; ((dz² + dx²) + dy²); NaN overlaps |
| `raySphere` | `0x001f8f00` (unnamed) | verified | x87: projection, distance² and r² stored; h and the root unrounded; t stored; the normal's reciprocal FST (x unrounded, y and z rounded), z offset spilled |
| `rayPlane` | `0x001f9080` (unnamed) | verified | the denominator FST: compared unrounded, divided rounded |
| `rayPlaneForward` | `0x001f90e0` (unnamed) | verified | unrounded denominator; *t written before the sign test; t >= 0 |
| `obbRayTest` | `0x001f9150` (unnamed) | verified | slot 1 of the box: both implementations (0x001f76a0 for 0x2eba0c, 0x001f8660 → 0x001fa130 for 0x2eba14) are `rayHitsObb`; core's `Obb` has no vtable |
| `rayTriangle` | `0x001f9170` (unnamed) | verified | Moller-Trumbore; edges and p stored, det stored, \|det\| < 0.0002f misses, 1/det stored; s.z and q.z unrounded in their first products (FST); u compared unrounded then float(u) > 1, float(u) + v > 1 |
| `sphereObbOverlap` | `0x001f9380` (unnamed) | verified | offset stored; each projection stored for Math::Abs; excess² accumulated as a float; sum <= r² (NaN fails) |
| `pointTriangleDistSq` | `0x001f95b0 Math::SegmentTriangleIntersect` (low-confidence name) → `Math::PointTriangleDistSq` | verified | Eberly's seven regions, branch for branch (the original's NaN routing differs between regions 4 and 5 for d, kept); E0 on the stack, E1, D and a..f stored, det = \|float(ca - bb)\|; s and t as each region leaves them (region 0: s rounded, t not; regions 1, 2: s rounded, t = 1 - s; region 6: t and s unrounded); returns Math::Abs of the stored distance. Callers: G20 building cutter |
| `rayObb` | `0x001f9cf0` (unnamed) | fixed | Vector3::NearlyEqual (0x0004c6d0, core's `Vec3::nearlyEqual`) on the direction. Fixed at integration: the unit's local copy tested each difference below the tolerance, the original at or below it (`TEST AH,41h`/`JP` after `FCOMP`, assembly read), with the difference rounded to float as core's does; a direction component of exactly 0.0002f now counts as zero; slab planes through the centre via 0x001f90e0 (result ignored, as the original); parallel faces via Plane::Set (core) with the original's spills; near/far stored as floats; 1e38 bounds (0x7e967699); normal flipped by * -1.0f (0x2e8dc4). Deviation only in an unreachable case: the original indexes with its "none" axis 10, OpenMA leaves the normal unwritten |
| `rayHitsObb` | `0x001fa130` (unnamed) | verified | the copy into a 0x2eba0c box is not needed |
| `rayMesh` | `0x001fa320 OBB::FitPoints` (low-confidence name) → `Math::RayMeshIntersect` | verified | it is a ray and indexed-mesh test (E08's Object3D picking): up = +X, +Y when \|up . dir\| < 0.001 (a double, 0x2eca58); the split plane through the origin; triangles straddling it tested with 0x001f9170; nearest or first hit. The original's static side vector (0x4f7fe4, freed by the atexit 0x00238420) is a local here; its t, vertex and normal outputs are the `MeshHit` fields (the original's normal reads its vertex outputs, null pointers there crash it) |
| `classify` | `0x0021ee90 Circle::Classify` | verified | (cell, query); d² = dx² + dz² unrounded |
| `rayCircle` | `0x0021ef00` (unnamed) | verified | x87 (transcendental list: FSQRT through Math::Sqrt): projection, distance², r² stored; the root of float(rr - h); t stored |
| `classifySpherePlane` | `0x001f9440 Frustum::ClassifySpherePlane` | verified | ((nz cz + ny cy) + nx cx) + d unrounded |
| `classifySphere`, `frustumCullCounters` | `0x001f9490 Frustum::ClassifySphere` | fixed | the near plane inline with the same sum; counters 0x4f7fe0, 0x4f7fdc, 0x4f7fd8, 0x4f7fd4, 0x4f7fd0, 0x4f7fcc per plane. Fixed in review: only the first five planes' results (1 or 2) are ORed into the answer, the last plane's (planes[5], +0x98) is tested for Outside and dropped, so a sphere only it cuts is Inside; the port had ORed all six |
| `Frustum::cornerPoints` | `0x0021ed50 Frustum::GetCornerPoints` | verified | lines (4,2), (2,5), (5,3), (3,4) with 0x001f8d40, cut by the near then the far plane (0x001f9080, Ray::PointAt); the results of both tests ignored as in the original (zero-initialised here where the original reads uninitialised stack) |
| `BoundingVolume::~BoundingVolume` | `0x0004c7b0 Sphere::`scalar deleting dtor'` → `BoundingVolume::`scalar deleting dtor'`, `0x001fb430` (unnamed) → `BoundingVolume::~BoundingVolume` | verified | the base resets its vtable |
| `BoundingVolume::mergeBounds` | `0x001fa7a0` (unnamed) | verified | Sphere::Merge of the world spheres (SceneNode::UpdateBounds, mgFX) |
| `SphereVolume::SphereVolume()` | `0x001fa8d0 SphereVolume::SphereVolumeDefault` | verified | 0.0002f at the origin |
| `SphereVolume::SphereVolume(const Sphere&)` | `0x001fa7c0 SphereVolume::SphereVolume` | verified | |
| `SphereVolume::clone` | `0x001fa830` (unnamed) | verified | the inlined Volume::operator new (the class operator new below) |
| `SphereVolume::transform` | `0x001fa740` (unnamed) | verified | no scale on the radius |
| `SphereVolume::kind` | `0x00105c20` (shared return 0) | verified | |
| `SphereVolume::intersect` | `0x001fab50` (unnamed) | verified | kind > 0 hands over with flip toggled; contact {other - this, other} or flipped {this - other, this}; `precise` unused |
| `SphereVolume::intersectRay` | `0x001fa780` (unnamed) | verified | |
| `SphereVolume` / `OBBVolume` destructors | `0x001fa810` (unnamed, shared scalar deleting dtor) | verified | |
| `OBBVolume::OBBVolume` | `0x001fb320 OBBVolume::OBBVolume` | verified | x87 (FastLength3 list): the radius float(Math::FastLength3(extents)) stored by the push to Sphere::Set |
| `OBBVolume::clone` | `0x001fb440` (unnamed) | verified | from the local box |
| `OBBVolume::transform` | `0x001fb2d0` (unnamed) | verified | x87 (FastLength3 list): OBB::Transform (core 0x001f75f0), then the radius stored as above |
| `OBBVolume::kind` | `0x001fae00` (shared return 1) | verified | |
| `OBBVolume::intersect` | `0x001fb4f0` (unnamed) | verified | kind > 1 hands over; precise < 1 spheres, else 0x001f9380 or OBB::Intersects (core 0x001f76c0); sphere contacts {this - other, other} / flipped {other - this, this} (the reverse of SphereVolume's, kept); box contacts from 0x001fae10 |
| `OBBVolume::intersectRay` | `0x001fb2b0` (unnamed) | verified | |
| `OBBVolume::faceNormalToward` | `0x001fae10` (unnamed) | verified | e a: x, y stored, z unrounded; face tests with the original's spills; the mean: x summed on the stack, y and z spilled; 1/count FST (x unrounded, y and z rounded) |
| `CompoundVolume::CompoundVolume` | `0x001f8a80 CompoundVolume::CompoundVolume` | verified | |
| `CompoundVolume::~CompoundVolume` | `0x001f8ad0` (unnamed), `0x001f8bb0` (scalar deleting) | verified | parts deleted in order |
| `CompoundVolume::add` | `0x001f8bd0 CompoundVolume::Add` | verified | owns the part |
| `CompoundVolume::part` | `0x001f8830` (unnamed; listed under core) | verified | null past the end |
| `CompoundVolume::updateBounds` | `0x001f8860` (unnamed; listed under core) | verified | |
| `CompoundVolume::clone` | `0x001f8c30` (unnamed) | verified | the clone's sphere starts as the empty compound's 0.0002f sphere at the origin (a quirk: it then also encloses the origin until the next transform) |
| `CompoundVolume::transform` | `0x001f8690` (unnamed; listed under core) | verified | |
| `CompoundVolume::kind` | `0x001f8680` (unnamed; listed under core) | verified | |
| `CompoundVolume::intersect` | `0x001f8740` (unnamed; listed under core) | verified | |
| `CompoundVolume::intersectRay` | `0x001f8790` (unnamed; listed under core) | verified | *t = 1e38 first; best: none yet, 2 over 1, or same kind and nearer |
| `BoundingVolume::operator new`, `operator delete` | `0x0004c750 Volume::operator new` (unit E07's `volumeOperatorNew`, inlined by the clones `0x001fa830`, `0x001fb440`, `0x001f8c30`) | verified | the "Math\Volume" heap (0x4f7fc8) made on first use with flag 0x1000 (E01's `mem::createHeap`); the memory is the C++ allocator's |
| `e18pending::vec2Normalize` | `0x00196aa0` (unnamed, G09) | openma | pending stub |

### The spatial database

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SDS::~SDS` | `0x00203210` (unnamed) | verified | the interface's scalar deleting dtor |
| `DummySDS::DummySDS`, `~DummySDS` | `0x002032e0 DummySDS::DummySDS`, `0x00203330 DummySDS::~DummySDS`, `0x002033b0` (scalar deleting) | verified | the list cleared when not empty (`0x0004b900`, an STLport list clear that E07's names call SceneMgr::ClearCameraList, and `0x00052960`) |
| `DummySDS::insert` | `0x002033d0 DummySDS::Insert` | verified | the object appended; a new {object, 0} handle |
| `DummySDS::remove` | `0x00203290 DummySDS::Remove` | verified | the first entry holding the object unlinked, the handle freed; false keeps the handle |
| `DummySDS::update` | `0x00203230` (shared return true) | verified | |
| `DummySDS::queryFrustum` | `0x00203240 DummySDS::QueryFrustum` | verified | QueryAll |
| `DummySDS::querySphere`, `queryRay` | `0x00203250 DummySDS::QuerySphere` (slots 5 and 6) | verified | QueryAll |
| `DummySDS::queryHandle` | `0x00203490 DummySDS::QueryExcluding` | verified | |
| `DummySDS::queryAll` | `0x002034b0 DummySDS::QueryAll` | verified | Collect with exclusion 0: null objects are left out |
| `DummySDS::collect` | `0x00203420 DummySDS::Collect` | verified | |
| `DummySDS::memoryUsage` | `0x00203260 DummySDS::GetMemoryUsage` | verified | 0xc per entry + 8 |
| `DummySDS::stats` | `0x002034c0 DummySDS::GetStats` | verified | "Dummy SDS. No stats." |
| `DummySDS::m_handles` | | openma | the handles are owned by the database and freed with it; the original leaves handles never removed allocated |
| `LQTSDS::LQTSDS` | `0x00203820 LQTSDS::LQTSDS` | verified | (origin, side, levels); root radius float(SqrtClamped(float(side² + side²))), centre origin + side * 0.5f |
| `LQTSDS::~LQTSDS` | `0x00203660 LQTSDS::~LQTSDS`, `0x00203900 LQTSDS::`scalar deleting dtor'` | verified | the tree's cells free the handles still filed |
| `LQTSDS::create` | `0x00203620 LQTSDS::operator new` | verified | "SDS\SDSLooseQuadTree" (0x517bd8) through E01's `mem::createHeap`, no flags |
| `LQTSDS::insert` (with `newHandle`) | `0x00203920 LQTSDS::Insert`, `0x002034f0 LQTHandle::operator new` | verified | radius == 0 → 1e-6f (0x358637bd); the handle keeps (x, z, radius); flag 2 places it with the side; a failed filing frees the handle. The MemPool (0x1c bytes, 256 per block; E01's `MemPool` 0x00027c60, 0x00027cc0, 0x00027b30, 0x00027ba0) is the system allocator here (boot map section 7: pools are not emulated); the "SDS\SDSLQTHandle" heap goes through E01's `mem::createHeap` |
| `LQTSDS::remove` | `0x00203590 LQTSDS::Remove` | verified | frees the handle only when it was unfiled |
| `LQTSDS::update` | `0x002039e0 LQTSDS::Update` | verified | (x, z, radius) recorded first; a static handle leaves the root |
| `LQTSDS::queryFrustum` | `0x00203fc0 LQTSDS::QueryFrustum` | verified | corners (0x0021ed50), BoundingCircleXZ, the circle query with no exclusion |
| `LQTSDS::querySphere` | `0x00203720 LQTSDS::QuerySphere` | verified | radius == 0 → 1e-6f |
| `LQTSDS::queryRay` | `0x002037a0 LQTSDS::QueryRay` | verified | the XZ direction normalized by `0x00196aa0` (G09, pending: until it lands the length is 0 and the direction unnormalized), length = float(float(lengthXZ) * length) |
| `LQTSDS::queryHandle` | `0x002036c0 LQTSDS::QueryHandle` | verified | exclusion = the handle's object, lost in cells wholly inside (kept quirk) |
| `LQTSDS::queryAll` | `0x002035c0 LQTSDS::QueryAll` | verified | CollectSubtree from the root |
| `LQTSDS::memoryUsage` | `0x00203610 LQTSDS::GetMemoryUsage` | verified | the original's sizes (+0x24, +0x20, +0x40c, 0x10 per cell, 0x20 per handle) |
| `LQTSDS::stats` | `0x00204070 LQTSDS::DumpStats` | verified | the original's lines and formats, each formatted into a 256-byte buffer |
| `LQTSDS::boundingCircleXZ` | `0x00203cf0 SDS::BoundingCircleXZ` | verified | sums spilled as floats each step; 1/n unrounded (x: inv * sum, z: sum * inv); distance² compared unrounded against the float maximum; SqrtClamped of the float maximum |
| `LooseQuadTree::LooseQuadTree`, `create` | `0x00205930 LooseQuadTree::LooseQuadTree`, `0x00205640 LooseQuadTree::operator new` | verified | radii 1e38, side * 0.5f, halving; "SDS\LooseQuadTree" (0x517be4) |
| `LooseQuadTree::~LooseQuadTree` | `0x002058d0 LooseQuadTree::~LooseQuadTree` | verified | |
| `LooseQuadTree::locateCell` | `0x002056b0 LooseQuadTree::LocateCell` | verified | x87 and _ftol: the level by strict radius < radii[k] from the deepest; n = float(2^L) stored; 1/(side/n) unrounded; fx, fz stored; outside [0, n) (ordered tests) → root with 0, 0; truncation |
| `LooseQuadTree::insert`, `insertAt`, `move`, `remove` | `0x00205800`, `0x002055e0`, `0x00205860`, `0x00205680` | verified | Move compares only the cell index |
| `LooseQuadTree::collectStats` | `0x002057a0 LooseQuadTree::CollectStats` | verified | level 0's radius -1; OpenMA skips that write for an empty vector (the original would write through null) |
| `LooseQuadTree::memoryUsage` | `0x00205630 LooseQuadTree::GetMemoryUsage` | verified | + 0x20 |
| `QuadHeap::QuadHeap`, `create` | `0x00205260 QuadHeap::QuadHeap`, `0x002047a0 QuadHeap::operator new`, `0x00206330 QuadHeap::AllocCells` | verified | Σ 4^k cells; "SDS\QuadHeap" (0x517bdc) and "SDS\QuadHeapElem" (0x517be8) |
| `QuadHeap::~QuadHeap` | `0x00204560 QuadHeap::~QuadHeap` | verified | |
| `QuadHeap::buildMortonTable` | `0x00204590 QuadHeap::BuildMortonTable` | verified | |
| `QuadHeap::root` | `0x002045e0 QuadHeap::RootRef` | verified | |
| `QuadHeap::cell`, `levelBase` | `0x00204600 QuadHeap::CellRef` | verified | x87 and _ftol: base = _ftol(float(4^L) * 0.33333334f (0x2eea64)) with the product unrounded; the per-byte Morton OR as the original (only the low byte interleaves) |
| `QuadHeap::insert`, `remove` | `0x00205420 QuadHeap::Insert`, `0x00204e00 QuadHeap::Remove` | verified | the walk up tests the old flags of the cell it leaves |
| `QuadHeapCell::QuadHeapCell`, `~QuadHeapCell`, `remove`, `memoryUsage` | `0x00205240`, `0x00206380`, `0x00204d90`, `0x00206370` | verified | Remove searches from the back and keeps the others' order |
| `QuadHeap::collectCell` | `0x00205a90 QuadHeap::CollectCell` | verified | the exclusion compares the objects (null excluded when the exclusion is 0) |
| `QuadHeap::collectCellCircle` | `0x00205b10 QuadHeap::CollectCellCircle` | verified | (dz² + dx²) < (r + rq)², unrounded, strict |
| `QuadHeap::collectSubtree` | `0x00205eb0 QuadHeap::CollectSubtree` | verified | pre-order; the original's sibling step kept |
| `QuadHeap::queryRayRec` | `0x00205bd0 QuadHeap::QueryRayRec` | verified | child circles centre ± float(side * 0.25f), radius float(r * 0.5f), side float(side * 0.5f); a cell's objects are taken without tests |
| `QuadHeap::queryCircleRec` | `0x00206010 QuadHeap::QueryCircleRec` | verified | Inside → CollectSubtree with exclusion 0; the root level's objects without the circle test |
| `QuadHeap::memoryUsage`, `memoryUsageRec` | `0x00204810 QuadHeap::GetMemoryUsage`, `0x00204690 QuadHeap::GetMemoryUsageRec` | verified | the original's "child or self" selection kept |
| `QuadHeap::collectStats` | `0x00205560 QuadHeap::CollectStats` | verified | blank stats with minimum 100000 |
| `QuadHeap::gatherLevelStats` | `0x002048d0 QuadHeap::GatherLevelStats` | verified | x87 and _ftol: the level's base as CellRef; rows by the odd-bit increment, cells by the even-bit increment, both clamped to the level; bins (n 5) / (max + 1); the average (double)objects / cells stored |

## Replaced by std::vector

| MA | What |
| --- | --- |
| `0x00203a50 vector_vec2_copy`, `0x00203a80 vector_vec2_fill`, `0x00203b60 vector_vec2_insert_overflow`, `0x00203ccf` (unwind handler) | BoundingCircleXZ's vector of XZ pairs (the same template serves E03, E11, G20 and G23) |
| `0x00203ab0`, `0x00203af0`, `0x002047e0`, `0x00204830`, `0x00204880`, `0x00204e90`, `0x00204ec0`, `0x00205080`, `0x00205300`, `0x00205500`, `0x00205214` (unwind handler) | the vector of LevelStats (deallocate, destroy, copy, fill, insert, resize) |
| `0x001fab00` (unnamed) | vector<VolumeContact>::push_back, in the volume tests |

## Listed under core in units.json, ported here

core.md lists "0x001f8a80-0x001fb4f0 CompoundVolume, SphereVolume, OBBVolume,
..." under Missing as belonging to the scene, and units.json gives the
compound's members below 0x001f8a80 to core. They are part of the volume
classes and are ported with them: `0x001f8680`, `0x001f8690`, `0x001f8740`,
`0x001f8790`, `0x001f8830`, `0x001f8860` (rows above). The box classes' own
vtable functions `0x001f71e0` (the eight corners, slot 0 of 0x2eba04,
0x2eba0c and 0x2eba14), `0x001f76a0` and `0x001f8660` (slot 1, the ray test,
whose behaviour is `rayHitsObb`) stay core's; OpenMA's `Obb` has no vtable.
Core-owned helpers this unit calls: `0x0004c6d0 Vector3::NearlyEqual`
(core's `Vec3::nearlyEqual`, added with unit E07; it replaced the unit's
local copy at integration), and two core has not ported, `0x000610d0
Vec3::Cross` (core's `Vec3::cross` computes the same) and `0x000300e0
Vec3::Sub` (`Vec3::operator-`).

## Ported by core

| MA | OpenMA |
| --- | --- |
| `0x001f9bb0 Math::PointSegmentDistSq`, `0x001f9cc0 Math::PointSegmentDist` | `ma::pointSegmentDistSq`, `pointSegmentDist` (docs/parity/core.md) |
| `0x001fb720 Quaternion::Normalize`, `0x001fb780 Quaternion::ToAxisAngle` (on E18's x87 review list: its assembly was read again here and matches core's port: angle = float(2 Math::Acos(w)), the divisor float(SqrtClamped(float(1 - w²))) or 1 when below 0.0002f, the reciprocal unrounded), `0x001fb800 Quaternion::ToMatrix` | `Quat::normalize`, `toAxisAngle`, `toMatrix` |
| `0x001fb830 Matrix3::FromMinor`, `0x001fb8c0 Matrix3::Determinant` | `Mat33::minorOf`, `determinant` |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x00196aa0` (G09) | the 2D normalize QueryRay calls | G09; until then `LQTSDS::queryRay` runs with length 0 (the ray walk itself is tested through `QuadHeap::queryRayRec`) |

## Summary

verified 93, fixed 2, deviation 0, inferred 0, open 0, openma 2 (rows;
several rows cover more than one function); 15 STLport functions and one
inlined push_back replaced by std::vector; 7 functions ported by core;
missing 1 (another unit's function this unit calls through a pending stub).
E01's heaps (`mem::createHeap`) are called directly since wave 1's
integration.
