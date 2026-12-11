# Parity record: G21 (effect entities and pickups: MAEffect, MAEffectCluster, MAEffectShield, MARubble, MACorporalDestroyed, MAPowerUp, MAPowerupDrop, MACrateGenerator)

## Scope

Unit G21 of the port plan: the game's effect entities, the wrecks and the
pickups (local/re/maps/fx.md 9, subobj.md 6.5-6.6, mech.md 8, gameobj.md 8).

* `MAEffect` (MoeClassInfo 0x0034cb18, 0x230 bytes, vtables 0x305cd8 /
  0x305cc0 at +0x98 / 0x305cc8 at +0x24 / 0x305cd0 at +0x20): an MACorporal
  whose visuals are data (its model and modifier tree), with a delayed
  blast (unit G09's BlastDamage at +0x18c), a timed removal with an optional
  direct hit, and an attachment to an owner or a mech's skeleton.
  `MAEffectCluster` (0x0034c8c0, 0x260), `MAEffectShield` (0x0034caf0,
  0x250) and `MARubble` (0x0034cac8, 0x240) derive from it.
* `MACorporalDestroyed` (0x0034d8cc, 0x19c, vtables 0x310060 ...): wrecks,
  limbs and debris; the wreck limit of 30.
* `MAPowerUp` (0x0034bd00, 0x1d4, vtables 0x2fa200 ...): the power-up crate,
  its HUD icon table and the active limit of 50; `MAPowerupDrop`
  (0x0034da90, 0xa0, an MAEntity) and `MACrateGenerator` (0x0034d87c, 0xb0,
  an MADummyObj).

Address ranges (units.json): 0xcec50-0xd118d (MAPowerUp), 0x123900-0x1245ed
(MAEffectCluster), 0x12fa90-0x131a25 (MARubble, MAEffectShield, MAEffect),
0x179c90-0x17a349 (MACrateGenerator), 0x17ac90-0x17b679
(MACorporalDestroyed), 0x188860-0x1891bb (MAPowerupDrop) and the eight class
registrations 0x2352a0-0x236648: 145 functions.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/fx/MAEffect.h/.cpp` | 149 / 306 | P | MAEffect |
| `src/game/fx/MAEffectCluster.h/.cpp` | 77 / 139 | P | MAEffectCluster |
| `src/game/fx/MAEffectShield.h/.cpp` | 84 / 126 | P | MAEffectShield |
| `src/game/fx/MARubble.h/.cpp` | 68 / 70 | P | MARubble |
| `src/game/fx/MACorporalDestroyed.h/.cpp` | 104 / 193 | P | MACorporalDestroyed, the wreck deque |
| `src/game/pickups/MAPowerUp.h/.cpp` | 173 / 486 | P | MAPowerUp, the HUD icon table, the active deque |
| `src/game/pickups/MAPowerupDrop.h/.cpp` | 83 / 173 | P | MAPowerupDrop |
| `src/game/pickups/MACrateGenerator.h/.cpp` | 84 / 157 | P | MACrateGenerator |
| `src/game/fx/RegisterG21.cpp`, `G21.regunit` | 41 / 1 | P | the factories, the three static initialisers |
| `src/game/fx/G21Types.h` | 31 | O | the stand-in of unit G09's BlastDamage record |
| `src/game/fx/G21Pending.h/.cpp` | 68 / 75 | O | the unit's `MA_PENDING` stubs |
| `tests/game/fx/test_effects.cpp` | 484 | O | unit tests (no data): effects, wrecks, the wreck limiter |
| `tests/game/pickups/test_pickups.cpp` | 450 | O | unit tests (no data): power-ups, the active limiter, the icons, drops, the generator |
| `tests/game/fx/test_retail_effects.cpp` | 245 | O | the records of GlobalEntities, Mission01 and DES_Colosseum; the effect, wreck and power-up templates |

Class layout: members in the original's offset order with the offsets in
comments (PLAN.md 4.5). The blast (+0x18c..+0x1a3) is unit G09's
BlastDamage; until G09 lands it is a plain stand-in record
(`g21_pending::BlastDamage`, its constructor's zeros) whose Fire goes
through `G21Pending.h`. MAMech's fields the code reads or writes (+0x1e4 the
armour, +0x4b0 the skeleton node, +0x8a4/+0x8a5, +0x9a8), the weapon
loadout's answers (G08), the terrain entity 0x387d34 (G17) and the shield
modifier (G23) go through stubs too. The three static containers
(0x387c40 the HUD icon table, 0x387c4c the active power-ups, 0x389290 the
wrecks) are function-local statics rebuilt by their static initialisers
(slots 143, 144, 285); the STLport deque behind the two limiters is
`std::deque` (only the front is popped and the back pushed: nothing order
dependent beyond FIFO).

Numerics: every function that loads, stores or compares a float was read in
assembly (REA `procedure_assembly`): 0x00123cf0 (the x87 review list),
0x001312f0, 0x00130820 (pseudocode with the flags), 0x00130b40, 0x00130d30,
0x00130f40, 0x001304a0, 0x00130530, 0x000cf1e0, 0x000cf430, 0x000cf4e0,
0x000cf780, 0x0017aee0, 0x0017b040, 0x0017b0f0, 0x00179f00, 0x00179fb0,
0x00188ae0. Float members are rounded where the original stores
(`FSTP`/`FST dword`), intermediates are `X87` (double, the 53-bit control
word), comparisons keep the original's polarity (`TEST AH, 0x41 / 0x05 /
0x44` idioms, noted per row), the double game time and frame step are used
where the original loads them as doubles and the float `now` where it
stores one. The one `_ftol` caller (0x000cf1e0) uses core's `ftol32`; the
FastLength3 callers (0x000cf4e0, 0x00179f00) core's `math::fastLength3`; the
transcendentals of 0x00123cf0 are core's `math::sin/cos` (FSIN/FCOS:
ulp-level until hardware reference data exists). Constants are the
original's: 0 (0x2e83ac), 0.0 / 1.0 doubles (0x2e8db8, 0x2e9558), 0.5
(0x2e9e64), 90 (0x2fb20c), 0.017453292 (0x2ea128, 0x3c8efa35), 360
(0x43b40000), 2^32 (0x2e98bc), 0.2 (0x2ebc6c), 10 (0x41200000), 0.1
(0x2e8678), 15 (0x306770), 5 (0x40a00000), 30 / 5 (0x41f00000, 0x40a00000),
120 (0x42f00000), 0.09 (0x3db851ec), -pi/2 (0xbfc90fdb); the class
descriptors' statics 60 / 1 / 50 (0x34bd28..0x34bd30) and 13 / 13 / 1 / 30
(0x34d8f4..0x34d900).

## Functions

### MAEffect

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAEffect::MAEffect` | `0x001309f0 MAEffect::MAEffect` | verified | +0x188 0, the blast (G09's constructor 0x0018ecf0: zeros, the stand-in's initialisers), delay, done, attachment 0, the transform at +0x1b0 SetIdentityEuler, +0x21c..+0x228 0, +0x22c -1, indestructible (+0x94), entity flag 0x8, corporal flags 0x8000 and 0x4000 cleared, MoeEntity's SetCollidable(0) (not the slot) and the node's / body's setters when they exist |
| `~MAEffect` | `0x00130b20` (scalar deleting), `0x001307b0 MAEffect::~MAEffect`, `0x001309e0` (the observer's thunk) | verified | |
| `MAEffect::create` | `0x00130e90 MAEffect::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (as every Create row) |
| `MAEffect::classInfo`, `typeName` | `0x001307a0`, `0x00130960` | verified | "3D Effect/Object" |
| `MAEffect::activate` | `0x00130820 MAEffect::Activate` | verified | MACorporal's; done unless damage != 0 and the radius is above 0 (a NaN radius keeps the blast pending: the flags of the decompiled compare) |
| `MAEffect::onRemove` | `0x00130b80` (named maybe_MAEffect::Deactivate), `0x0012fb20` (an identical copy in the three subclasses' slot 10) | verified | attachment cleared; kill timer on (== 1) and a parent that is exactly an MAMech: its +0x9a8 = 0 (pending, G05); MACorporal's OnRemove (a tail jump) |
| `MAEffect::copyFrom` | `0x00130970 MAEffect::CopyFromTemplate` | verified | +0x188, damage, radius, delay, done, then MACorporal's. OpenMA copies the fields only from an MAEffect (the original's IsKindOf answer is ignored) |
| `MAEffect::setDirectDamageTimer` | `0x00130860 MAEffect::SetDirectDamageTimer` | verified | pending = kill timer or on; corporal flag 0x8000000 when on; the time as given (not added to the game time) |
| `MAEffect::detach` | `0x00130950 MAEffect::Detach` | verified | |
| `MAEffect::setKillTimer` | `0x00130b40 MAEffect::SetKillTimer` | verified | x87: (double) game time + seconds, stored as a float |
| `MAEffect::rayTestEntity` | `0x00130bd0` (named maybe_MAEffect::RayTestEntity) | verified | InitRay, type 3, details wanted, the scene's RayQuery; OpenMA: nothing without a scene |
| `MAEffect::attachTo` | `0x00130d30 MAEffect::AttachTo` | verified | owner UID, none without an owner with a node; skeleton = argument && exactly MAMech && +0x4b0 (pending); offset own position less the owner's (each component rounded), or the position in the skeleton's inverse world matrix; +0x1b0 the node's world transform. OpenMA reads the owner as an MACorporal (a non-corporal has no node) |
| `MAEffect::applyDirectDamage` | `0x00130f40 MAEffect::ApplyDirectDamage` | verified | direct hit on and damage != 0, the attached entity found; an exact MABuilding: the direction building - effect (floats), the ray from effect - 0.2 * direction, length 10; only a hit whose node's owner is the building counts: impact leverArm = the ray's point, +0x04 = damage * 0.1, +0x08 = damage (as unsigned), +0x0c 0, normal (0, 1, 0), other the building, +0x48 the hit's leaf. Others: an empty impact naming the effect, normal (0, 1, 0). Both: not splash, handed to the receiver's slot 0 at once (not posted). OpenMA: the query result starts empty (a ray that hits nothing finds no building; the original reads its stack) |
| `MAEffect::update` | `0x001312f0 MAEffect::Update` | verified | blast: delay counts down while > 0 or NaN (`TEST AH, 0x41 / JP`), else done and Fire (pending, G09) at the position; removal when game time (double) > kill time: direct hit, slot 32, SetPendingDelete; attachment: an owner gone or with corporal flag 0x80000000 clear drops it and returns before MACorporal's Update (as the original); skeleton: the offset through the bone's world matrix (+0x110), a missing skeleton drops it and runs MACorporal's Update; else offset + owner position (rounded per component); SetPosition; MACorporal's Update. OpenMA: an owner that is no MACorporal counts as gone |
| `MAEffect::saveProperties`, `loadProperties` | `0x00131490`, `0x00131740` | verified | EffectBlastDamage (uint32), EffectBlastRadius, EffectBlastDelay (float), EffectBlastDamageDone (int32 0/1) |
| (inherited) | `0x0017ad30` (slot 2, ported in G04's MACorporal.cpp), `0x00126cd0` (slot 3), `0x00130940` (receiver slot 0) | verified | forwards to or identical copies of MACorporal's Validate, IsValidParent and OnMessage |

### MAEffectCluster

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAEffectCluster::MAEffectCluster` | `0x00123ae0` | verified | +0x230..+0x23c, +0x250, +0x254 0; InitalDelay 3.0; +0x240..+0x248 not written |
| `~MAEffectCluster` | `0x00123b40`, `0x00123910`, `0x00123ad0` (thunk) | verified | |
| `MAEffectCluster::create` | `0x00123e80 MAEffectCluster::Create` | deviation | C++ allocator |
| `classInfo`, `typeName` | `0x00123900`, `0x00123a50` | verified | "3D Effect Cluster" |
| `MAEffectCluster::activate` | `0x00123940 MAEffectCluster::Activate` | verified | remaining = Number, next = 0 |
| `MAEffectCluster::copyFrom` | `0x00123a60 MAEffectCluster::CopyFromTemplate` | verified | OpenMA: only from an MAEffectCluster |
| `MAEffectCluster::update` | `0x00123cf0 MAEffectCluster::Update` | verified | x87 (assembly): none left: SetPendingDelete and return (no MAEffect update). now = (float) game time; past it (`next < now`, `TEST AH, 5 / JP`): next == 0 (`TEST AH, 0x44`) starts the delay, float(now + delay), then MAEffect's update and return; else Detach, next = float((double) game time + SpacingTime), d = float(N * S * 0.5 - R * S) with N and R unsigned (FILD + 2^32), the angle float((heading + 90) * 0.017453292) for each of sin and cos (the body read twice), x += sin * d, z += cos * d (rounded), heading float(GameRandom.RandFloatRange(0, 360)) drawn after both, slot 29 (EffectUID, pos, heading, 0, 0, false, 0), remaining - 1. FSIN/FCOS: ulp-level. OpenMA: heading 0 without a body |
| `saveProperties`, `loadProperties` | `0x00123f30`, `0x00124270` | verified | EffectUID, NumberOfEffects (uint32), LinearSpacing, SpacingTime, "InitalDelay" (float; the key as spelt) |
| (inherited) | `0x001378e0` (slot 2), `0x0012fb30` (slot 3), `0x0012fb20` (slot 10), `0x0012fbb0` (receiver slot 0) | verified | forwards to or identical copies of MACorporal's Validate, IsValidParent, MAEffect's OnRemove and MACorporal's OnMessage (0x0012fb30 and 0x0012fbb0 compared with 0x000e6750 and 0x000e8c40 rule by rule) |

### MAEffectShield

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAEffectShield::MAEffectShield` | `0x00130180` | verified | radius 1, max strength 0.5, strength 0.5, hit cost 0.09, recharge 0.09 |
| `~MAEffectShield` | `0x001303f0`, `0x001301e0`, `0x00130330` (thunk) | verified | |
| `MAEffectShield::create` | `0x00130340 MAEffectShield::Create` | deviation | C++ allocator |
| `classInfo`, `typeName` | `0x00130170`, `0x00130290` | verified | "Shield Effect" |
| `MAEffectShield::activate` | `0x00130210` | verified | MAEffect's, then slot 5 (collidable) |
| `MAEffectShield::copyFrom` | `0x001302a0` | verified | the original writes THIS shield's radius into the source (the template); OpenMA writes it only into an MAEffectShield (through the const reference the port's slot takes) |
| `MAEffectShield::update` | `0x001304a0 MAEffectShield::Update` | verified | x87: the node's slot 14 with (R, R, R); AttachTo(parent, false) while unattached; strength = rate * frameDt (double) + strength, kept at the maximum when above (`FCOM / TEST AH, 0x41`: a NaN keeps the sum), stored as a float; MAEffect's update. OpenMA: no scale without a node |
| `MAEffectShield::applyDamage` | `0x00130530 MAEffectShield::ApplyDamage` | verified | MACorporal's; the impact's leverArm (+0x38 of the message) through the node's inverse world matrix, negated (rounded per component), to the post-order walk from the shield (0x0006d900) with NotifyShieldModifier. OpenMA: only for a damage message and with a node |
| `MAEffectShield::notifyShieldModifier` | `0x001302e0 MAEffectShield::NotifyShieldModifier` | verified | an exact MAModSubObjectShield: OnHit (0x00145de0, pending G23), +0xfc 30, +0x100 5 (pending G23), ends the walk; others go on |
| `saveProperties`, `loadProperties` | `0x001305d0`, `0x001306b0` | verified | Radius (float) |
| (inherited) | `0x001378e0`, `0x0012fb30`, `0x0012fb20`, `0x0012fbb0` | verified | as MAEffectCluster's |

### MARubble

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MARubble::MARubble` | `0x0012faa0 MARubble::MARubble` (and its inline copy in Create) | verified | +0x230..+0x238 0 |
| `~MARubble` | `0x0012fd20`, `0x0012fae0`, `0x0012fc20` (thunk) | verified | |
| `MARubble::create` | `0x0012fc30 MARubble::Create` | deviation | C++ allocator |
| `classInfo`, `typeName` | `0x0012fa90`, `0x0012fbc0` | verified | "Rubble" |
| `MARubble::update` | `0x0012fe10 MARubble::Update` | verified | MAEffect's; the start the first update's game ms (0x364608, read after it); Damage 0 once start + AccumulationTime < now (32-bit unsigned) |
| `MARubble::copyFrom` | `0x0012fbd0 MARubble::CopyFrom` | verified | OpenMA: only from an MARubble |
| `saveProperties`, `loadProperties` | `0x0012fe50`, `0x0012ffd0` | verified | Damage, AccumulationTime (uint32) |
| (inherited) | `0x0012fb10` (slot 9, a forward to MAEffect::Activate), `0x001378e0`, `0x0012fb30`, `0x0012fb20`, `0x0012fbb0` | verified | |

### MACorporalDestroyed

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MACorporalDestroyed::MACorporalDestroyed` | `0x0017aca0` | verified | +0x188..+0x194 0, corporal flag 0x4 cleared, indestructible |
| `MACorporalDestroyed::m_fading` initial value | (none: `0x0017aca0` leaves +0x195 as the heap gave it) | inferred | false at construction; only Update and EnforceWreckLimit write it (to 1), so a non-zero heap byte would make a registered wreck delete itself at its expiry instead of fading |
| `~MACorporalDestroyed` | `0x0017aec0`, `0x0017ad00`, `0x0017ae00` (thunk) | verified | |
| `MACorporalDestroyed::create` | `0x0017ae10 MACorporalDestroyed::Create` | deviation | C++ allocator |
| `classInfo`, `typeName` | `0x0017ac90`, `0x0017ad50` | verified | "Generic 3D Object (Destroyed)" |
| `MACorporalDestroyed::activate` | `0x0017aee0 MACorporalDestroyed::Activate` | verified | x87: corporal flags 0xa000 cleared, the node's shadow off, not registered, expiry float(game time + 13); DamageTimer > 0 (`TEST AH, 0x41`): slot 5 (collidable), +0x11c 0, +0xb4 2, the timer float(game time + timer) |
| `MACorporalDestroyed::copyFrom` | `0x0017add0` | verified | DamageTimer, DamageAmount (the original asks nothing; OpenMA only from an MACorporalDestroyed) |
| `MACorporalDestroyed::updateFade` | `0x0017b040 MACorporalDestroyed::UpdateFade` | verified | x87: float((expiry - game time) / 1); mask 0x102, bits (bits & ~0x14 | 0x8) & ~0x400 (alpha blend, no z write); the alpha (0x40) when not < 0 and not > 1 (NaN passes); slot 15 |
| `MACorporalDestroyed::update` | `0x0017b0f0 MACorporalDestroyed::Update` | verified | MACorporal's; collidable (both bits) while game time < damage end (`TEST AH, 5 / JP`: NaN is off); fading fades; past the expiry (`TEST AH, 0x41`): registered and not fading starts a 1 s fade and returns; registered and fading is deleted; otherwise the node's collidable bits off, corporal flag 0x80000 cleared, the node's owner null, deleted |
| `MACorporalDestroyed::registerWreck` | `0x0017b300 MACorporalDestroyed::RegisterWreck` | verified | registered, expiry float(game time + 13), the UID pushed (0x00182400, the deque's push_back) |
| `MACorporalDestroyed::enforceWreckLimit` | `0x0017b1c0 MACorporalDestroyed::EnforceWreckLimit` | verified | while the count (taken before each pop) is above 30 and the deque not empty: the front looked up in World +0x98; a live MACorporalDestroyed ends the walk at the limit, else starts its fade (float(game time + 1)); the front popped. Stale UIDs are popped even at the limit until a live one is at the front (the loop's condition is a non-empty deque) |
| `wrecks`, `constructWrecks` | `0x00236490 StaticInit_Object_389290` (slot 285) | verified | the deque 0x389290; its constructor 0x000cfc10 is std::deque's |
| `saveProperties`, `loadProperties` | `0x0017b360`, `0x0017b4e0` | verified | DamageTimer, DamageAmount (float) |
| (inherited) | `0x0017ad30` (G04), `0x00126cd0`, `0x00126ca0` (slot 10, a forward to MACorporal's OnRemove), `0x000fd3a0` (slot 11, a copy of MACorporal::Preload), `0x00130940` | verified | |

### MAPowerUp

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAPowerUp::MAPowerUp` | `0x000cfa50 MAPowerUp::MAPowerUp` | verified | the two strings empty (0x2e8393 is ""), armour, upgrades, flags, times 0, icon index -1, entity flag 0x8, MoeEntity's SetCollidable(1) and the node's (1, 1), corporal flags 0x8000 and 0x4000 cleared |
| `~MAPowerUp` | `0x000cfcf0`, `0x000cfb90`, `0x000cfb80` (thunk) | verified | |
| `MAPowerUp::create` | `0x000cfc40 MAPowerUp::Create` | deviation | C++ allocator |
| `classInfo`, `typeName` | `0x000cec50`, `0x000cede0` | verified | "Powerup Crate" |
| `MAPowerUp::validate` | `0x000cfe50` | verified | MACorporal's; then, with a sound, the ChatterBox HAVING the event fails ("Sound event not available '<name>'", the error replaced): the check is inverted in the original (as MAActionSound's, unit G29); only the editor calls slot 2. OpenMA: no ChatterBox passes |
| `MAPowerUp::update` | `0x000cf4e0` | verified | x87 (assembly): MACorporal's; expiring: timer float(timer - frameDt), fade, deleted when the stored timer <= 0; timed: the unrounded difference (`FST`, then the compare) <= 0 starts the fade (1 s); FastLength3 of the body's velocity not 0 (`TEST AH, 0x44 / JNP`: NaN clears too) clears corporal flag 0x1000. OpenMA: no velocity test without a body |
| `MAPowerUp::preActivate` | `0x000cfdd0` | verified | the scene read and dropped; with a HUD icon: the renderer's slot 16 loads it (its answer & 1), RegisterHudIcon, the load's reference released; MACorporal's Preload AND the load (both evaluated). OpenMA: nothing loads without a renderer |
| `MAPowerUp::copyFrom` | `0x000d0160` | verified | armour, refill, the six upgrades, the sound and the icon name (when the objects differ), then MACorporal's; the cloak's fields are not copied. OpenMA: only from an MAPowerUp |
| `MAPowerUp::isUseful` | `0x000cedf0` | verified | an exact MAMech with armour whose location 0 is at or below 0 takes nothing; armour useful when a location (kind of MAMech) or the hit percentage (+0x8c) is below 100; the loadout (+0xbc): a refill when 0x000c6320 says no, an upgrade group with active barrels when 0x000c5030 or 0x000c62e0 says no (G08, pending). OpenMA: a null collector, or one that is no MAEntity / MACorporal, takes nothing from those branches |
| `MAPowerUp::collect` | `0x000cf3b0` | verified | once: the sound (ChatterBox::PlayEvent(name, collector, false)), slot 32, ApplyArmor, the refill (MACorporal's 0x000e62a0 on the collector), the upgrades, the cloak, the HUD timer |
| `MAPowerUp::applyArmor` | `0x000cf1e0 MAPowerUp::ApplyArmor` | verified | x87 / ftol: outside network games and under an MAPlayer, scale = float(MADifficulty::GetScale(4, 4)); a mech (kind of): per location ftol(armour (int) * scale), cur + amount kept at max, a negative amount fills; both legs (3, 2) above 0 clear +0x8a5/+0x8a4 (pending G05); others: hit points the same, then UpdateHitPercent |
| `MAPowerUp::applyWeaponUpgrades` | `0x000cef20` | verified | MACorporal::SelectWeaponGroupFor (0x000e9260) count times per group |
| `MAPowerUp::applyCloak` | `0x000ceee0` | verified | EnableCloaking and a mover (kind of): its +0x1bc (DefenseType) 2, slot 43 (1, 0); CloakingDuration is not read here (nor elsewhere in this unit) |
| `MAPowerUp::startHudTimer` | `0x000cf320` | verified | parent kind of MAPlayer and an icon: MAPlayer's 0x000d2f90 with the index. OpenMA: nothing without a parent |
| `MAPowerUp::startExpiry` | `0x000cef60` | verified | timed, 60 s |
| `MAPowerUp::updateFade` | `0x000cf430` | verified | x87: float(timer / 1); mask 0x102, bits (bits & ~0x10 | 0xc) & ~0x400 (blend 3, unlike the wreck's 2), alpha within [0, 1] (NaN passes); slot 15 |
| `MAPowerUp::pushActive` | `0x000cfd90` | verified | std::deque's push_back for 0x00182400 |
| `MAPowerUp::findHudIcon`, `registerHudIcon` | `0x000cf360`, `0x000cfd10`, `0x000cef80` (STLport's find), `0x000cf8c0` (the vector's insert) | verified | the index of the texture becomes the power-up's; a new texture is appended with a reference (slot 9). OpenMA compares `it != end` (the original reads the element at the end when not found) |
| `MAPowerUp::hudIconTexture` | `0x000cf000` | verified | signed index below the size; a reference added |
| `MAPowerUp::releaseHudIcons` | `0x000cf630` | deviation | the original's loop never advances: with any icon in the table it releases the first and spins for ever (App::Shutdown, its only caller, never runs in retail). OpenMA releases every texture and empties the table |
| `MAPowerUp::enforceActiveLimit` | `0x000cf780 MAPowerUp::EnforceActiveLimit` | verified | as the wrecks' with 50 and the expiry flag +0x1c0 / timer 1 s (assembly: the count before each pop, World +0x98's FindByUID, the loop while not empty) |
| `hudIcons`, `active`, `constructHudIcons`, `constructActive` | `0x002352c0 StaticInit_Object_387c40` (slot 143), `0x002352e0 StaticInit_Object_387c4c` (slot 144), `0x000cfc10` (the deque constructor), `0x000cf670`, `0x000cf5b0` (its map allocation), `0x000cf752` (its unwind funclet) | verified | std::vector and std::deque; the STLport internals are replaced |
| `saveProperties` | `0x000d0230 MAPowerUp::SaveProperties` | verified | PowerupArmor, RefillAllAmmo, PowerupWeaponFireClass0..5 (int32), PowerupSound, HUDIconImage (string), EnableCloaking (int32), CloakingDuration (float) |
| `loadProperties` | `0x000d0890 MAPowerUp::LoadProperties` | verified | the same keys plus PowerupPrimary/Secondary/Tactical into the first three upgrades before the classes (which win when present); the strings to their first NUL |
| (inherited) | `0x00126cd0`, `0x000cec60` (slot 9, a forward to MACorporal::Activate), `0x00126ca0`, `0x00130940`; `0x000cfb70` (slot 6, ported in G04's MACorporal.cpp) | verified | |

### MAPowerupDrop

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAPowerupDrop::MAPowerupDrop` | `0x00188db0` (the constructor inline in Create) | verified | MAEntity's; entity flag 0x8; template 0, one power-up; children not updated (+0x35) |
| `~MAPowerupDrop` | `0x001889f0`, `0x00188870` | verified | |
| `MAPowerupDrop::create` | `0x00188db0 MAPowerupDrop::Create` | deviation | C++ allocator |
| `classInfo`, `typeName` | `0x00188860`, `0x00188960` | verified | "Powerup Drop" |
| `MAPowerupDrop::isValidParent` | `0x00188890` | verified | kind of MACorporal or MACrateGenerator, then 0x00070d30 (true). OpenMA: a null parent is not valid |
| `MAPowerupDrop::preActivate` | `0x00188970` | verified | the template spawned (scene nodes, loadouts, not activated), pre-activated and destroyed; true. OpenMA: nothing without a library |
| `MAPowerupDrop::copyFrom` | `0x001889b0` | verified | the template only; OpenMA: only from an MAPowerupDrop |
| `MAPowerupDrop::spawnPowerups` | `0x00188ae0 MAPowerupDrop::SpawnPowerups` | verified | x87 (assembly): network and not local: the host sends (World +0x48 slot 8 with count, index, position, template, number), the index + 1 everywhere; else 0 <= index < count, count >= 1, a library and the terrain (0x387d34, pending G17): steps 5 when count >= 2; owned = limit or the parent corporal's IsOwned; per power-up: SpawnTemplate (scene nodes, loadouts, activated), a failed spawn or one that is no MAPowerUp ends the loop; key = keyBase + i when keyBase != 0 (RegisterByKey); PreActivateTree; first child of the terrain; the body at `at` moved by (n / 4 + 1) * step along +x, +z, -x, -z by n % 4 (signed C division), y from `at`; corporal flag 0x100, SetFlag12(0), slot 21(0); owned: PushActive and, in a network game, StartExpiry; the index + 1 |
| `saveProperties`, `loadProperties` | `0x00188ea0 MAPowerupDrop::SaveAttributes`, `0x00189020` | verified | PowerupDrop, NumPowerups (uint32) |
| (inherited) | `0x00133f70`, `0x00124720`, `0x00122280`, `0x00124670`, `0x00126890` | verified | MAEntity's Validate forward, Update, Activate, nothing, MoeEntity's HandleMessage |

### MACrateGenerator

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MACrateGenerator::MACrateGenerator` | `0x00179d90` | verified | MADummyObj's; +0xa8, +0xac 0; +0x80 0; entity flags (& ~0x80) \| 0x508; RespawnTime 120 |
| `~MACrateGenerator` | `0x00179de0 MACrateGenerator::ScalarDeletingDtor`, `0x00179ca0` | verified | |
| `MACrateGenerator::create` | `0x0017a0d0 MACrateGenerator::Create` | deviation | C++ allocator |
| `classInfo`, `typeName` | `0x00179c90`, `0x00179ce0` | verified | "Powerup respawner (Multiplayer only)" |
| `MACrateGenerator::activate` | `0x00179e00` (named maybe_MACrateGenerator::Activate) | verified | MAEntity's (0x00122280), the last respawn float(game time) |
| `MACrateGenerator::copyFrom` | `0x00179d50 MACrateGenerator::CopyFrom` | verified | RespawnTime unless keepIdentity; OpenMA: only from an MACrateGenerator |
| `MACrateGenerator::nextDrop` | `0x00179eb0` | verified | the sibling of the last drop used (by UID), else the first child; the UID kept; the IsKindOf(MAPowerupDrop) answer ignored as in the original |
| `MACrateGenerator::powerupNearby` | `0x00179f00` | verified | x87: the library root's first MATerrain child's children that are exactly MAPowerUp, FastLength3 of the position difference (rounded per component) below 15 (`TEST AH, 5 / JNP`). OpenMA: false without a library, root or terrain |
| `MACrateGenerator::update` | `0x00179fb0 MACrateGenerator::Update` | verified | network host: now = float(game time); a power-up nearby restarts the wait (and returns after MAEntity's update); (now - last) > RespawnTime (`TEST AH, 0x41`): the wait restarts, the next drop spawns 1 (index 0, at the position, not local, no key, limited); MAEntity's update (0x00124720). OpenMA: a child that is no MAPowerupDrop drops nothing |
| `MACrateGenerator::drawHelper` | `0x0017a070` | verified | the arrow (0x0004aac0) at the position, Euler (0, -pi/2, 0), length 10, size 1, bytes 00 80 ff ff |
| `saveProperties`, `loadProperties` | `0x0017a180`, `0x0017a260` | verified | RespawnTime (float), then MADummyObj's |
| (inherited) | `0x00179cc0` (slot 2, ported in G04's MAEntity.cpp), `0x00131af0`, `0x0017b690`, `0x001433e0`, `0x00131b00` | verified | |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG21` | `0x002352a0`, `0x002357b0`, `0x00235950`, `0x00235970`, `0x00235990`, `0x00236410`, `0x00236470`, `0x00236630` (StaticInit_Register_*) | verified | the registrations are the registry's (slots 142, 182, 195-197, 281, 284, 298); the unit attaches the eight factories and the static initialisers of slots 143, 144 and 285 |

## Not ported

| MA | Function | Why |
| --- | --- | --- |
| `0x001891b0` | FUN_001891b0 | MAMechAIBrain's destructor body (vtable 0x0031175c, then MAAIBrain::~MAAIBrain 0x00189f30; callers 0x000f6a00, 0x001894c0, 0x00228860, 0x00228a30): unit G11's class, filed here by address only. Reassign to G11 |

## Calls into other units

Called directly (landed): G04 (MACorporal, MAEntity, MADummyObj), G02 (the
World, its network wrappers, GameRandom, MADifficulty, SetFlag12), G03
(GameOptions, MAPlayer::StartPowerupTimer), G07 (MADamageMsg, MechArmor,
MAMover's defense type and slot 43), G30 (ChatterBox), E03/E04 (the
renderer's texture load, the texture's references), E06 (the render
helper), E07/E08 (the scene nodes, the ray query), E15 (the library and the
traversals), E16 (MoePhysicsBody, MoeImpactInfo). Pending
(`G21Pending.h`): G05 (MAMech +0x1e4, +0x4b0, +0x8a4/+0x8a5, +0x9a8), G08
(the loadout's 0x000c6320, 0x000c58f0, 0x000c5030, 0x000c62e0), G09
(BlastDamage::Fire 0x0018ef00; the record is a stand-in), G17 (the terrain
entity 0x387d34), G23 (MAModSubObjectShield's 0x00145de0 and +0xfc/+0x100).

Changes outside the unit's directories made by this landing: the stubs to
G21's functions in G04 (MACorporal's PreDamage, OnDestroyedMessage,
SpawnEffect, SwapToDestroyed, SpawnPowerups), G07 (MechArmor's damage
sources, MAMover's rubble and shield), G02 (Game::PostUpdate's two
limiters), G01 (App::Shutdown) and G34 (MAComponentPowerupIcon) replaced by
the real calls; MACorporal::SpawnEffect's player-index copy fixed (G04's
record); World::netSendSpawnEffect and NetGameHook slot 8 given the five
arguments CD1Net::SendSpawnEffect (0x001ad520) takes (the World's wrapper
0x000c7310 is a tail jump); MAMover gained a setter of +0x1bc for the cloak.

Callers in units of the same wave, for their landing: G05's pickup check
(MA 0x000f2a90) calls `MAPowerUp::isUseful` (0x000cedf0) and `collect`
(0x000cf3b0); G09's 0x00129a50 calls `MAEffect::setDirectDamageTimer`,
`setKillTimer` and `attachTo`, and its BlastDamage replaces the stand-in
of `G21Types.h`; G23's shield modifier (0x00145de0, 0x00146100) reads and
writes `MAEffectShield::strength`/`setStrength` and `hitCost`; the
network units implement NetGameHook slot 8 with its five arguments and call
`MAPowerupDrop::spawnPowerups` (0x001b57c0) and `MAPowerUp::collect`
(0x001b5ac0).

## Tests

`tests/game/fx/test_effects.cpp` (no data): MAEffect's constructor, keys,
copy, activation's blast rule, the blast delay's countdown frame by frame
(0x001312f0), the kill and direct-damage timers (0x00130b40, 0x00130860),
the removal at the kill time, OnRemove; the cluster's keys ("InitalDelay")
and its schedule (0x00123cf0: the initial delay, one spawn per spacing
time, the self-deletion) and geometry (0x00123cf0: three effects 4 apart at
-6, -2, +2 along the right vector, the stored floats, the heading range,
no pitch, roll or attachment); the shield's constructor, activation, recharge
and cap (0x001304a0), its copy into the source (0x001302a0) and the walk
callback; the rubble's damage window (0x0012fe10); the wreck's life,
collision window, registration, fade and deletion (0x0017aee0, 0x0017b0f0,
0x0017b300) and the wreck limiter's queue with stale UIDs (0x0017b1c0); an
effect sender's direct damage through MACorporal::PreDamage.

`tests/game/pickups/test_pickups.cpp` (no data): MAPowerUp's constructor,
keys (the old primary/secondary/tactical keys and the classes), save and
copy; ApplyArmor on an entity (clamp, a negative armour fills); IsUseful;
Collect once; the network expiry and the fade (0x000cf4e0); the active
limiter's queue (0x000cf780) including a queue of stale UIDs only; the HUD
icon table's references (0x000cfd10, 0x000cf000, 0x000cf630); the drop's
constructor, keys, parents and copy; the network branch of SpawnPowerups
(host and client); the crate generator's constructor, keys, its drops in
turn and its activation.

`tests/game/fx/test_retail_effects.cpp` (retail): loads GlobalEntities.wdf,
Mission01.wdf and Multiplay\DES_Colosseum.wdf as the game does; every record
of the eight classes is its own class with its record's values (the
constructor's where a key is missing); every effect template a corporal or
cluster names instantiates as an MAEffect, every wreck template of a
non-building as an MACorporalDestroyed, every drop's template as an
MAPowerUp.

## Summary

106 rows: verified 96, fixed 0, deviation 9 (the eight Create rows and the
HUD icons' release loop), inferred 1 (the wreck's fading flag at
construction), open 0, openma 0 (many rows cover
several functions; the 145 functions of the unit's list are all cited, the
three ported elsewhere included); not ported 1 (0x001891b0, G11's).
