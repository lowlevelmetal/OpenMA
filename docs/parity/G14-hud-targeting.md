# Parity record: G14 (the player's HUD logic and targeting: MAPlayerHUD, PlayerTargeting, the reticle and its caster, the target finder, the engage cone and cylinder)

## Scope

Unit G14 of the port plan: how the player's weapons find what they aim at
and what the player sees of it (local/re/maps/camera.md 10-14, corrected
below).

* `PlayerTargeting` (vtable 0x3126f8, 27 slots, 0xe8 bytes) is the aim
  object the weapons and the controllers know: the camera (entity, UID,
  node), the vehicle and its torso, the selected group's muzzle offset and
  active barrels, the target list the loadout fires at (+0x3c, unit G43's
  `TargetList`), the sticky lock the trigger holds, fire enabled, targeting
  disabled, the aim pitch limits.
* `MAPlayerHUD` (vtable 0x311590, 27 slots, 0x268 bytes) is MAPlayer +0xf4:
  each game frame it aims the mech's ray (body and torso angles) and the
  reticle's ray (the camera ray through the point half across and 0.35 down
  the viewport, moved out to the mech's depth), acquires targets, keeps their
  lock timers and aim points, gives the controllers the stick slow-down (0.3
  while targets are assigned) and places the lock markers and objective
  carats; it draws the reticle and the targets' information, and the markers
  per view.
* `TargetFinder` (0x28 bytes): the spatial query around the line from the
  camera to the aim point, the engage cone and cylinder filters, the
  reticle hit, STLport's sort by score, the line-of-fire assignment.
* `EngageCone` (0x34 bytes) and `EngageCylinder` (0x20 bytes).
* `ReticleCaster` (8 bytes) and the targeting ray filter object (vtable
  0x3120f8, its only slot unit G20's `TargetRayFilter::Accept`).
* `Reticle` (vtable 0x3120fc, one slot, 0xf0 bytes, embedded at HUD+0x168):
  the shells, cores, the name font, 8 lock markers and 10 carats.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/hud/EngageVolumes.h/.cpp` | 53 / 90 | P | 0x0019ab10-0x0019adcc |
| `src/game/hud/ReticleCaster.h/.cpp` | 68 / 77 | P | 0x00197b70-0x00197d53, the filter object (vtable 0x3120f8) |
| `src/game/hud/TargetFinder.h/.cpp` | 127 / 300 | P | 0x001997e0-0x0019ab0f, 0x00186d80 |
| `src/game/hud/Reticle.h/.cpp` | 159 / 580 | P | 0x00197d60-0x001992fc, vtable 0x3120fc |
| `src/game/hud/PlayerTargeting.h/.cpp` | 163 / 154 | P | 0x00199300-0x001997d8, 0x001852a0-0x00185330, vtable 0x3126f8 |
| `src/game/hud/MAPlayerHUD.h/.cpp` | 214 / 745 | P | 0x001850a0-0x00186ece (but 0x001852a0-0x00185330), vtable 0x311590 |
| `src/game/hud/G14Pending.h/.cpp` | 181 / 287 | O | the pending stubs (PLAN 4.7) |
| `tests/game/hud/test_hud.cpp` | 553 | O | unit tests |

Original address ranges (units.json): 0x1850a0-0x186ece and
0x197b70-0x19b2fb; 130 functions. 121 are ported here (0x00197b70, the
/OPT:ICF two-word constructor, is also cited by the terrain, unit E13); the
nine in 0x0019add0-0x0019b2fb are unit G17's (below).

There is no static initialiser and no registered class in the unit (no
`.regunit`): the HUD is made by `MAPlayer::CreateHUD` (MA 0x000d3580).

How it was read: every function with REA's pseudocode (the export, then a
fresh batch for the slots and the frame order); the assembly of every
function that computes, stores or compares floats or whose arguments the
pseudocode lost: 0x0019ab10 (the x87 review entry), 0x0019ac00, 0x0019ac90,
0x00199910, 0x00199990, 0x00199aa0, 0x00199b10, 0x00199cd0, 0x00199e10,
0x0019a790, 0x0019a8b0, 0x0019a9c0, 0x00197bc0, 0x00197cd0, 0x00197e40,
0x00197f40, 0x00198100, 0x001981e0, 0x001982d0, 0x00198520, 0x00198620,
0x00198700, 0x00198b30, 0x00198f20, 0x00199100, 0x00199410, 0x00199560,
0x001996f0, 0x00199770, 0x001850d0, 0x00185430, 0x00185520, 0x001855f0,
0x001856c0, 0x00185770, 0x001858f0, 0x00185a50, 0x00185b30, 0x00185c20,
0x00186040, 0x001862c0, 0x00186470, 0x001866f0, 0x00186c80; the vtables
0x311590 and 0x3126f8 and the constants with REA `read_bytes`.

## Functions

### The engage cone and cylinder

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `EngageCone::set` | `0x0019ab10 EngageCone::Set` | verified | x87 (assembly read, the unit's x87 review entry): the half angle stored, then Math::WrapDegrees180's result rounded and stored; Math::Abs of it is called and its answer popped (no effect); the axis normalized in place (answer popped); the end point's x product added unrounded, its y and z products spilled as floats first; the length squared rounded; the cosine of float(halfAngle * 0.017453292f) through Math::Cos, stored. FCOS: ulp-level |
| `EngageCone::contains` | `0x0019ac00 EngageCone::Contains` | verified | x87: the offset stored as floats, normalized; the unrounded length compared with the length squared (the shipped test, camera.md open question 4: the cone has no length for lengths above 1); the cosine summed z, y, x unrounded and compared with cosHalfAngle; rejected only on an ordered "greater" and "less", so a NaN passes both; the cosine stored when asked |
| `EngageCylinder::set` | `0x0019ada0 EngageCylinder::Set` | verified | the radius, Ray::Set (normalizes), then the radius squared |
| `EngageCylinder::contains` | `0x0019ac90 EngageCylinder::Contains` | verified | x87 (assembly read): u = Ray::PointAt(1) - origin (x and y rounded, z kept unrounded for the dot product and rounded for FastLength3), the dot product rounded to float and divided by Math::FastLength3(u); the closest point's y and z products spilled, its z sum rounded, x kept; the distance squared summed z, y, then the rounded x; stored rounded when asked; inside when at most the radius squared (an ordered "less or equal"; camera.md said "less"). The division by FastLength3 of the unit axis (0.9398 to about 0.96) makes the closest point overshoot along the axis by about 6 % of the distance: a target on the axis 190 away is about 12 off it, outside the usual engage cylinders (tested) |

### The reticle caster and the ray filter

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TargetRayFilter` | vtable `0x003120f8` (slot 0 `0x001a8990 TargetRayFilter::Accept`, unit G20) | verified | the stack object {vtable, shooter} the two targeting rays pass; its slot is pending (false: the rays hit nothing until G20 lands) |
| `ReticleCaster::ReticleCaster` | `0x00197b70` (named ReticleCaster::ReticleCaster) | verified | the /OPT:ICF two-word constructor (also the terrain's Vector2, src/engine/terrain/Terrain.cpp); scene and vehicle |
| `ReticleCaster::isFriendly` | `0x00197b90 ReticleCaster::IsFriendly` | verified | nation 6, no vehicle, or the vehicle's nation. OpenMA: a vehicle that is no MAEntity counts as none (never the case) |
| `ReticleCaster::castRay` | `0x00197bc0 ReticleCaster::CastRay` | verified | the filtered ray query (InitRayFiltered, type 3, SceneMgr::RayQuery); both flags cleared after the query; the point at the hit's distance; a corporal owner's UID, damageable unless indestructible, friendly by isFriendly. OpenMA: no scene (a test's), no hit |
| `ReticleCaster::getAimPoint` | `0x00197cd0 ReticleCaster::GetAimPoint` | verified | the friendly flag cleared first (only it, for a target); a target's slot 36 (its IsKindOf(MACorporal) asked and ignored; OpenMA: no point for a non-corporal), else castRay; the ray's end without a hit |

### The target finder

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TargetFinder::TargetFinder` | `0x0019a5d0 TargetFinder::TargetFinder` | verified | |
| `TargetFinder::findTargets` | `0x0019aa90 TargetFinder::FindTargets` | verified | the cone list cleared, then the output; gather; the input scale set to 1; assign |
| `TargetFinder::gather` | `0x0019a9c0 TargetFinder::Gather` | verified | assembly read for the arguments: the node list cleared, the sphere query, the cone filter into +0x10, the cylinder filter (by value) into the output with the target list for the previous-target bonus, the reticle hit with the cone's apex by value (unused), the sort; the count |
| `TargetFinder::queryCandidates` | `0x00199910 TargetFinder::QueryCandidates` | verified | x87: half = length * 0.5f unrounded; the centre's x product added unrounded, y and z spilled; the radius float(length * 0.6f); the spatial database's slot 5. OpenMA: no database (no level scene), no candidates |
| `TargetFinder::filterByCone` | `0x0019a790 TargetFinder::FilterByCone` | verified | each node's owner that is a valid target in the cone becomes a record (UID, entity, radius, the target point or the body's position; the score left unset, as the original's stack); InCone writes its cosine into the original's own argument slot (unused) |
| `TargetFinder::filterByCylinder` | `0x0019a6a0 TargetFinder::FilterByCylinder` | verified | the score written into the cone list's record (the rounded distance squared, times 0.9995f for a previous target, rounded) and the record appended |
| `TargetFinder::addReticleHit` | `0x0019a8b0 TargetFinder::AddReticleHit` | verified | assembly read (six arguments): the ray cast to float(range * 1.2f) through the filter; an MAEntity owner not listed and valid is appended with score 0. OpenMA: no scene, no hit |
| `TargetFinder::assignTargets` | `0x00199e10 TargetFinder::AssignTargets` | verified | MAWpnGrp::HasLineOfFire(mech ray, aim point, vehicle, target, 3); the record's first 16 bytes (point, UID) to TargetList::Add; the count tested after each, so a maximum below 1 still assigns one; with any, the input scale 0.3f |
| `TargetFinder::isValidTarget` | `0x00199cd0 TargetFinder::IsValidTarget` | verified | assembly read: executing; a mover other than the vehicle; corporal flag 0x4000; hit points; destructible; with the defense on, not the jammer and not cloaked at 0.25 or less (an ordered "less or equal": a NaN level passes); no projectile; an enemy; not an exact MAMech of type 0x16; the range squared not below the squared distance (the vehicle's position subtracted from the target's, MA 0x000300e0, 0x00053e50); in front |
| `TargetFinder::isEnemy` | `0x001997e0 TargetFinder::IsEnemy` | verified | |
| `TargetFinder::isInFront` | `0x00199990 TargetFinder::IsInFront` | verified | x87: the torso node of a mech that has one, else the vehicle's node; its world transform's forward row; the target point (its answer not checked; OpenMA: zero, the original's stack) less the node's world position; the dot product z, y, then x; not negative (an ordered "less": a NaN is in front) |
| `TargetFinder::makeCandidate` | `0x00199a50 TargetFinder::MakeCandidate` | verified | the body read unchecked in the original (OpenMA: zero without one) |
| `TargetFinder::inCone`, `inCylinder` | `0x00199aa0 TargetFinder::InCone`, `0x00199b10 TargetFinder::InCylinder` | verified | static (the volume is the first argument); the target point, else the body's position, false without a body; InCone passes its cosine output on, InCylinder none |
| `TargetFinder::containsUid` | `0x00199b80 TargetFinder::ContainsUID` | verified | |
| `TargetFinder::sortCandidates` | `0x0019a640 TargetFinder::SortCandidates` with `0x0019a4a0` (__introsort_loop), `0x0019a1c0` (__final_insertion_sort), `0x0019a040` (__insertion_sort), `0x00199bb0` (__unguarded_insertion_sort), `0x00199860` (__unguarded_linear_insert), `0x00199ec0` (__unguarded_partition), `0x0019a220` (partial_sort), `0x0019a110` (sort_heap), `0x00199f30` (make_heap), `0x00199c20` (__adjust_heap), `0x001998a0` (__push_heap) | verified | STLport's introsort with the score comparison inlined, checked branch by branch against `engine::stlport::sort` (the median, the threshold 16, the depth 2 lg n, the unguarded tails); equal scores keep STLport's order |
| the candidate vectors (`std::vector`) | `0x00199810` (named CandidateVector::Erase: the copy that clears), `0x0019a600` (CandidateVector::PushBack), `0x0019a2e0` (the growing insert), `0x0019a478` (its unwind funclet), `0x00199fe0` (uninitialized_copy), `0x0019a010` (uninitialized_fill_n), `0x00186d80` (the deallocation) | verified | STLport's vector of the 0x1c-byte records; std::vector |

### The reticle

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Reticle::Reticle` | `0x00197ff0 Reticle::Reticle` | verified | the writer; shells, cores and nodes none; carat distances 0x7e967699 (about 1e38); +4 = 1; group 0; the render helper singleton made when missing (RenderHelper::Get's body, inlined) |
| `Reticle::~Reticle` | `0x001980e0 Reticle::scalar deleting dtor`, `0x00197d60 Reticle::Release` | verified | materials released (slot 14), markers and carats destroyed (SceneNode slot 4), the carats' distances reset, the writer's font released |
| `Reticle::loadResources` | `0x001992b0 Reticle::LoadResources` | verified | between StreamIO::EnableOpenLog(0) and (1) (vfs, pending); shells, cores, lock markers and font only with a loadout; carats always |
| `Reticle::loadShells` | `0x00198f20 Reticle::LoadShells` | verified | assembly read: groups 0, 1, 2 to slots 0-2, group 5 to slot 3 (3 and 4 skipped); the selected weapon group's class name index (-1 without one); FindTexture's answer not checked; the texture gets an extra reference (slot 9) released at the end (slot 10); a BASE material, flag 1; the state mask \| 0x113, bits with 0x412 cleared and 0x10d set. OpenMA: no renderer, no shells; no material made, nothing set |
| `Reticle::loadCores` | `0x00199100 Reticle::LoadCores` | verified | assembly read: FindTexture's answer checked; no extra reference; flag 0; the same state |
| `Reticle::loadLockMarkers`, `loadObjectiveCarats` | `0x001985c0`, `0x001985f0` | verified | 8 and 10 nodes, colour 0x60ff0000 (unused) |
| `Reticle::loadMarkerNode` | `0x00198100 Reticle::LoadMarkerNode` | verified | assembly read: the scene manager kept (+0x2c), the renderer read and unused, the resource cache's preload and instance of `\Models\Targeting\Crosshair_general\3D_crosshair_general.node` or `\Sprites\Objectives\Carat\OBJ_carat.node`; at the origin, Euler (0, 0, 0) (the twin 0x001f56c0), no shadow, hidden and not collidable (both bits) |
| `Reticle::loadFont` | `0x00198520 Reticle::LoadFont` | verified | the World's font manager (the folded +0x30 getter 0x0007b3e0), `\Fonts\English\ArialUnicodeMSBold14.mgFont`; shadow on, shadow colour {128, 0, 0, 0}, offset (1, 1); the font released (slot 3) |
| `Reticle::setShellGroup` | `0x00197fc0 Reticle::SetShellGroup` | verified | below 3: the group, negative 0; otherwise 3 |
| `Reticle::findFarthestCarat` | `0x00197e40 Reticle::FindFarthestCarat` | verified | assembly read: from -1 (index 0 when nothing exceeds it), strictly greater replaces, a NaN never |
| `Reticle::placeMarker` | `0x00197f40 Reticle::PlaceMarker` | deviation | a distance exactly -1 (an ordered compare) is a lock marker (index from +0xa0, below 8), any other a carat (below 10, its distance stored first); position, rotation (slots 12, 13), UpdateTransforms(0) (slot 29). The original stores a carat's distance before the index check; OpenMA only inside the array (the callers stay below 10) |
| `Reticle::draw` | `0x00198b30 Reticle::Draw` | verified | assembly read: colours 0x80463c1c, 0x80800000 (mode 2), 0x80000080 (mode 3); below a charge of 1 (ordered) the alpha byte is ftol((0.5f c + 0.25f) * 128f) (x87 unrounded); the shell of the group (+8); mode 3 also the core, the answers ANDed; the viewport and the metric arguments unused |
| `Reticle::drawCore` | `0x00198620 Reticle::DrawCore` | verified | mode 1: core 1 normal colour; 2: core 1 red; 3: core 2 blue; other: core 0; the static factor float(1 - 0.3f) (0x00389694) set on first use; alpha ftol(((c c) k + 0.3f) * 128f) |
| `Reticle::drawSprite` | `0x001981e0 Reticle::DrawSprite` | verified | assembly read: the material's texture 0 (slot 11), its size (slot 3; 1x1 when that fails), released (slot 10); x = ftol(px - w 0.5f), y likewise, unrounded; Sprite2DMgr::DrawImage(material, 0, 0, 1, 1, rect, colour). OpenMA: no sprite batch, nothing drawn |
| `Reticle::drawTargetName` | `0x001982d0 Reticle::DrawTargetName` | verified | assembly read: the static colours {1, 0, 0.4, 1} friendly and {1, 1, 0.15, 0.1} enemy; measured 640 wide; box x = ftol(px - w 0.5f) (unrounded), y = ftol(float(py - h)); the clip {0, 0, w, h}. OpenMA: an empty name is the original's null (not drawn) |
| `Reticle::drawHealthBar` | `0x00198700 Reticle::DrawHealthBar` | verified | assembly read: gated by the .bss byte 0x0038966e, which nothing writes (camera.md open question 3; never drawn in retail); the fill ftol(f * 25) wide (the product unrounded), 5 high, 12.5 left and 2.5 above the point; a SOLID material (state mask \| 0x103, bits 0x412 cleared, 0xd set) then the same fill again with bits 0x40e cleared and 0x11 set, over the grey background, in a black frame grown by a pixel (the flags 0x0034e178-0x0034e17b, all 1); green above 0.666f, yellow above 0.333f (ordered). OpenMA: without a renderer the rectangles are drawn without a material |
| `Reticle::drawMarkers` | `0x00198420 Reticle::DrawMarkers` | verified | unless skipped: renderer slots 24 and 25 (mode 2, test 2) off around the lock markers in use (the base marker alone when none is counted and the never-written byte 0x0038966c is set), then the carats in use; each node's render item (+0x160, slot 1). OpenMA: the item through the node's GetInterface(1); a node without one is skipped |
| `Reticle::shellTextureName` | `0x00198bf0 Reticle::GetShellTextureName` | verified | the 21 names (0x003896c0, built on first use, destroyed at exit by 0x002382e0): "" for -1 and outside 0-9, else index + 1, or index + 11 (the 64-pixel names) with more than one local player |
| `Reticle::coreTextureName` | `0x00198e20 Reticle::GetCoreTextureName` | verified | the six names (0x003897c0, 0x00238300); outside 0-2 the null core |
| `Reticle::healthBarsEnabled`, `setHealthBarsEnabledForTests` | | openma | the gate 0x0038966e for the tests |

### PlayerTargeting

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `PlayerTargeting::PlayerTargeting` | `0x00199380 PlayerTargeting::PlayerTargeting` | verified | every field 0, one active barrel, the target list (pending), pitch limits 30 and -25 |
| `PlayerTargeting::~PlayerTargeting` | `0x001993f0`, `0x00199300 PlayerTargeting::~PlayerTargeting` | verified | the target list destroyed (pending) |
| `PlayerTargeting::init` | `0x00199770 PlayerTargeting::Init` | verified | assembly read: slot 3 takes the camera UID (the export's pseudocode shows the scene); the weapon group (slot 4) before the camera, the terrain, and the mech's torso node and body (+0x4b0, +0x23c, pending) |
| `PlayerTargeting::flag6Or` | `0x00185320` (unnamed) | verified | slot 2: byte +6 (no writer found) or the argument |
| `PlayerTargeting::setCamera` | `0x00199330 PlayerTargeting::SetCamera` | verified | OpenMA: no library, no camera |
| `PlayerTargeting::selectWeaponGroup` | `0x001995f0 PlayerTargeting::SelectWeaponGroup` | verified | without a loadout range 0, arc 4, radius 12, no seeker, time to lock 0, lose rate 1; with one the overheated flag asked once; the x87 returns stored as floats; slots 5 and 26 |
| `PlayerTargeting::setTargetingParams` | `0x00199310` | verified | nothing |
| `PlayerTargeting::setFlagD8` | `0x001852a0` (named maybe_MAPlayerHUD::SetFlagD8) | verified | slot 9 of both vtables (no reader of +0xd8 found) |
| `beginStickyLock`, `endStickyLock`, `isStickyLock` | `0x001852b0`, `0x001852c0`, `0x001852d0` | verified | slots 10-12 of both vtables |
| `PlayerTargeting::targetList` | `0x00199320 PlayerTargeting::GetTargetList` | verified | +0x3c; null while G43 is pending |
| `PlayerTargeting::adjustAimPitchLimits` | `0x00199530 PlayerTargeting::AdjustAimPitchLimits` | verified | |
| `setMinAimPitch`, `setMaxAimPitch` | `0x001852e0`, `0x001852f0` | verified | +0xe0, +0xdc |
| `setFireEnabled`, `fireEnabled` | `0x00185300`, `0x0005bf00` (an /OPT:ICF byte getter) | verified | slots 22 and 23 |
| `setTargetingDisabled`, `targetingDisabled` | `0x00185310`, `0x0001f680` (an /OPT:ICF byte getter, named FileManager::ArePackagesEnabled) | verified | slots 24 and 25 |
| `PlayerTargeting::groupMuzzleCentroid` | `0x00199410 PlayerTargeting::GetGroupMuzzleCentroid` | verified | assembly read: the weapon groups through the loadout's first/next (G08, pending); each with a current barrel node (asked twice, 0x00113770, G43) of the group in its selected slot, or for group 6 any of groups 0-2 and 5; sums rounded; times the unrounded 1/count |
| `PlayerTargeting::computeMuzzleOffset` | `0x00199560 PlayerTargeting::ComputeMuzzleOffset` | verified | assembly read: less the vehicle's position; a height of 0 or less (ordered) becomes 2 |
| `PlayerTargeting::findTerrain` | `0x001996f0 PlayerTargeting::FindTerrain` | verified | assembly read: the library's root (the folded "+8" getter 0x00071640 on the library), its MATerrain child by class name (0x0006bdf0), its +0x98 (G17, pending). OpenMA: without one, null (the original reads it unchecked) |
| `PlayerTargeting::setSelectedGroup` | (MAPlayer::OnWeaponGroupSelected's store, `0x000d2460`) | openma | the accessor for G03's inline write of +0xe4 |

### MAPlayerHUD

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAPlayerHUD::MAPlayerHUD` | `0x00185190 MAPlayerHUD::MAPlayerHUD` | verified | range 100, arc 4, radius 12, lose rate 1, reticle (320, 240), aim point (1, 0, 0), +0x158 = 64, input scale 1, reticle Y 0.35f |
| `MAPlayerHUD::~MAPlayerHUD` | `0x00186eb0`, `0x00186e20 MAPlayerHUD::~MAPlayerHUD` | verified | the finder (its vectors, 0x00186dc0) and caster freed before the reticle and the base |
| `MAPlayerHUD::init` | `0x00185360 MAPlayerHUD::Init` | verified | the finder and caster for the vehicle; the reticle's resources with a vehicle. OpenMA: a second Init frees the first finder and caster (the original leaks them) |
| `MAPlayerHUD::setCamera` | `0x001850d0 MAPlayerHUD::SetCamera` | verified | assembly read: MACameraThird::SetFollowTorso (G15, pending) off on the previous follower unless it is still the camera entity, on for a new third-person camera |
| `MAPlayerHUD::setTargetingParams` | `0x00185140 MAPlayerHUD::SetTargetingParams` | verified | |
| `MAPlayerHUD::update` | `0x00186bb0 MAPlayerHUD::Update` | verified | camera.md 10.1's order |
| `MAPlayerHUD::render` | `0x00186c80 MAPlayerHUD::Render` | deviation | assembly read: the viewport, the metric, +0x254 = +0x264, the charge (trigger held over 500 ms, unsigned), the mode, Reticle::Draw, DrawAllTargetInfo. Frame rate (PLAN 4.11): the original first calls slot 3 with the camera UID, which Update called in the same frame; the drawn frame instead looks the camera up read-only and draws nothing when the HUD's pointers are no longer the camera's (the next Update refreshes them); MACameraThird's torso flag is set by Update only |
| `MAPlayerHUD::drawMarkers` | `0x001850c0 MAPlayerHUD::DrawMarkers` | verified | |
| `MAPlayerHUD::lockedEntity` | `0x00185cc0 MAPlayerHUD::GetLockedEntity` | verified | |
| `MAPlayerHUD::reticleRay` | `0x00185840 MAPlayerHUD::GetReticleRay` | verified | |
| `MAPlayerHUD::primaryTarget` | `0x001850a0 MAPlayerHUD::GetPrimaryTarget` | verified | a jump to TargetList::GetCurrent(0) |
| `inputScale`, `setReticleScreenY`, `setReticleGroup` | `0x00185350`, `0x00185340`, `0x00185180` | verified | |
| `MAPlayerHUD::buildEngageCone` | `0x00185430 MAPlayerHUD::BuildEngageCone` | verified | assembly read: the camera node's (local) position; the offset to the aim point stored as floats, normalized, the length rounded; the half angle float(scale * arc) |
| `MAPlayerHUD::buildEngageCylinder` | `0x001854b0 MAPlayerHUD::BuildEngageCylinder` | verified | the offset not normalized (Ray::Set does) |
| `MAPlayerHUD::computeReticleRay` | `0x00185520 MAPlayerHUD::ComputeReticleRay` | verified | assembly read: x = w 0.5f + vx, y = h 0.35f + vy (FIADD), stored; CameraNode::ScreenToRay; the squared distance summed z, x, then y, rounded for Math::SqrtClamped, the length rounded for Ray::PointAt |
| `MAPlayerHUD::clampNearTargets` | `0x001855f0 MAPlayerHUD::ClampNearTargets` | verified | assembly read: no effect (the clamped point goes to the local copy); FastLength3 of the rounded offset, an ordered "less" than 6 |
| `MAPlayerHUD::caratBob` | `0x001856c0 MAPlayerHUD::GetCaratBob` | verified | assembly read: the static value (0x00389414, 1 on first use), the direction byte (0x0034da78, 1 in the data); step = the double frame step * 4f; rising: float(step + v), at 3 or more (NaN not) 3 and falling; falling: float(v - step), at 1 or less (NaN not) 1 and rising. Shared by every HUD |
| `MAPlayerHUD::computeMechAimRay` | `0x00185770 MAPlayerHUD::ComputeMechAimRay` | verified | assembly read: the body's heading, pitch and roll, the torso's heading and roll added (with torso node and body) unrounded, pitch + the offset +0x150 unrounded, each times 0.017453292f rounded for SetEuler; GetPosDir's forward; Ray::Set; the point at the range. OpenMA: no body, no ray (read unchecked in the original) |
| `MAPlayerHUD::updateMechAimRay` | `0x00185880 MAPlayerHUD::UpdateMechAimRay` | verified | the body's position, y + the muzzle offset's y rounded |
| `MAPlayerHUD::initNewTargetOffsets` | `0x001858f0 MAPlayerHUD::InitNewTargetOffsets` | verified | assembly read: the offset is the corporal's position (y raised by its model top, rounded) less its own node's local position (camera.md 10.3 said the camera's) |
| `MAPlayerHUD::viewportMetric` | `0x00185a50` (named maybe_MAPlayerHUD::GetViewportMetric) | verified | assembly read: 1 without a camera; ftol(w * degrees / the camera's field of view, +0xb4) (Render passes the engage arc; Draw does not use it) |
| `MAPlayerHUD::isHoverTargetValid` | `0x00185aa0 MAPlayerHUD::IsHoverTargetValid` | verified | |
| `MAPlayerHUD::drawTargetHealth` | `0x00185b30 MAPlayerHUD::DrawTargetHealth` | verified | assembly read: the fraction hp / max (x87 division of the integers, stored rounded, the unrounded one compared with 0); a mech's location 0 (cur rounded to float, divided by the integer maximum) unless it is exactly 0 |
| `MAPlayerHUD::drawTargetName` | `0x00185c20 MAPlayerHUD::DrawTargetName` | verified | assembly read: friendly when the vehicle's nation is the owning player's (not the target's); the player's name (MA 0x000d25d0) |
| `MAPlayerHUD::targetsNeedReacquire` | `0x00185d20 MAPlayerHUD::TargetsNeedReacquire` | verified | true without a finder or without targets |
| `MAPlayerHUD::updateTargetAimPoints` | `0x00185ef0 MAPlayerHUD::UpdateTargetAimPoints` | verified | |
| `MAPlayerHUD::updateLockTimers` | `0x00186040 MAPlayerHUD::UpdateLockTimers` | verified | assembly read: a kept target's lock float(dt + lock), the time to lock when the unrounded sum is not below it (a NaN too); locked when the stored lock is at least the time (ordered); a new target's remembered lock less (now - time) * rate, 0 when the unrounded value is not above 0 (a NaN too); GetPrevious and GetCurrent answers not checked |
| `MAPlayerHUD::acquireTargets` | `0x001861e0 MAPlayerHUD::AcquireTargets` | verified | one target for group 0, else the active barrels. OpenMA: no finder (before Init), no search |
| `MAPlayerHUD::clampTargetPitch` | `0x001862c0 MAPlayerHUD::ClampTargetPitch` | verified | assembly read: no effect; the static up (0, 1, 0) (0x0038941c) on first use; within 15 horizontally (dz dz + dx dx < 225), the direction/up transform's pitch * 57.295776f rounded, clamped (in the local copy) when min - arc is at least it or max + arc at most it |
| `MAPlayerHUD::placeObjectiveCarats` | `0x00186470 MAPlayerHUD::PlaceObjectiveCarats` | deviation | assembly read: the objects of the current mission objective (MissionState 0x00387ec8, the records 0x00388690; camera.md said a team list); the bob added after the model top; within the camera's far plane (far² not below the squared distance, z, y, x); the model bounds else the node's world sphere in the frustum (Frustum::ClassifySphere); up to 10, then replacing the farthest when not farther than the running "farthest" (which becomes the new distance: shipped). OpenMA: an objective index past the ten records (all complete) places nothing (the original reads past the array) |
| `MAPlayerHUD::updateLockMarkers` | `0x001866f0 MAPlayerHUD::UpdateLockMarkers` | verified | assembly read: the camera node's rotation copied (Transform's copy: the matrix only when not dirty), its heading and pitch with the spin (float(spin - dt * 1.5707964f)) as roll; markers shown for a seeker group with a missile or PPC class while targets are assigned; a missile group's mech target replaced by the entity its +0x9a8 names (G05, pending); the rounded offset from the camera's world position, the distance squared from the rounded x and the unrounded y and z, pulled in to 100 when 10000 is below it |
| `MAPlayerHUD::drawTargetInfo` | `0x001869c0 MAPlayerHUD::DrawTargetInfo` | verified | only the cloak hides (not the jammer); health, then the owning MAPlayer's name |
| `MAPlayerHUD::updateObjectiveCarats` | `0x00186a70 MAPlayerHUD::UpdateObjectiveCarats` | deviation | the current objective enabled and not complete; the camera node's rotation (the copy 0x0011d5f0) without roll. OpenMA: an index past the records counts as none (as above) |
| `MAPlayerHUD::drawAllTargetInfo` | `0x00186b10 MAPlayerHUD::DrawAllTargetInfo` | verified | |
| `MAPlayerHUD::resetCaratBobForTests` | | openma | |

## Reassigned

The nine functions at 0x0019add0-0x0019b2fb are unit G17's: the
constructor of MATerrainInfo's bitfield description (MA 0x0019b240, called
only by `MATerrainInfo::LoadLayerBitmap` 0x00192180, before
`MATerrainInfo::LoadBitfieldDescs` 0x0019b300) and the STLport helpers of
its vector of 4-byte entries: 0x0019add0 (fill), 0x0019ae00 (copy),
0x0019ae50 (copy_backward), 0x0019aea0 (uninitialized_copy), 0x0019aee0
(uninitialized_fill_n), 0x0019af20 (the growing insert), 0x0019b09b (its
unwind funclet), 0x0019b0c0 (insert n). They sit in this unit's address range
only; G17 ports them with its bitfield descriptions (a std::vector).

## Calls into other units

The units merged before G14 are called directly: E15 (the entity library's
UID lookups, the tree, IsKindOf/IsExactly, FindChildByClassName), E07 (the
scene nodes' positions, transforms, visibility, collision and shadow bits,
CloneTree through the resource cache), E08 (the filtered ray query and its
result), E10 (CameraNode::ScreenToRay/WorldToScreen, the camera's viewport
and frustum), E18 (Frustum::ClassifySphere, the spatial database's sphere
query), E03/E04/E05 (the renderer's textures and materials, the material
render state), E06 (the sprite batch, the text writer, the font manager, the
render helper), E16 (the bodies' states), G02 (the World's scene, SDS,
renderer, font manager and resource cache), G03 (MAPlayer's name, the local
player count), G04 (MACorporal's position, body, node, model top and
radius, target point, model bounds, loadout, selected group), G07 (MAMover's
defense, MechArmor's hit points), G27 (the resource cache, MissionState).

Every call into a unit not landed goes through `G14Pending.h` (one stub per
target): G43 (the TargetList: its constructor and destructor, its sizes and
19 methods; MAWpnGrp::HasLineOfFire, the current barrel node 0x00113770 and
three MAWpnGrp fields), G08 (the loadout's weapon group iteration, group
selection and 12 group queries), G05 (MAMech +0x4b0, +0x23c, +0x4bc, +0x1e4,
+0x9a8), G15 (MACamera +0x9c, +0xb0, +0xb4; MACameraThird::SetFollowTorso),
G17 (MATerrain +0x98), G20 (TargetRayFilter::Accept) and the file layer
(StreamIO::EnableOpenLog). While G43 is pending the target list is null and
stays empty: no target is ever assigned, the lock timers and markers have
nothing to work on, the input scale stays 1; while G15 is pending the HUD
has no camera node and Update stops after the camera refresh; while G08 is
pending the reticle has no shells (only the friendly core can draw).

This unit replaced the stubs other units had for its functions: G02's
`MAPlayerHUD_Draw` (Game::RenderPlayerHUDs now calls slot 7), G03's
`MAPlayerHUD_*` (MAPlayer makes, initialises, updates (slot 6), re-cameras,
re-groups and deletes the HUD; the controllers read slot 17 and slot 23
directly) and G04's sticky-lock and target-list stubs (MACorporal's
SetWeaponTrigger, TriggerDefensive and TriggerSelected now take the aim
object as a `PlayerTargeting*` and call its slots 10-13).

## Corrections to local/re/maps/camera.md (for the maps)

* 10.3 `EngageCylinder::Contains`: inside is "less or equal"; the projection
  divides by Math::FastLength3 of the unit axis, so the closest point
  overshoots by about 6 % of the distance along the axis and targets more
  than about 15.6 cylinder radii down the aim line fall outside it (the
  reticle hit still adds the one under the reticle, score 0).
* 10.3 `InitNewTargetOffsets`: the offset is from the target's own node
  (local position), not from the camera.
* 10.7 / 13 objective carats: the objects of the current mission objective
  (MissionState, 0x00387ec8 and the 0x68-byte records at 0x00388690: +0xc
  enabled, +0x58 complete, +0x5c the UIDs), not a team list.
* 13 target names: friendly is the vehicle's nation against the owning
  player's.
* 10.3 the cloak test (IsValidTarget, TargetsNeedReacquire, DrawTargetInfo):
  hidden at 0.25 or less.
* 10 the HUD fields +0x154 (0) and +0x158 (64) have no reader in the unit.
* `PlayerTargeting::Init` passes the camera UID to slot 3 (the export's
  pseudocode shows the scene).

## Name corrections (for `_merged.tsv`)

| MA | Name in `_merged.tsv` | Name here |
| --- | --- | --- |
| 0x001852a0 | maybe_MAPlayerHUD::SetFlagD8 | PlayerTargeting::SetFlagD8 |
| 0x001852b0 | maybe_MAPlayerHUD::BeginStickyLock | PlayerTargeting::BeginStickyLock |
| 0x001852c0 | maybe_MAPlayerHUD::EndStickyLock | PlayerTargeting::EndStickyLock |
| 0x001852d0 | maybe_MAPlayerHUD::IsStickyLock | PlayerTargeting::IsStickyLock |
| 0x001852e0 | MAPlayerHUD::SetMinAimPitch | PlayerTargeting::SetMinAimPitch |
| 0x001852f0 | MAPlayerHUD::SetMaxAimPitch | PlayerTargeting::SetMaxAimPitch |
| 0x00185300 | MAPlayerHUD::SetFireEnabled | PlayerTargeting::SetFireEnabled |
| 0x00185310 | MAPlayerHUD::SetTargetingDisabled | PlayerTargeting::SetTargetingDisabled |
| 0x00185320 | FUN_00185320 | PlayerTargeting::Flag6Or |
| 0x00185a50 | maybe_MAPlayerHUD::GetViewportMetric | MAPlayerHUD::GetViewportMetric |
| 0x00186d80 | FUN_00186d80 | CandidateVector::Deallocate |
| 0x00199810 | CandidateVector::Erase | CandidateVector::CopyRange (the clear) |
| 0x00199860 | FUN_00199860 | CandidateVector::UnguardedLinearInsert |
| 0x001998a0 | FUN_001998a0 | CandidateVector::PushHeap |
| 0x00199bb0 | FUN_00199bb0 | CandidateVector::UnguardedInsertionSort |
| 0x00199c20 | FUN_00199c20 | CandidateVector::AdjustHeap |
| 0x00199ec0 | FUN_00199ec0 | CandidateVector::UnguardedPartition |
| 0x00199f30 | FUN_00199f30 | CandidateVector::MakeHeap |
| 0x00199fe0 | FUN_00199fe0 | CandidateVector::UninitializedCopy |
| 0x0019a010 | FUN_0019a010 | CandidateVector::UninitializedFillN |
| 0x0019a040 | FUN_0019a040 | CandidateVector::InsertionSort |
| 0x0019a110 | FUN_0019a110 | CandidateVector::SortHeap |
| 0x0019a1c0 | FUN_0019a1c0 | CandidateVector::FinalInsertionSort |
| 0x0019a220 | FUN_0019a220 | CandidateVector::PartialSort |
| 0x0019a2e0 | FUN_0019a2e0 | CandidateVector::InsertOverflow |
| 0x0019a4a0 | FUN_0019a4a0 | CandidateVector::IntrosortLoop |
| 0x0019b240 | FUN_0019b240 | TerrainBitfieldDesc::TerrainBitfieldDesc (unit G17) |

## Missing

| MA | What porting it needs |
| --- | --- |
| (none) | |

## Tests

`tests/game/hud/test_hud.cpp` (no data): the cone's set and contains (the
length-squared test, the angle, NaN) and the cylinder's (the boundary, the
FastLength3 overshoot) (0x0019ab10-0x0019ada0); the finder's enemy and
validity rules on synthetic movers (range, front, nation, hit points,
destructibility, flag 0x4000, execution, jammer, cloak), its cone and
cylinder filters, scores and sort on a synthetic target set, STLport's tie
order, the assignment without a line of fire, InCone/InCylinder with a
target node, a body or neither (0x001997e0-0x0019aa90); the caster's
friendliness and aim points (0x00197b90-0x00197cd0); the reticle's
constructor, shell groups, farthest carat, marker placement, texture names
and the health bar gate (0x00197e40-0x00198e20); the HUD's constructor,
slots, carat bob, Update and Render without a camera, the mech aim ray from
a body, the aim point without targets, the viewport metric without a
camera, and MAPlayer::CreateHUD (0x00185190-0x00186c80). The lock timers
and per-target aim points need unit G43's target list: with it pending they
run on an empty list only.

## Summary

Rows: 98. Verified 91, fixed 0, deviation 4, inferred 0, open 0, openma 3. Missing: 0. Reassigned: 9 functions (unit G17).
