# Parity record: G10 (the other units)

## Scope

Unit G10 of the port plan: the units other than the 'Mech, every one an
MAMover (unit G07) with an embedded AI brain (unit G11): MAPerson, the
infantry and civilians (the animation chosen from speed, turn and the
brain's shots, the 'Mech crush); MAFlyer, the helicopters, planes and drop
ships (the helicopter's hover and height hold, the plane's bank, the crash
that keeps the destroyed message until the flyer lands); MATurret and
MATank, with their two extra bodies (the turret's yaw and the barrel's
pitch) posed onto the model's nodes; MAVehicle, the soft vehicles a 'Mech
kicks over; MAElemental, the debug-driven walker.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/units/MAPerson.h/.cpp` | | P | MAPerson (0x404 bytes, 47 slots) |
| `src/game/units/UnitHelpers.h/.cpp` | | P | the slot bodies the unit vtables share (0x137910, 0x137f50, 0x137980), the turret and tank track-node callbacks |
| `src/game/units/RegisterG10.cpp`, `G10.regunit` | | P | the factories |
| `src/game/units/G10Pending.h/.cpp` | | O | the stubs of G10's calls into code not ported yet |
| `tests/game/units/*` | | O | unit tests and the retail Mission01 run |

Original address ranges: 0x110310-0x110397, 0x110440-0x1108bd,
0x1109e0-0x1113f7, 0x111510-0x1117d9, 0x111a80-0x11315a, 0x137870-0x137926,
0x137970-0x137a6e, 0x137c20-0x137f88, 0x1380e0-0x13845c, 0x1387c0-0x1397fd,
0x139920-0x139bcb, 0x139eb0-0x13afa2, 0x13b010-0x13b15e, 0x13b1f0-0x13b9c9,
0x235570-0x2355a8, 0x235a50-0x235ac8 (113 functions).

Classes (vtables read from the executable's index): MAPerson (0x301df8,
0x301de0 at +0x98, 0x301de8 at +0x24, 0x301df0 at +0x20).

The brains are unit G11's: each unit's constructor builds its brain in place
in the original (MAPerson at +0x238, the others at +0x1e4) and calls its
slots 5 (Attach) and 6 (Update); OpenMA holds a pointer the pending
constructors leave null, so the units run without thinking until G11 lands.
The brains' Attach stubs answer true so that the units still activate.

Every function was read in the assembly except the trivial ones marked
"decomp" (field copies, getters, a string); the stores of the float code
and the comparison polarities are noted per row.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAPerson::MAPerson` | `0x00110640 MAPerson::MAPerson` | verified | decomp: MAMover's; +0x1e4 = 0, thresholds 0.05, 0.3, 0.6; the brain (MA 0x0018c4e0, pending); flag 0x1000; +0x3f8 = +0x3fc = 45, +0x3f0 = 0, +0x3f4 = 100; +0xb4 = 2; eight speeds 1.0; MoeEntity flag 0x8; eight handles -1. +0x1f4 and +0x400 are not set (OpenMA: 0) |
| `MAPerson::create` | `0x00110d20 MAPerson::Create` | deviation | 0x404 bytes from the "Moe\MoeEntity" heap in the original; the C++ allocator here (memory only) |
| `MAPerson::~MAPerson` | `0x00110320`, `0x00110730` (scalar deleting), `0x00110630` (observer thunk) | verified | the brain's destructor (MA 0x0018c4d0, pending), MAMover's |
| `MAPerson::classInfo` | `0x00110310 MAPerson::GetClassInfo` | verified | 0x0034c5c0 |
| `MAPerson::isValidParent`, `unitIsValidParentOnCorporal` | `0x00137f50` (named MAEntityShared_IsValidParent_137f50) | verified | decomp: null false; kind of MACorporal true; else MAMover's (MA 0x00105740) |
| `MAPerson::typeName` | `0x00110510` | verified | "Civilian" |
| `MAPerson::update` | `0x001104d0 MAPerson::Update` | verified | the corporal's bit 0x4000 = IsSoldier (+0x3f0), brain slot 6 (MA 0x0018bc90, pending), MAMover::Update |
| `MAPerson::activate` | `0x00110750` (named maybe_MAPerson::Activate), `0x00110840` (its tail, a separate Ghidra function) | verified | assembly: MAMover::Activate; a parent kind of MACorporal: IgnoreCollisionsWith(parent), body SetSpeedCap(0); +0x1a0 == 0.0 (ordered; NaN keeps it) takes +0x3f4; brain slot 5 with the person (pending: true); with a node: the sphere's centre is the node's world sphere centre (+0xd8) less its position (MA 0x0004c200), each component a float store; radius float(r * 0.8f) (0x002fcba8); a new SphereVolume (MA 0x0004c750, 0x001fa7c0) set with SetBoundingVolume(vol, false), the node's flag 0x1000; the corporal's 0x40. OpenMA: a missing body skips the speed cap |
| `MAPerson::copyFrom` | `0x001105d0 MAPerson::CopyFrom` | verified | decomp: +0x3f0..+0x3fc, then MAMover's. OpenMA: a source that is no MAPerson gives nothing (the original reads it regardless) |
| `MAPerson::processCollisions` | `0x000117e0` (slot 25) | verified | the shared no-op |
| `MAPerson::updateAfterStep` | `0x00110a80` | verified | assembly, x87: the heading difference (MA 0x00114070, unit G43, pending: 0) stored as a float; speed and target speed: max == 0.0 gives 0 and 0 (NaN divides); else inv = 1/max unrounded, speed' = float(float(speed) * inv), target' = float(inv * target); the fired flag (brain +0x194, pending) gives Firing and clears it; a soldier with a target (brain +0x88, pending), \|speed'\| <= walk and \|angle\| < 50 (both ordered) FirePose; \|speed'\| > walk: Run if \|target'\| > run else Walk; else Walk when the yaw rate > 0 else Stand. Primary animation (MA 0x00052160) kept at +0x400 when not 0; a changed state with a node: handle (MA 0x00110590) to +0xb0, slot 3 PlayAnimationIdx(handle, 1.0, speed). OpenMA: a model that is no animation node stops after the state |
| `MAPerson::animationHandle` | `0x00110590` | verified | decomp: the name table 0x0034c5e8 ("", walk, walkfast, run, fire pose, firing; 6 and 7 none) through slot 1 FindAnimation, cached at +0x218. OpenMA: no name searches "" |
| `MAPerson::animationProgress` | `0x00110520` | verified | assembly: 0 unless +0x400 is the handle; slot 5 rounded to float; 1 when it is the primary one and exactly 0 |
| `MAPerson::stateAnimationProgress` | `0x00110cd0` | verified | decomp: the handle cached inline, then 0x00110520; called by the person attack states (MA 0x001a0310, 0x001a0b50, unit G12) |
| `MAPerson::preDamage` | `0x001109e0` | verified | assembly: a sender kind of MAMech: speed = ftol(SqrtClamped(float((x*x + y*y) + z*z))) of its body's velocity; above +0xdc (unsigned) with hit points: slot 23 TakeDamage(speed, sender); MAMover::PreDamage only for other senders. OpenMA: a null sender is no 'Mech (the original calls IsKindOf through null) |
| `MAPerson::postDamage` | `0x00110460` | verified | assembly: no sender entity: ApplyImpact(msg +0x18, false); not rubble nor power-up: ApplyImpact(.., true); then MAMover::PostDamage |
| `MAPerson::brain` | `0x00110390` (slot 42) | verified | +0x238 |
| `MAPerson::saveProperties` | `0x00110dd0 MAPerson::SaveProperties` | verified | decomp: PersonIsSoldier (int32), EngageRadius, EngageArc, PitchLimit (float), then MAMover's |
| `MAPerson::loadProperties` | `0x00111080 MAPerson::LoadProperties` | verified | decomp: PersonIsSoldier default 0; the floats default to the current values; then MAMover's (which reads EngageRadius again into +0x1a0) |
| (inherited) | `0x001378e0` (slot 2 of the six units and of MAEffectCluster, MAProjectile, MARubble, MAEffectShield ...) | verified | decomp: forwards to MA 0x0017ad30, MACorporal::Validate's copy: the units inherit MACorporal::validate |
| (inherited) | `0x00110440` (receiver slot 0 of MAPerson, MATurret, MATank) | verified | decomp: MACorporal::OnMessage, then the message's type read and dropped: inherited |
| `registerG10` | `0x00235570 StaticInit_Register_MAPerson` | verified | the class in the registry's slot 164 (B01's table); the factory attached here |

## Missing

| MA | What porting it needs |
| --- | --- |
| `0x001103a0`, `0x001108c0`, `0x00110960` | the editor's attribute slots (not ported) |

## Summary

Rows: 21. verified 20, deviation 1.
