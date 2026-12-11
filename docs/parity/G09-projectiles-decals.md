# Parity record: G09 (projectiles and decals)

## Scope

Unit G09 of the port plan: MAProjectile, the fired shot (its flight: the
swarm missiles' fan-out, the seekers' homing, the range, fuse and ground
deaths; its hit test along the frame's move and the damage messages it
sends; its impact: hit, zone and death effects and the blast), BlastDamage
(the splash damage a projectile's impact or fall sets off), the decal
manager (stamping on the terrain or on a mesh node, the list of at most 64
decals, the mesh pool), the decal base and its three kinds (SurfaceDecal,
TerrainDecal, ConformingTerrainDecal), and the 2D normalize the decals and
the spatial database use.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/weapons/MAProjectile.h/.cpp` | 280 / 903 | P | MAProjectile (0x2d0 bytes, 47 slots), its hit-ray filter (vtable 0x304a04) |
| `src/game/weapons/BlastDamage.h/.cpp` | 53 / 74 | P | BlastDamage (0x18 bytes at MAProjectile +0x1ec) |
| `src/game/weapons/RegisterG09.cpp`, `G09.regunit` | 16 / 1 | P | MAProjectile's factory |
| `src/game/weapons/G09Pending.h/.cpp` | 112 / 127 | O | the stubs of G09's calls into code not ported yet |
| `src/game/fx/DecalMgr.h/.cpp` | 109 / 200 | P | DecalMgr (100 bytes, singleton 0x387c30) |
| `src/game/fx/DecalMeshPool.h/.cpp` | 105 / 165 | P | the decal mesh pool (0x34 bytes at DecalMgr +0x08, global 0x389440) |
| `src/game/fx/Decal.h/.cpp` | 200 / 456 | P | the decal base (vtable 0x31185c), SurfaceDecal, TerrainDecal, ConformingTerrainDecal |
| `src/core/Vector.h/.cpp` (Vec2::normalize) | | P | MA 0x00196aa0 Vector2::Normalize (in core: unit E18's spatial database uses it too) |
| `tests/game/fx/test_decals.cpp`, `tests/game/weapons/test_projectile.cpp` | 237 / 193 | O | unit tests (no retail data: the barrels, terrain and effects that make and meet projectiles and decals are stubs yet) |

Original address ranges: 0xcc060-0xcc0ca, 0x128670-0x1286f5,
0x128ad0-0x12920f, 0x129a50-0x12daf4, 0x182260-0x182c33,
0x18d8d0-0x18d915, 0x18ecf0-0x18eff6, 0x195290-0x1974b7,
0x235910-0x235928 (104 functions; 0x195290-0x196349 moved here from G28
after wave 3). The decal base's own functions at the end of unit G11's
range (0x18d840, 0x18d860, 0x18d870, 0x18d890, 0x18d8b0) are ported here
with their class (see "Reassigned").

Decals are drawn state that does not change between game frames by itself;
the conforming decals move in the game frame (the blob shadows place them
in the draw pass's callback, unit G30), so nothing here is blended (port
plan 4.11, "decals (static)").

## Functions

### MAProjectile

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAProjectile::MAProjectile` | `0x00128ee0 MAProjectile::MAProjectile` | verified | type 1; BlastDamage zeroed; +0x204..+0x24c 0; swarm limits 8, 8, deltas 50, 50, 20, 20; swarm distance 20, speed 200; speed adjustments 1; player -1; +0x260 not set; MoeEntity flag 0x8 set, +0xb4 = 2, +0x11c = 0, +0x9c without 0x4000 and with 0x8000000; SetCollidable(1) and the node's bits |
| `MAProjectile::create` | `0x0012a1e0 MAProjectile::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (E01): memory only |
| `MAProjectile::~MAProjectile` | `0x00128680`, `0x001290f0` (scalar deleting), `0x00128ed0` (observer thunk) | verified | the blast's no-op destructor (0x000117e0), MAMover's |
| `MAProjectile::classInfo` | `0x00128670 MAProjectile::GetClassInfo` | verified | 0x34ca78 |
| `MAProjectile::typeName` | `0x00128c80` | verified | "Projectile" |
| (inherited `MACorporal::onRemove`) | `0x001286f0` (slot 10) | verified | an /OPT:ICF jump to MACorporal::OnRemove shared by seven classes: inheriting it is the same |
| `MAProjectile::copyFrom` | `0x00128c90` | deviation | the template settings (not the splash amount, barrel, target, flight state), then MAMover's. The original reads a source that is no MAProjectile as one; the port copies nothing then |
| `MAProjectile::activate` | `0x00129110` | verified | MAMover's first; terrain follow off; node not collidable (both bits) and not owned; ballistic: gravity on, no steering, no drive, mass 1; seeker with a turn radius (tested twice): rate = (maxSpeed / radius) * 57.295776f kept unrounded for the != 0 test, stored as a float, accel = float(rate_f * 50) |
| `MAProjectile::preActivate` | `0x00129c00` | verified | miss then hit effect templates spawned (no activation), PreActivateTree when MAEffect, destroyed; MAMover's Preload last; the answers ANDed in the original's order |
| `MAProjectile::syncModelToBody` | `0x0012a130` (slot 21) | verified | MAGameState::Get, ShouldSyncVisual; node SetPosition (slot 12) at the body's position, SetRotation (slot 13) of Transform::SetPosDir2(velocity, +Y) |
| `MAProjectile::handleMessage` | `0x0012af80` (receiver slot 0) | verified | a type 0x65 message goes to OnImpact; nothing else is handled (no base call) |
| `MAProjectile::saveProperties` | `0x0012b170 MAProjectile::SaveProperties` | verified | 33 keys in the original's order (HitEffectID before MissEffectID), bools as int32, ProjectileBarrel = +0x22c; then MAMover's |
| `MAProjectile::loadProperties` | `0x0012c560 MAProjectile::LoadProperties` | verified | the current values as defaults, ProjectileIsLarge's as a bool variant, ProjectileBarrel's and CanKnockdown's 0; a barrel file UID goes through FindByFileUID to SetBarrel; then MAMover's. "ProjectileDaage" is the data's key as spelled |
| `MAProjectile::update` | `0x0012afb0 MAProjectile::Update` | fixed | throttle 100, turn 0 (clamped); an anti-missile barrel's shot keeps state.groundHeight = float(body slot 4); position; swarm or home (expired = !UpdateHoming(0)); NotifyTargetBrain; type 1 dies when range*1.1f < FastLength3 of the float offset from the start (ordered), when expired, or fused with gameTime >= fuse time (ordered: FCOMP then TEST AH,1, so a NaN fuse time never burns down; review fix, the port had died on NaN): death effect; type 2 dies when MATerrain::GetHeightXZ > y: impact effects, blast; SetPendingDelete; MAMover::Update; CheckHit. x87: offsets stored as floats, FastLength3 and the range product unrounded |
| `MAProjectile::initAntiMissile` | `0x00128bc0` (named maybe_MAProjectile::InitAntiMissile) | verified | body's gravity-disabled flag cleared |
| `MAProjectile::setFuse` | `0x00128ea0 MAProjectile::SetFuse` | verified | +0x2a9, +0x2ac, +0x2b0 |
| `MAProjectile::setBarrel` | `0x00129ea0` | verified | +0x22c = barrel UID, +0x230 = range; seek distance = float(range * 1.1f) when it is 0 or range > it (ordered) |
| `MAProjectile::startSpread` | `0x00129f00` (named maybe_MAProjectile::SetAimPoint) | verified | GameRandom first; distance = SqrtClamped(float((dz² + dy²) + dx²)) of unrounded differences; below the swarm distance swarming stops; heading offset StartH (or RandFloatRange(min, max) when it is 0), pitch StartV likewise; +0x26c = body max speed; SetMaxSpeed(SSpeed) when not 0; heading = float(offset + heading); pitch stored; aim kept. x87: checked |
| `MAProjectile::applySpread` | `0x0012ac60` (named maybe_MAProjectile::ApplySpread) | verified | see the comment; the aim line is normalized in place before its atan2 (the pseudocode shows the unnormalized copy); lateral = float((tz·sz + tx·sx) + ty·0) with the side (−ez, 0, ex) normalized; turn when (SMaxDH≠0, SLH≠0, |lateral| > SLH or NaN), else (SMaxDV≠0, SLV≠0, |ty| > SLV or NaN), else ty ≤ −3 (or NaN); heading ± RandFloatRange(SMinDH, SMaxDH) (+ when lateral > SLH, − when <), pitch ∓ RandFloatRange(SMinDV, SMaxDV) (− when ty < SLV, + when >). x87: products and sums checked; ulp-level (FPATAN) |
| `MAProjectile::endSpread` | `0x0012aa80` | verified | float offsets to the aim point; heading float(atan2(dx, dz)·57.295776f); pitch float(atan2(−dy, float(√float(dz²+dx²)))·k); SetMaxSpeed(+0x26c); swarmer off; a seeker with a target homes (UpdateHoming(0)), else the angles are set. x87: the three offsets stored as floats, the heading and pitch stored as floats (FSTP), the atan2 product and the √ argument z²+x² rounded where the listing stores them; ulp-level (FPATAN) |
| `MAProjectile::pitchOf` | `0x0012a050` | verified | atan2(−y, float(√float(x²+z²)))·57.295776f, unrounded; flipped: atan2(−y, −h); the flipped path's wrapped heading (Atan2, WrapDegrees180) is computed and dropped by the original and not by the port. x87: the √ argument float(x²+z²), the horizontal length stored as a float (negated before the store on the flipped path), the result returned unrounded; ulp-level (FPATAN) |
| `MAProjectile::updateHoming` | `0x0012a610` (named maybe_MAProjectile::UpdateHoming) | verified | see the comment; x87: d stored as floats, the dot and the turning test unrounded, turning = float(float(speed) / (maxRot·0.017453292f)), the free-velocity correction rounds the y and z products before subtracting but not x's, the four angle differences (G43's 0x00114070, pending) and their sums as the listing stores them (first sum rounded, second compared unrounded), the distance flown stored rounded (FST) and compared unrounded. ulp-level (FPATAN) |
| `MAProjectile::notifyTargetBrain` | `0x00128e40` | verified | a player's shot with a target that is a mover with a brain (slot 42): MAAIBrain::OnProjectileHit (G11, pending) |
| `MAProjectile::buildHitRay` | `0x00129cd0` | verified | move = float(pos − last); length = float(Normalize); origin = last − 0.1f·dir (x and y products unrounded, z's stored); length + 0.2f stored |
| `MAProjectile::queryHit` | `0x00129d90` | verified | the shooter (+0x228) found by UID; InitRayFiltered, type 3, details; the World's SceneMgr::RayQuery |
| `HitFilter::accept` | `0x00129e00` (vtable 0x304a04 slot 0) | verified | owner executing and collidable (slot 6); not the shooter, not an MAEffectShield whose +0x1ac (G21, pending) is the shooter, not the shooter's ignored entity (flag 0x20000, +0x144); no projectile |
| `MAProjectile::checkHit` | `0x0012a330` (named maybe_MAProjectile::ApplyImpactDamage) | verified | executing; the last position's squared length ≥ 0.01f; ray length ≥ 0.0002f (NaN passes); the hit's owner, the point (Ray::PointAt); two MADamageMsgs (to the projectile from the hit with the hit corporal's body, to the hit from the projectile with its own), lever arm = point, normal = the hit's, other = the hit, contact = the hit node; node moved to the point. The original's unused IsExactly(MAProjectile) is not repeated |
| `MAProjectile::onImpact` | `0x0012ab70` | verified | sender required; MoePhysicsBody::ApplyImpact(impact, 1); point = the impact's +0x20; impact effects; death effect unless fused; the blast; MAGameState +0x9f0..+0x9f8 = point for a player's shot; SetPendingDelete |
| `MAProjectile::spawnImpactEffects` | `0x0012a290` | verified | anti-missile from the barrel's +0xd8 (G08, pending); zone effect > 0 spawned plain; the hit effect when anti-missile, fused or no zone effect |
| `MAProjectile::zoneHitEffect` | `0x00128ad0` | verified | only on exactly MATerrain; MATerrainInfo (G17, pending): zones 3/4/5 → effect(3, large), else zones 3/4 asked again (0), else effect(−1, large) |
| `MAProjectile::spawnHitEffectAt` | `0x00129a50` | verified | the 0x388dbc byte (only read: always 0) honoured as a constant; SpawnTemplate (activate); appended to the terrain entity; placed by G08's 0x0010a0c0 (pending) with the node's world transform; +0x9c bit 0x1000 off; attached (MAEffect::AttachTo, G21) on a mech, tank, flyer, shield or building; anti-missile: kill timer = the barrel's +0xdc, moved under the barrel's carrier (+0x98), which keeps the UID (+0x9a8, G05), and the projectile deleted; fused: SetDirectDamageTimer; +0x22c = the player index. The original's unused IsKindOf(MAEffect) and library root read are not repeated |
| `MAProjectile::spawnDeathEffect` | `0x00128be0` | deviation | as SpawnHitEffect's first part; the original uses the spawn unchecked, the port returns on a failed spawn |
| `registerG09` | `0x00235910 StaticInit_Register_MAProjectile` | verified | the class registration is the registry's (slot 193); the factory is attached here |

### BlastDamage

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `BlastDamage::BlastDamage` | `0x0018ecf0 BlastDamage::BlastDamage` | verified | six words 0 |
| `BlastDamage::fire` | `0x0018ef00 BlastDamage::Fire` | verified | centre and source kept; radius ≠ 0 (NaN passes) and amount ≠ 0 (an integer); the SDS's QuerySphere into a function-local static vector (atexit 0x002382b0), each node's owner damaged; the end re-read every step |
| `BlastDamage::damageEntity` | `0x0018ed10 BlastDamage::DamageEntity` | verified | flag 0x100 clear, MAEntity, +0x94 clear, +0x88 > 0, MACorporal, not MAProjectile, collidable, a node; FastLength of the node's world sphere centre (+0xd8) less the centre ≤ radius (NaN passes); MADamageMsg(entity, source), splash, impact: no body, lever arm 0, normal (0, 1, 0), other = source |

### Decals

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Decal::Decal` | `0x0018d8b0` (G11's range) | verified | the vtable only |
| `Decal::~Decal` | `0x0018d8c0` (shared, `Subject.h`) | verified | restores the observer's vtable |
| `Decal::notify` | `0x0018d840` (G11's range, slot 1) | verified | event 2 forgets the node; true |
| `Decal::setPosition`, `setSize` | `0x0021cca0` (slots 2, 3) | verified | /OPT:ICF "return false" |
| `Decal::position` | `0x0018d8d0` (slot 4) | verified | the node's position or a function-local zero |
| `Decal::size` | `0x0018d830` (slot 5, shared, `PlayerController.h`) | verified | 0.0 |
| `Decal::update` | `0x001a9fa0` (slot 6) | verified | /OPT:ICF "return false" |
| `Decal::setVisible` | `0x0018d870` (G11's range) | verified | SceneNode::SetVisible(v, 1) with a node |
| `Decal::draw` | `0x0018d890` (G11's range) | verified | the node's render item slot 1 with a node |
| `SurfaceDecal::SurfaceDecal` | `0x001964a0 SurfaceDecal::SurfaceDecal` | verified | inverse world matrix; point (TransformPoint) and normal (RotateByMatrix3) into node space; Transform::SetMatrix(world)+GetEuler; roll = float((angle − yaw) − π_f); BuildOrientation, BuildMesh; Object3D::AddMesh(mesh, 1); observer attached |
| `SurfaceDecal::~SurfaceDecal` | `0x001960c0`, `0x00196140` (scalar deleting) | verified | with a node: detach, RemoveMesh; the quad back to the pool, released |
| `SurfaceDecal::buildOrientation` | `0x00196350 SurfaceDecal::BuildOrientation` | verified | Normalize(normal); FromRotationBetween((0,0,−1), n); row 3 = point, w 1; RotationZ(−angle) · that |
| `SurfaceDecal::buildQuad` | `0x00196160` | verified | Renderer::Get (unused); the pool's quad; normal (0,0,−1) through the 3x3; vertices (−w,h) uv(0,1), (w,h) (1,1), (−w,−h) (0,0), (w,−h) (1,0) through TransformPoint; unlock, release |
| `SurfaceDecal::buildMesh` | `0x00196430 SurfaceDecal::BuildMesh` | verified | the quad (size, size), the material, the material's z-write off (mask 0x100, bit 0x400 cleared) |
| `TerrainDecal::TerrainDecal` | `0x00197300 TerrainDecal::TerrainDecal` | verified | BuildMesh; the decal node (G20's 0x001a8850, pending: no node until G20); SetPosition, not collidable, AddMesh, observer, a SphereVolume(position, size) (SetBoundingVolume(v, 0)), SceneMgr::AddToScene(node, 1, 1) |
| `TerrainDecal::~TerrainDecal` | `0x00197060`, `0x001971b0` (scalar deleting) | verified | with a node: detach, RemoveMesh, DestroyTree (slot 4) when the node has no mesh left; the grid back to the pool, released |
| `TerrainDecal::computeCorners` | `0x00196b00 TerrainDecal::ComputeCorners` | verified | x87: SinCos (both floats), each corner x' = float(c·x + s·z), z' = float(c·z − s·x) from exact products; ulp-level (FSINCOS) |
| `TerrainDecal::computeBounds` | `0x00196c70 TerrainDecal::ComputeBounds` | verified | x87: every corner sum stored as a float except the last corner's x, compared unrounded and rounded when stored; min takes c < min, max c > max (a NaN never) |
| `TerrainDecal::projectUVs` | `0x00196e70` | verified | the axes normalized in place (Vector2::Normalize), 1/len rounded; per vertex dx = float(x − ox), dz unrounded; u = float((ay·dz + dx·ax)·invU) |
| `TerrainDecal::mapUVs` | `0x00197100` | verified | origin (c0.x, c0.z), axes float(c1 − c0) and float(c3 − c0) in XZ; the whole group's count and stride, UVs at +0x18 |
| `TerrainDecal::buildMesh` | `0x001971d0 TerrainDecal::BuildMesh` | verified | corners, bounds, Terrain::GetPatchExtent, PatchVertexCount/IndexCount, the pool's grid (format 0x1003), BuildPatchMesh(position, min, max, 0.3f (0x34e174, read only), &mesh), SetMaterial, the UVs of corners 0, 1, 3, z-write off |
| `ConformingTerrainDecal::ConformingTerrainDecal` | `0x001966f0` | verified | TerrainDecal's; terrain, position, size, angle kept; the extent of the square at angle 0 and its first sample |
| `ConformingTerrainDecal::~ConformingTerrainDecal` | `0x00196600`, `0x001967f0` (scalar deleting) | verified | TerrainDecal's |
| `ConformingTerrainDecal::setPosition` | `0x00196610` (slot 2) | verified | +0x10, MarkDirty |
| `ConformingTerrainDecal::setSize` | `0x00196640` (slot 3) | verified | +0x1c, MarkDirty |
| `ConformingTerrainDecal::position`, `size` | `0x00196660`, `0x00196670` (slots 4, 5; ported elsewhere as `D3DLight.h`'s getters) | verified | /OPT:ICF getters of +0x10 and +0x1c |
| `ConformingTerrainDecal::update` | `0x00196810 ConformingTerrainDecal::Update` | verified | a larger extent takes a new pooled grid (ReplaceMesh), a different one narrows the drawn ranges; extent, sample or that change: BuildPatchMesh, the node's world sphere (+0xd0's +0x04) = (position, float(size + 2.0f)), SetPosition; the UVs of the corners shifted by position − node position (x, y unrounded, z float); true when rebuilt |
| `ConformingTerrainDecal::replaceMesh` | `0x00196680` | verified | the old mesh's material (slot 10), RemoveMesh, back to the pool, released; the new mesh takes the material (released, slot 14); SetPosition, AddMesh |
| `Vec2::normalize` (core) | `0x00196aa0 Vector2::Normalize` | verified | float(x² + y²) to SqrtClamped; above 1e-6f each float((1/len)·c), else c·0 |

### The decal mesh pool

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `DecalMeshPool::DecalMeshPool` | `0x00195f00` | verified | the four buckets 16/32, 32/64, 64/128, 128/256 |
| `DecalMeshPool::~DecalMeshPool` | `0x00195b50` | verified | every pooled quad, then every bucket's grids released |
| `DecalMeshPool::createQuad` | `0x00195290` | verified | CreateVertexGroup(0x1003, 4), CreateIndexList(6, {0,1,2,3,2,1}), CreateMesh(0 = indexed list); group and list released |
| `DecalMeshPool::createGrid` | `0x00195330` | verified | the same, empty, CreateMesh(1 = indexed strip) |
| `DecalMeshPool::findBucket` | `0x001953c0` | verified | the first bucket with vertices ≤ and indices ≤ |
| `DecalMeshPool::acquireQuad` | `0x00195590` | verified | a new quad, or the free list's last |
| `DecalMeshPool::acquireGrid` | `0x001955e0` | verified | no bucket: a grid made to measure, returned as is; else a pooled one (the last) or a new one of the bucket's size; drawn ranges set (slots 18, 22) |
| `DecalMeshPool::releaseQuad` | `0x00195790` | verified | refcount 1: pushed at the front, AddRef |
| `DecalMeshPool::releaseGrid` | `0x001957e0` | verified | refcount 1: the bucket of its group's and list's counts, pushed at the front, AddRef |
| `std::deque`, `std::vector` | `0x00195410`, `0x00195490`, `0x001954d0`, `0x00195580`, `0x00195690`, `0x00195860`, `0x001958c0`, `0x001958f0`, `0x00195950`, `0x00195980`, `0x001959e0`, `0x00195a10`, `0x00195ae0`, `0x00195da0`, `0x00195ecd` | verified | STLport's deque and vector instantiations (copy, range construct, destroy, reallocating insert, deallocation, the unwind funclets): the same contents and order |
| `setDecalMeshPool` | `0x0018d860` (G11's range) | verified | the global 0x389440 |

### DecalMgr

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `DecalMgr::get` | `0x000cc060 DecalMgr::Get` | deviation | made on first use; the C++ allocator instead of the default heap |
| `DecalMgr::clearSingleton` | `0x00182260 DecalMgr::ClearSingleton` | verified | |
| `DecalMgr::DecalMgr` | `0x00182620 DecalMgr::DecalMgr`, `0x001822f0`, `0x00182270`, `0x001823d2` (the deque's set-up and its funclet) | verified | singleton = this; max 64; pool made and published (0x0018d860); enabled |
| `DecalMgr::~DecalMgr` | `0x00182520 DecalMgr::~DecalMgr` | deviation | DeleteAll, the list and pool destroyed, the singleton cleared (in the body, before the members go: nothing reads it); the port also forgets the pool global 0x389440, which the original leaves pointing at the destroyed pool |
| `DecalMgr::deleteAll` | `0x00182470 DecalMgr::DeleteAll` | verified | from the oldest, each deleted (slot 0) and popped |
| `DecalMgr::add` | `0x00182580 DecalMgr::Add` | verified | max ≤ count: the oldest deleted and popped (0x00045f10); appended (0x00182400), nulls included. The port guards an empty list |
| `DecalMgr::createSurfaceDecal` | `0x001826b0 DecalMgr::CreateSurfaceDecal` | verified | not conforming; node type 3; point + 0.02f·normal (x87: z's product unrounded, x's and y's stored); a SurfaceDecal added |
| `DecalMgr::createTerrainDecal` | `0x00182800 DecalMgr::CreateTerrainDecal` | verified | y + 0.02f; the World's SceneMgr; a TerrainDecal added, or a ConformingTerrainDecal not added |
| `DecalMgr::stampOnNode` | `0x001829a0 DecalMgr::StampOnNode` | verified | not conforming; InitRay(ray, 200), type 3, details; node slot 26; the hit node of type 3; Ray::PointAt(distance); CreateSurfaceDecal(point, the hit's normal, node, ..., 0) |
| `DecalMgr::stampOnTerrain` | `0x00182a70 DecalMgr::StampOnTerrain` | verified | Terrain::RayIntersect with 500; Ray::PointAt; CreateTerrainDecal |
| `DecalMgr::stamp` | `0x00182ae0 DecalMgr::Stamp` | verified | enabled; size > 1000 (ordered) refused; angle·0.017453292f stored; MATerrain: the terrain global (G17, pending); executing (0x800) MARoad: its node (G13's 0x0011d1c0, pending); executing MACorporal: its node |
| `DecalMgr::stampManaged` | `0x00182be0 DecalMgr::StampManaged` | verified | Stamp(…, 0) ≠ null |
| `DecalMgr::stampConforming` | `0x00182c10 DecalMgr::StampConforming` | verified | Stamp(…, 1), the decal returned (the original's tail keeps EAX) |

## Reassigned

The decal base's functions 0x0018d840 (slot 1), 0x0018d860 (the pool
global's setter), 0x0018d870 (SetVisible), 0x0018d890 (Draw) and
0x0018d8b0 (the constructor) sit at the end of unit G11's address range;
their class (Class_31185c) is this unit's, so they are ported here. The plan
should move them to G09 (`local/work/scripts/port/segments.py`).

## Not ported

| MA | What | Why |
| --- | --- | --- |
| `0x001974b0` | the destructor of Class_311e80 (a vtable-only object; its deleting destructor `0x001974c0` is unit G03's): it restores the vtable | called only from the exception-unwind funclet `0x00231d40`; the port has no exceptions and C++ destroys the object itself (not needed) |

## Calls into other units (pending stubs, `src/game/weapons/G09Pending.cpp`)

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| `0x0010a0c0` (placing an entity at a point), MABarrel +0x98/+0xd8/+0xdc/+0xf8 (`0x001135b0`) | G08 | the effect spawns, Update, SetBarrel | out = the point; 0, false, 0, 0 |
| `0x00114070` (the wrapped angle difference) | G43 | UpdateHoming | 0 (the direct angles always win) |
| `0x00130d30 MAEffect::AttachTo`, `0x00130b40 SetKillTimer`, `0x00130860 SetDirectDamageTimer`, MAEffect +0x22c, MAEffectShield +0x1ac (`0x001309f0`) | G21 | the effect spawns, the hit filter | nothing; 0 |
| MAMech +0x9a8 (`0x000f3cd0`) | G05 | SpawnHitEffect | nothing |
| `0x0018acf0 MAAIBrain::OnProjectileHit` | G11 | NotifyTargetBrain | nothing |
| `0x0011d1c0` (an MARoad's node) | G13 | Stamp | none |
| the terrain global 0x387d38 (`0x000dea40`), the terrain entity 0x387d34 (`0x000debc0`), `0x000de970 MATerrain::GetHeightXZ`, `0x0013b9f0 MATerrainInfo::Get`, `0x0013baa0 IsInZone`, `0x0013ba30` | G17 | Stamp, the effect spawns, Update, ZoneHitEffect | none, none, 0, none, false, 0 |
| `0x001a8850` (the decal node) | G20 | TerrainDecal | none (the decal has no node) |

Called directly: the World (G02: SpawnTemplate, the SceneMgr and SDS
getters), MAGameState (G02: Get, ShouldSyncVisual, and the last player
impact at +0x9f0, which G02's record called "no reader found"; G02's header
now names it), GameRandom (G02), MACorporal (G04: position, body, node,
flags, the ignored UID now has a getter), MAMover (G07: Update, Activate,
Preload, CopyFrom, Save/LoadProperties, slot 42), MADamageMsg (G07), E15's
library, entities and tree, E16's MoePhysicsBody and MoeImpactInfo,
E07/E08's scene nodes, Object3D, SceneQuery and RayQuery, E13's terrain
patches and ray cast, E18's spheres and volumes, E03's Renderer::Get,
vertex groups, index lists, meshes and Vector3::Length, E05's material
render state, core's math.

## Stubs of other units replaced by this unit

G30's DecalMgr::Get, DecalMgr::StampConforming and the shadow decal's
SetVisible (0x0018d870), slot 2 (0x00196610) and Draw (0x0018d890): the
blob shadows now stamp conforming decals (with no node and no mesh until
G20 and G17 land). G02's DecalMgr::DeleteAll and ~DecalMgr in
Game::UnloadLevel, the level change and the respawn (each through
DecalMgr::Get). G04's and G07's MAProjectile field stubs (+0x1f0, +0x218,
+0x228, +0x258) in MACorporal::PreDamage and OnDamageMessage, MechArmor's
damage rule and MAMover::PostDamage. E18's Vector2::Normalize in
LQTSDS::QueryRay (the ray walk now has its length). MACorporal::OnRemove
(G04) deletes the blob shadow's decal (+0x184).

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the plan's integration test | fire each projectile type on flat terrain for 120 fixed frames and dump the trajectories | units G08 (MABarrel::SpawnProjectile), G17 (the terrain) |
| the decals' scene node | TerrainDecal and ConformingTerrainDecal have no node, so nothing is drawn | unit G20 (0x001a8850) |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`test_decals.cpp`: Vector2::Normalize (the rule, −0 from the zero path),
ComputeCorners against the formula with core's SinCos, ComputeBounds (the
extent, NaN corners never taken), the UV projection of the square's
corners, BuildOrientation (−Z onto the normal, the point in row 3, the roll
leaving the normal), the pool's buckets and FindBucket, the manager's
singleton and pool global, Add's eviction of the oldest and DeleteAll,
Stamp's early exits. `test_projectile.cpp`: the constructor's values and
flags, the factory, the properties (keys, defaults, CanKnockdown's 0), the
template copy, SetFuse and SetBarrel, PitchOf's two forms, the message
handler (only 0x65 with a sender), BlastDamage's constructor, Fire's
early exit and DamageEntity's filters.

## Review

A second pass read these originals again with REA (assembly for the x87
review list and every function that stores floats) and compared them with
the port: 0x0012a050, 0x0012a610, 0x0012aa80, 0x0012ac60, 0x00196b00 (the
x87 list), 0x0012afb0, 0x00129f00, 0x00129cd0, 0x0012a330, 0x00129d90,
0x00129e00, 0x00129110, 0x00128ee0, 0x00128c90, 0x00129c00, 0x0012c560,
0x0012b170 (keys and variant types), 0x00129ea0, 0x00128e40, 0x0012a130,
0x0012ab70, 0x0012a290, 0x00128ad0, 0x00129a50, 0x00128be0, 0x0018ed10,
0x0018ef00, 0x00196c70, 0x00196810, 0x00196e70, 0x00196aa0, 0x001964a0,
0x001971d0, 0x00197060, 0x001955e0, 0x001957e0, 0x001953c0, 0x00182ae0,
0x001826b0, 0x00182800, 0x001829a0, 0x00182580, 0x00182620, 0x00182520,
and the vtables 0x00304a04-0x00304adc, 0x0031185c, 0x00311e2c, 0x00311e48,
0x00311e64. One difference was found and fixed: Update's fuse test is
ordered (a NaN fuse time never burns down), where the port had let a NaN
fuse kill the shot.

## Summary

89 rows (covering 103 of the 104 functions of the unit and the five decal-base
functions of G11's range): verified 83, fixed 1, deviation 5, inferred 0,
open 0, openma 0; not ported 1 (an unwind-only destructor); missing 3.
