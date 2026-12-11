# Parity record: G37 (GoGui components D: the HUD instruments)

## Scope

Unit G37 of the port plan: the HUD's instruments, nine MechAssault GoGui
component classes: the radar, the compass and the directicator that points
at the current objective, the statistic text (ammunition, lives) with its
flashing, the targeting mode indicator, and four classes no retail form
holds (the obsolete weapon ammunition text, the objective arrow, the 'Mech
damage paper doll and the linking demonstration, whose link search the
directicator and the cycle selection components of unit G35 share).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/gui/MAComponentWep.h/.cpp` | 78 / 96 | P | 0x000b3f80-0x000b3fc6, 0x000b4050-0x000b4279, 0x000b42d0-0x000b4377, 0x000b4410-0x000b44c3, vtable 0x2f6e60 |
| `src/game/gui/MAComponentTargetingModeIndicator.h/.cpp` | 103 / 137 | P | 0x000b44d0-0x000b4566, 0x000b4700-0x000b4a9e, 0x000b5010-0x000b567b, vtable 0x2f72d0 |
| `src/game/gui/MAComponentStatText.h/.cpp` | 140 / 229 | P | 0x000b5680-0x000b56c6, 0x000b5900-0x000b6037, 0x000b62e0-0x000b67e0, 0x000b6ac0-0x000b707e, vtable 0x2f7380 |
| `src/game/gui/MAComponentCompass.h/.cpp` | 122 / 170 | P | 0x000bdfa0-0x000bdff6, 0x000be130-0x000be64a, 0x000beb00-0x000befd3, vtable 0x2f89f0 |
| `src/game/gui/MAComponentDirecticator.h/.cpp` | 117 / 234 | P | 0x000bce30-0x000bd4ca, 0x000bd780-0x000bdab7, 0x000bdc00-0x000bdf92, vtable 0x2f8500 |
| `src/game/gui/MAComponentRadar.h/.cpp` | 211 / 487 | P | 0x000befe0-0x000bf006, 0x000bf4d0-0x000c0355, 0x000c0970-0x000c0b83, 0x000c11e0-0x000c2476, vtable 0x2f9480 |
| `src/game/gui/MAComponentHUDArrow.h/.cpp` | 74 / 86 | P | 0x000c2480-0x000c24d6, 0x000c2560-0x000c277e, 0x000c2940-0x000c2b5f, vtable 0x2f95c0 |
| `src/game/gui/MAComponentDamage.h/.cpp` | 104 / 210 | P | 0x000c2b60-0x000c2c26, 0x000c2c90-0x000c304a, 0x000c30a0-0x000c3293, the table 0x0034bc28, vtable 0x2f9728 |
| `src/game/gui/MAComponentLink.h/.cpp` | 86 / 108 | P | 0x000c32a0-0x000c35d0, 0x000c36c0-0x000c3874, the global 0x00384950, vtable 0x2f97c8 |
| `src/game/gui/RegisterG37.cpp`, `G37.regunit` | 41 / 1 | P | 0x00234fa0-0x00234ff3, 0x002350c0-0x00235113, 0x00235140-0x00235193 |
| `src/game/gui/G37Pending.h/.cpp` | | O | removed: its last stub, CD1Net's game type, reads G40's `CD1Net` |
| `src/game/gui/MAComponentDebugText.h` (G34's) | | P | the text's fields protected for its subclasses; decideTypingDone callable by them |
| `src/game/gui/G34Pending.h/.cpp` (G34's) | | O | the nine stand-in factories of this unit's classes removed |
| `tests/game/gui/test_gui_hud_instruments.cpp` | 425 | O | unit tests |
| `tests/game/gui/test_retail_hud.cpp` | 197 | O | every retail `.ggf` component of these classes and the HUD form, gated on `OPENMA_GAME_DATA` |

Classes (RuntimeClass): `MAComponentWep` (0x2f6e60, 24 slots, 0x120 bytes,
parent MAComponentDebugText), `MAComponentTargetingModeIndicator` (0x2f72d0,
22, 0xd0), `MAComponentStatText` (0x2f7380, 24, 0x160, parent
MAComponentDebugText), `MAComponentCompass` (0x2f89f0, 23, 0xc8),
`MAComponentDirecticator` (0x2f8500, 23, 0xfc, parent MAComponentCompass),
`MAComponentRadar` (0x2f9480, 22, 0x19c), `MAComponentHUDArrow` (0x2f95c0,
22, 0xac), `MAComponentDamage` (0x2f9728, 22, 0xb8), `MAComponentLink`
(0x2f97c8, 22, 0x9c). Slot 22 of the compass family is HeadingAngle (a new
virtual); slots 22 and 23 of the texts are MAComponentDebugText's. The
secondary interfaces (+0xc the editor's attributes, +0x10 destructor only)
are not ported (PLAN 4.6), nor their thunks (two per class, under "Not
ported").

How it was read: every function with REA's pseudocode (batch_decompile and
procedure_pseudo_code); the assembly of every function that stores or
compares floats or whose arguments the pseudocode lost: 0x000b4110 (the
loadout call's this and argument), 0x000b5a10 (the flashing: the frame
time's float store, the unrounded timer, the clamps' polarity, the stage
skip), 0x000b5d30 (the fraction), 0x000bcee0, 0x000bd010, 0x000bd1e0 and
0x000bd3d0 (the directicator: the range clamp, the pulse, the target
search's stack layout, the direction and its Euler angles), 0x000be1c0 and
0x000be3c0 (the compass's texture coordinates and angle), 0x000bf6a0 and
0x000bfee0 (the radar's placement and drawing, the review list), 0x000c1c50,
0x000c1d90 and 0x000c20c0 (the projection, the classification and the
objective blips), 0x000c2560, 0x000c2e60 and 0x000c2ef0 (the arrow's
initialisation, the paper doll's draw and its damage colour). The vtables
0x2f6e60, 0x2f7380, 0x2f72d0, 0x2f89f0, 0x2f8500, 0x2f9480, 0x2f95c0,
0x2f9728, 0x2f97c8 (which slots each class overrides; slot 7 of the texts
is 0x000a6d00 and of the link 0x0006af60, both read for what they are); the
constants 0x0052b09c ("%d"), 0x002f7534 ("x%d"), 0x002f6f14 ("0"),
0x002f89d8 (-pi/2), 0x002ea128 (pi/180), 0x002ebc70 (pi/2), 0x002eba00
(2 pi), 0x002eba48 (pi), 0x002f94d8 (pi/8), 0x002e98bc (2^32), 0x002e9e64
(0.5), 0x002e8dc0 / 0x002e8dc4 (1, -1), 0x0034c550 (0.25), the jump table
0x000b5c50 and the paper doll's table 0x0034bc28 with its strings as bytes.
The helpers 0x00200d50-0x00200d70 (the debug text buffer), 0x000c5c90
(the loadout's ammunition), 0x00030110 (Vec3::FastLength) and 0x0006af60
were read for what they do; the callers of 0x000c32f0 / 0x000c3380 /
0x000c3570 (xrefs) for whom the link search serves.

Frame rate (PLAN 4.11): Update (slot 14) runs in game frames and Render
(slot 13) in drawn frames. Four Renders change state a game frame reads,
and OpenMA moves that part to the end of the update, for a component the
form draws (`MAComponent::isDrawnByForm`), as the original's Render would
in the same frame (the HUD's update and draw are adjacent in the frame):
the targeting mode indicator's read of the HUD's mode (which the next
Update's sprite update uses), the paper doll's refresh of the 'Mech and
its chassis id (which Initialize reads), and the compass family's slot 22
(the vehicle, and for the directicator the target's distance, which its
Update's pulse reads, and whether to draw). The texts that set their words
in Update (Wep, StatText) run the text's typing decision
(`decideTypingDone`) again after setting them, where the original's Render
would decide. The radar collects its blips in Update on game time and
draws them at that state; its Render's refresh of the vehicle (+0x180) is
kept local because every game-frame reader refreshes it first. Nothing is
blended: the HUD shows the last game frame's state.

x87 review (units.json): 0x000bf6a0 (the blip placement: x' stored as a
float, y' unrounded, both minus the half size plus the centre into
`_ftol`; FSINCOS of -angle) and 0x000bfee0 (Render: the centre and the half
side as floats from FILD, the sweep angle as a float from the unsigned
elapsed time, the cone's sines and cosines, the heading as a float with the
twist and pi added unrounded, the fade `128 - elapsed * 128 / refresh`
into `_ftol`, its low byte) were checked store by store. Their sines and
cosines go through `math::sinCos` (FSINCOS): ulp-level until hardware
reference data exists.

## Functions

### MAComponentWep

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentWep::MAComponentWep`, `create`, `~` | `0x000b4050 ctor`, `0x000b41d0 Create` (0x120, the ctor inlined), `0x000b3f90 dtor`, `0x000b4090` (deleting) | verified | DebugText's; player 0, no vehicle, +0xdc (text from id) 0; DBNode flags \|= 0x11 |
| `runtimeClass`, `staticClassId`, `typeDescription`, `helpText` | `0x000b3f80` (0x34bae8, id 0x003845bc), `0x000b3fb0`, `0x000b3fc0` | verified | "HUD: Weapon Ammo Count", "OBSOLETE!  Do not use this component." |
| `loadProperties`, `saveProperties` | `0x000b4410`, `0x000b42d0` | verified | "PlayerID" uint32, then the text's |
| `initialize` | `0x000b4260` | verified | the text's; false: false; the vehicle refreshed |
| `update` | `0x000b4110` (assembly) | verified | text's update; refresh; no vehicle or no loadout (+0xbc): SetTextA("0"); else "%d" of MA 0x000c5c90(loadout, +0x104) through the debug text buffer (MA 0x00200d70); the text's answer |
| (same) | | deviation | the typing decision runs again after the text is set (frame rate, above); a vehicle that is not a corporal (a stand-in) reads as without loadout |
| `refreshVehicle` | `0x000b40b0` (named MAComponentWep::Helper_b40b0) | verified | none; in a game the local player's vehicle when IsKindOf(MAMech) |
| (slot 7) | `0x000a6d00` (filed as MAComponentCycleSelectionText::Release) | verified | the same body as MAComponentDebugText::Release (sound stopped, writer freed, GoGuiComponent's): inherited |

### MAComponentTargetingModeIndicator

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentTargetingModeIndicator::MAComponentTargetingModeIndicator`, `create`, `~` | `0x000b48d0 ctor`, `0x000b4a20 Create` (0xd0), `0x000b49b0 dtor`, `0x000b4a80` | verified | player 0, not additive, no sprites, colours 80 80 80 ff, alphas 0x80, mode 0; flags \|= 0x11 |
| `runtimeClass`, `staticClassId`, `typeDescription`, `helpText` | `0x000b44d0` (0x34bb00, id 0x003845c4), `0x000b4550`, `0x000b4560` | verified | |
| `loadProperties`, `saveProperties` | `0x000b5010`, `0x000b5380` | verified | "PlayerID" uint32, "AdditiveBlend" int32, per mode "SpriteFile%d" string, "DiffuseColor%d" colour, "SpriteAlpha%d" int32 (two modes) |
| `initialize` | `0x000b4700`, `0x000b470e` (its tail, seeded as a function) | verified | base; MovieManager::Get(0); each non-empty file's descriptor, false on a failure |
| `release` | `0x000b44e0` | verified | each sprite slot 2 then deleting destructor; GoGuiComponent's |
| `render` | `0x000b4760` | verified | outline 00 ff ff ff in edit mode; the mode's sprite: SetRect, SetColor (colour, alpha's low byte), blending 3/2, Draw |
| (same) | | deviation | a mode past the two sprites draws nothing (the original indexes past them; the HUD's byte is 0 or 1) |
| `update` | `0x000b4520` | verified | base (MA 0x00011690); the mode's sprite slot 20 |
| `readMode` | the mode read of `0x000b4760` | deviation | frame-rate split: in a game, the local player's HUD (+0xf4) mode (+0xe4) at the end of update for a drawn component |

### MAComponentStatText

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentStatText::MAComponentStatText`, `create`, `~` | `0x000b5900 ctor`, `0x000b5ec0 Create` (0x160), `0x000b5690 dtor`, `0x000b59f0` | verified | stat 0, not from id, no flashing, limits 0 and 1 unused, stage times 0.5, 0.25, 0, 0.25, alphas 1 / 0.4 (0x3ecccccd), timer 0, alpha 1, flashing colour 00 00 60 80, saved colour 0, test value 1; flags \|= 0x11 |
| `runtimeClass`, `staticClassId`, `typeDescription`, `helpText` | `0x000b5680` (0x34bb18, id 0x003845cc), `0x000b56b0`, `0x000b56c0` | verified | |
| `loadProperties`, `saveProperties` | `0x000b6ac0`, `0x000b62e0` | verified | PlayerID uint32, StatType int32, FlashComponent int32, FlashingFontColor colour, UseUpperLimit int32, FlashRangeUpperLimit float, UseLowerLimit, FlashRangeLowerLimit, MaxOpaqueAlpha, MinOpaqueAlpha, TimeAtFlashStage0-3; then the text's |
| `initialize` | `0x000b5f20` | verified | the text's (its answer); refresh (no class test); the normal state's colour (+0xe2..+0xe5) saved |
| `update` | `0x000b5fc0` | verified | value -1 (0xbf800000); stat 0 ammunition, 1 lives (answer ANDed), else "Invalid Value"; the form's +0x3c: the test value; the flashing |
| (same) | | deviation | the typing decision runs again after the text is set (frame rate) |
| `updateAmmo` | `0x000b5d30` (named Helper_b5d30; assembly) | verified | refresh; empty text without vehicle, loadout or maximum (MA 0x000c5d30); else fraction float(float(cur) / max) (FILD, FSTP, FDIVR) and "%d" of the current (both branches on the fraction set the same text); true |
| `updateLives` | `0x000b5c60` (named Helper_b5c60) | verified | "x%d" (0x002f7534) of the lives (+0xd0), fraction float(lives), true; else "", false |
| `updateFlash` | `0x000b5a10` (named Helper_b5a10; assembly) | verified | inside when (lower unused or value >= lower) and (upper unused or value <= upper), ordered; outside: stage 0, saved colour, alpha max; inside: flashing colour, dt = float(frame time), timer = float(frame time + timer) with the sum kept unrounded; stages 0 max, 1 alpha - (max - min) / t1 * dt, 2 min, 3 + (max - min) / t3 * dt; alpha clamped (`test ah, 0x41`); past the stage's time (unrounded sum, strictly) the next stage, stages of 0 s skipped (at most 4), timer 0 |
| `refreshVehicle` | the reads of `0x000b5f20` and `0x000b5d30` | verified | |

### MAComponentCompass

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentCompass::MAComponentCompass`, `create`, `~` | `0x000be530 ctor`, `0x000be5f0 Create` (0xc8), `0x000be480 dtor`, `0x000be510` | verified | path "" (0x002e8393), source rect 0, colour 80 80 80 ff, alpha 0x80, +0xc4 drawn 1; flags \|= 0x11 |
| `runtimeClass`, `staticClassId`, `typeDescription`, `helpText` | `0x000bdfa0` (0x34bbc4, id 0x00384920), `0x000bdfe0`, `0x000bdff0` | verified | |
| `loadProperties`, `saveProperties` | `0x000beb00`, `0x000bedb0` | verified | PlayerID uint32, TextureName string (a material path), SourceRect rect, TextureColor colour, TextureAlpha int32 |
| `initialize` | `0x000be130` | verified | base; refresh (no class test); with a path the renderer's slot 14 (findMaterial) answer |
| (same) | | deviation | no renderer: false (the original calls through it) |
| `release` | `0x000bdfb0` (shared with the directicator) | verified | vehicle forgotten, material slot 14, GoGuiComponent's |
| `render` | `0x000be1c0` (shared; assembly) | verified | material; drawn byte or the form's +0x3c; texture 0 (slot 11; false without); size (slot 3); the image's clamp; linear (slot 4): texels, else each FILD / FILD rounded to float; colour with alpha's low byte; texture slot 10; DrawRotatedQuad (MA 0x00047dc0) by the angle |
| (same) | | deviation | the angle is the one update computed (frame rate) |
| `update` | `0x0008b690` (shared) | verified | GoGuiComponent's |
| `headingAngle` | `0x000be3c0` (named MAComponentCompass::Slot22; assembly) | verified | refresh; none: -pi/2 (0xbfc90fdb); a = float(-pi/2 - heading (body +0x74) * 0x3c8efa35); MAMech with legs (+0x4b0): a - twist (MA 0x000f09f0) * k unrounded |
| (same) | | deviation | a vehicle without a body or not a corporal reads heading 0 (the original reads through) |
| `prepareDraw` | the slot 22 call of `0x000be1c0` | deviation | frame-rate split: with a material, the angle rounded to float at the end of update for a drawn component |

### MAComponentDirecticator

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentDirecticator::MAComponentDirecticator`, `create`, `~` | `0x000bce40 ctor`, `0x000bcf90 Create` (0xfc), `0x000bcec0 dtor`, `0x000bcff0` | verified | link 0, timer 0, direction 0, previous 1, target 1e38 (0x7e967699), range 1, alpha 0..1, holds 0..1, ramp 0.25, factor 1 |
| `runtimeClass`, `staticClassId`, `typeDescription`, `helpText` | `0x000bce30` (0x34bbac, id 0x00384918), `0x000bcf50`, `0x000bcf60` | verified | |
| `loadProperties`, `saveProperties` | `0x000bdc00`, `0x000bd780` | verified | LinkedID uint32 and six floats, then the compass's |
| `initialize` | `0x000bcee0` (assembly) | verified | compass's; filter MAComponentRadar (0x00384928), FindLinked(form, +0xc8); with one, its RadarDist, 1.0 when 1.0 is greater (NaN kept) |
| `update` | `0x000bd010` (assembly) | verified | as the header says; the hold's upper clamp is MaxDistanceFactor (+0xf8), as the original; NaN direction holds for the alpha and ramps for the end test, as the original's two compares |
| (same) | | deviation | then the frame-rate split (prepareDraw) |
| `headingAngle` | `0x000bd3d0` (named Slot22; assembly) | verified | drawn 1; a = float(compass + pi/2); the vehicle's node (+0xa8): target, direction (float differences), Transform::SetPosDir twin 0x001f56e0 with up (0, 1, 0), GetEuler's yaw + a; else drawn 0 and a |
| `findObjectiveTarget` | `0x000bd1e0` (named Helper_bd1e0; assembly) | verified | the current objective's (0x00387ec8 records 0x00388690) objects through the vehicle's library (+0x68): corporal, not the vehicle (UID +0x28), with a node; squared distance of the float differences (MA 0x00053e50, unrounded) strictly less than the best kept as a float; distance FastLength3 (MA 0x00030110) into +0xdc; none: drawn 0; the origin without a target |
| (same) | | deviation | a current objective past the ten records (AdvanceCurrent can leave 10) has no target (the original reads past them); no library: no entity |

### MAComponentRadar

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentRadar::MAComponentRadar`, `create`, `~` | `0x000bf950 ctor`, `0x000bfe60 Create` (0x19c), `0x000bfb30 dtor`, `0x000bfec0` | verified | the styles' colours as the header lists, size 5, sprite size on; player 0, range 30 (0x41f00000), refresh 5000, view aligned, no animation, 0x80 blips reserved, objective byte 1, last refresh 0; flags \|= 0x11 |
| `runtimeClass`, `staticClassId`, `typeDescription`, `helpText` | `0x000befe0` (0x34bbdc, id 0x00384928), `0x000beff0`, `0x000bf000` | verified | |
| `loadProperties`, `saveProperties` | `0x000c11e0`, `0x000c1750` | verified | PlayerID uint32, RadarDist float, RadarRefresh uint32, RadarViewAligned / ShowAnimation int32; per category BlipColor colour, BlipSize int32, BlipSprite string, BlipUseSize int32 |
| `initialize` | `0x000bf510` | verified | base; refresh; descriptors (failures ignored); last refresh = game ms |
| `release` | `0x000bf5a0` | verified | |
| `update` | `0x000c2410` | verified | refresh < now - last (unsigned): last = now, RefreshBlips, +0x194 = CollectObjectiveBlips; sprites slot 20 |
| `refreshBlips` | `0x000c2350 RefreshBlips`, `0x000c2300` (the erase) | verified | the static 0x00384930 cleared; SDS slot 5 around MACorporal::GetPosition with RadarDist; owners (+0x150) classified |
| `collectObjectiveBlips` | `0x000c20c0` (assembly) | verified | the objective index read once; float differences of the nodes' world positions; R*R (unrounded) greater than the squared length |
| (same) | | deviation | an objective index past the records: none |
| `classifyObject` | `0x000c1d90 ClassifyObject` (assembly) | verified | MAEntity and MACorporal; position; nation +0x90; not the radar's vehicle; MAMover; hidden when cloaked (+0x188 bit 3, DefenseType 2, cloak alpha <= 0.25 ordered); a network player's 'Mech (GameOptions +0x84, MAMech, parent IsExactly MAPlayer): type 0x16 none, category 4 with style 4, or style 0 (still category 4) for a team mate outside free-for-all; friendly (nation 6, 0 or the vehicle's): flyer 6, 'Mech (type not 0x15; 0x16 none) 0, armed (+0xb8) non-person 2; enemy only with an alerted brain (slot 42, +0x84): flyer 5, 'Mech (not 0x15) 4, armed non-person 3 |
| `projectBlip` | `0x000c1c50 ProjectBlip` (assembly) | verified | the header's formula; the x difference recomputed unrounded, the z difference the float stored; R*R <= d2 (unrounded) outside |
| `placeBlip` | `0x000bf6a0` (named Helper_bf6a0; assembly; x87 review) | verified | x87: half sizes FILD * 0.5 stored as floats; x' float, y' unrounded; `_ftol` of (x' - half) + centre |
| (same) | | inferred | FSINCOS results: ulp-level until hardware reference data |
| `render` | `0x000bfee0 Render` (assembly; x87 review) | verified | animation (ShowAnimation or edit handles): circle ff x4 radius ftol(half side), sweep line float(elapsed * 2pi / refresh) from the top clockwise, cone 00 ff ff ff at base -/+ pi/8 (base 0 when view aligned, else the heading); heading float(body heading * k), + twist * k + pi for an MAMech with legs, + pi for type 0x16; blips coloured with the fade's low byte, sprites SetRect / SetColor / Draw (no blending), else DrawRect |
| (same) | | deviation | the vehicle read stays local (frame rate); a vehicle without a body reads heading 0 |
| `refreshVehicle` | `0x000bf4d0` (named Helper_bf4d0) | verified | no class test |
| `BlipStyle` copy, `std::vector<Blip>` | `0x000bfc10` (named BlipList::Reset: the style's assignment), `0x000c1c10` (push_back), `0x000c0970` (its reallocation), `0x000c0aa4` (its unwind), `0x000c0ad0` (element copy), `0x000bfc70` (element construction), `0x000bf5f0`, `0x000bf630` (deallocation), `0x000bf7d0`, `0x000bf8e0` (destruction), `0x000bf680`, `0x000bf690` (the style's string construction and destruction) | verified | STLport's vector and string instantiations for the 0x2c-byte blips and 0x20-byte styles: replaced by `std::vector`, `std::string` and the structs' copy (the copy order of the fields is the same) |

### MAComponentHUDArrow

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentHUDArrow::MAComponentHUDArrow`, `create`, `~` | `0x000c25f0 ctor`, `0x000c2700 Create` (0xac), `0x000c2690 dtor`, `0x000c2760` | verified | flags \|= 0x10 only |
| `runtimeClass`, `staticClassId`, `typeDescription` | `0x000c2480` (0x34bbf4, id 0x0038493c), `0x000c24d0` | verified | slot 15 is GoGuiComponent's |
| `loadProperties`, `saveProperties` | `0x000c2940`, `0x000c2a70` | verified | PlayerID uint32, ArrowModel string |
| `initialize` | `0x000c2560` (assembly) | verified | base; the vehicle kept when IsKindOf(MAMech); with a model the World's ResourceCache (+0x58) InstantiateNode (MA 0x000fc7e0); none: false |
| (same) | | deviation | a player without a vehicle keeps none (the original tests the class through the null pointer); no resource cache: no node |
| `release` | `0x000c2490` | verified | node slot 4 (DestroyTree), the 'Mech forgotten, GoGuiComponent's |
| `render` | `0x000c24c0` (shared with MAComponentSound) | verified | MAComponent's answer |

### MAComponentDamage

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentDamage::MAComponentDamage`, `create`, `~` | `0x000c2cb0 ctor`, `0x000c2ff0 Create` (0xb8), `0x000c2b70 dtor`, `0x000c2d00` | verified | chassis 12; flags \|= 0x10 only |
| `runtimeClass`, `staticClassId`, `typeDescription` | `0x000c2b60` (0x34bc10, id 0x00384944), `0x000c2c20` | verified | slot 15 is GoGuiComponent's |
| `loadProperties`, `saveProperties` | `0x000c31e0`, `0x000c30a0` | verified | PlayerID uint32 |
| `initialize` | `0x000c2d90` and the table `0x0034bc28` | verified | base; refresh; the chassis's entry (10 Catapult: all, torso, legs; 12 Madcat: also the arms) "%s\\%s" through findTexture (slot 16), none on failure |
| `release` | `0x000c2b90` | verified | |
| `render` | `0x000c2ef0` (assembly) | verified | body 30 30 30 ff; armour (+0x1e4); parts 1-5 with a texture and a location, current != maximum: 00 00 v ff, v = low byte of IDIV((-cur) << 8, max) |
| (same) | | deviation | the refresh moved to update (frame rate); a maximum of 0 draws nothing (a divide error in the original) |
| `update` | `0x0008b690` (shared) | verified | plus the refresh for a drawn component (deviation above) |
| `partLocation` | `0x000c2bd0` (named Helper_c2bd0) | verified | |
| `refreshMech` | `0x000c2d20` (named Helper_c2d20) | verified | MAMech: the 'Mech and +0x4bc |
| `drawPart` | `0x000c2e60` (named Helper_c2e60; assembly) | verified | getSize; source (0, 0, w, h); DrawTexture blending 1 |

### MAComponentLink

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentLink::MAComponentLink`, `create`, `~` | `0x000c3320 ctor`, `0x000c34b0 Create` (0x9c, the ctor inlined), `0x000c32b0 dtor`, `0x000c3360` | verified | |
| `runtimeClass`, `staticClassId`, `typeDescription`, `helpText` | `0x000c32a0` (0x34bc88, id 0x0038494c), `0x000c32d0`, `0x000c32e0` | verified | slot 7 is 0x0006af60 (GoGuiComponent::Release's copy): inherited |
| `loadProperties`, `saveProperties` | `0x000c37c0`, `0x000c36c0` | verified | LinkedID uint32 |
| `initialize` | `0x000c3540` | verified | |
| `render` | `0x000c33e0` | verified | edit handles: ff ff ff 80; linked pressed: 00 ff ff ff; focused: 00 00 ff ff |
| `setLinkClassFilter`, `linkClassFilter` | `0x000c32f0` (named Helper_c32f0), the global 0x00384950 | verified | |
| `findLinked` | `0x000c3380` (named Helper_c3380) | verified | the form's node list (+0x30, next +0x40): not GoGuiRootComponent (0x003685c4), the filter's class, tab id +0x68 |
| (same) | | deviation | a node that is not a component is skipped (a form holds only components) |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG37` | `0x00234fa0`, `0x00234fc0`, `0x00234fe0`, `0x002350c0`, `0x002350e0`, `0x00235100`, `0x00235140`, `0x00235160`, `0x00235180` (StaticInit_Register_*) | verified | the factories; G34's stand-ins for these classes removed |

## Not ported

| MA | Why |
| --- | --- |
| `0x000b4030`, `0x000b4040`, `0x000b4990`, `0x000b49a0`, `0x000b58e0`, `0x000b58f0`, `0x000bcf70`, `0x000bcf80`, `0x000be4f0`, `0x000be500`, `0x000bfb10`, `0x000bfb20`, `0x000c2670`, `0x000c2680`, `0x000c2c90`, `0x000c2ca0`, `0x000c3300`, `0x000c3310` | the secondary interfaces' slot 0 (the editor's +0xc and the destructor-only +0x10): thunks to the deleting destructor; the interfaces are omitted (PLAN 4.6) |
| `0x000c3570` (named MAComponentLink::Helper_c3570) | the editor's enumeration callback of linkable components (each other component of the filter's class, its description or type name and tab id to the attribute list); called only from the DeclareAttributes functions of the linking classes (0x000a6fac ... 0x000c364b), editor only |

## Names corrected (for `local/re/names/_merged.tsv`)

| MA | Was | Is |
| --- | --- | --- |
| `0x000b40b0` | maybe_MAComponentWep::Helper_b40b0 | MAComponentWep::RefreshVehicle |
| `0x000b470e` | maybe_MAComponentTargetingModeIndicator::Helper_b470e | (the tail of MAComponentTargetingModeIndicator::Initialize, not a function) |
| `0x000b5a10` | maybe_MAComponentStatText::Helper_b5a10 | MAComponentStatText::UpdateFlash |
| `0x000b5c60` | maybe_MAComponentStatText::Helper_b5c60 | MAComponentStatText::UpdateLives |
| `0x000b5d30` | maybe_MAComponentStatText::Helper_b5d30 | MAComponentStatText::UpdateAmmo |
| `0x000bd1e0` | maybe_MAComponentDirecticator::Helper_bd1e0 | MAComponentDirecticator::FindObjectiveTarget |
| `0x000bd3d0` | maybe_MAComponentDirecticator::Slot22 | MAComponentDirecticator::HeadingAngle |
| `0x000be3c0` | maybe_MAComponentCompass::Slot22 | MAComponentCompass::HeadingAngle |
| `0x000bf4d0` | maybe_MAComponentRadar::Helper_bf4d0 | MAComponentRadar::RefreshVehicle |
| `0x000bf6a0` | maybe_MAComponentRadar::Helper_bf6a0 | MAComponentRadar::PlaceBlip |
| `0x000bfc10` | maybe_MAComponentRadar::BlipList::Reset | MAComponentRadar::BlipStyle::operator= |
| `0x000c1c10` | maybe_MAComponentRadar::AddBlip | MAComponentRadar::BlipVector::push_back |
| `0x000c2300` | maybe_MAComponentRadar::Helper_c2300 | MAComponentRadar::BlipVector::erase |
| `0x000c0970` | maybe_MAComponentRadar::Helper_c0970 | MAComponentRadar::BlipVector::_M_insert_overflow |
| `0x000c0ad0` | maybe_MAComponentRadar::Helper_c0ad0 | MAComponentRadar::BlipVector copy (std::copy) |
| `0x000c2bd0` | maybe_MAComponentDamage::Helper_c2bd0 | MAComponentDamage::PartLocation |
| `0x000c2d20` | maybe_MAComponentDamage::Helper_c2d20 | MAComponentDamage::RefreshMech |
| `0x000c2e60` | maybe_MAComponentDamage::Helper_c2e60 | MAComponentDamage::DrawPart |
| `0x000c32f0` | maybe_MAComponentLink::Helper_c32f0 | MAComponentLink::SetLinkClassFilter |
| `0x000c3380` | maybe_MAComponentLink::Helper_c3380 | MAComponentLink::FindLinked |
| `0x000c3570` | maybe_MAComponentLink::Helper_c3570 | MAComponentLink::EnumLinkableCB (editor) |

## Pending calls (unit G37Pending)

None left: CD1Net's game type (+0x350) is read from G40's `CD1Net` since
its object was ported. The stubs into G05 (MAMech +0x1e4
the armour, +0x4b0 the torso node, +0x4bc the type, MA 0x000f09f0
GetTorsoTwist), G08 (the loadout's ammunition MA 0x000c5c90 and
0x000c5d30), G14 (the HUD's targeting mode +0xe4) and G11 (the brain's
alert +0x84) were replaced by the real calls at the wave-4 merge. The players, GameOptions, the
mission state and objectives, the movers' cloak, the corporals' nodes,
positions and bodies, the resource cache, the spatial database, the 2D
layer, the movies and the materials are called directly. The unit that
ports a target replaces the stubs (search "MA_PENDING(0x<address>").

Unit G35 (the cycle selection components) calls the link search
(MA 0x000c32f0, 0x000c3380): it is here, public, as
`MAComponentLink::setLinkClassFilter` and `MAComponentLink::findLinked`.

## Missing

| MA | What porting it needs |
| --- | --- |
| (none) | |

## Review

An independent review re-read these functions with REA (assembly for every
float store, compare and conversion) against the port and found no
difference: 0x000bf6a0 and 0x000bfee0 (the x87 review list, including
Math::SinCos 0x001f5a80's output order: sine to the first pointer, cosine
to the second), 0x000c1c50, 0x000c1d90, 0x000c20c0, 0x000c2350,
0x000c2410, 0x000bf510, 0x000bf5a0, 0x000bf950 (the ctor's colours and
defaults), 0x000be130, 0x000be1c0, 0x000be3c0, 0x000be530, 0x000bcee0,
0x000bce40, 0x000bd010, 0x000bd1e0, 0x000bd3d0, 0x000b5900, 0x000b5a10
(with its jump table 0x000b5c50), 0x000b5c60, 0x000b5d30, 0x000b5fc0,
0x000b4110, 0x000b4520, 0x000b4760, 0x000b48d0, 0x000c2560, 0x000c2940,
0x000c2bd0 (with its jump table 0x000c2c0c), 0x000c2cb0, 0x000c2d90,
0x000c2ef0, 0x000c3380, 0x000c33e0, 0x000c3540. The constants 0x002e8dc0,
0x002e98bc, 0x002ea128, 0x002f94d8, the strings 0x002f6f14 and 0x002f7534,
the paper doll's table 0x0034bc28 with its strings and the attribute key
strings were read again as bytes. Coverage (every address of
`local/re/port/units/G37.tsv` cited in `src/` and listed here): 164 of 164.

## Summary

Rows: 92. Verified 76, fixed 0, deviation 15, inferred 1, open 0, openma 0. Missing: 0.
