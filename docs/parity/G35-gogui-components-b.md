# Parity record: G35 (GoGui components B: the menu widgets)

## Scope

Unit G35 of the port plan: the barrel (MAComponentCycle, the selector every
menu uses) with its 'Mech and mission variants, the components that follow
a barrel (the selected item's text, movie and sprite, the direction arrows,
the 'Mech profile sprite), the slider (user-set or stat-linked, with its
flash) and its arrow, the multi-column list the scoreboards use, and the
check box.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/gui/MAComponentCycle.h/.cpp` | 347 / 784 | P | 0x000b7e20-0x000b7ec6, 0x000b8340-0x000b8b05, 0x000b8b60-0x000ba03e, 0x000baf40-0x000bc77e, vtable 0x2f8240 |
| `src/game/gui/MAComponentCycleMechs.h/.cpp` | 117 / 234 | P | 0x000b75c0-0x000b7636, 0x000b7680-0x000b7e14 (CycleMechs and CycleMission), vtables 0x2f7700, 0x2f7828 |
| `src/game/gui/MAComponentCycleSelection.h/.cpp` | 226 / 333 | P | 0x000a6c90-0x000a6f11, 0x000a7030-0x000a70e5, 0x000a7140-0x000a7467, 0x000a7570-0x000a77e7, 0x000a7840-0x000a7bea, 0x000a7ca0-0x000a7d47, 0x000a7da0-0x000a7e53, vtables 0x2f50c8, 0x2f5218, 0x2f5388 |
| `src/game/gui/MAComponentCycleArrow.h/.cpp` | 143 / 173 | P | 0x000ad590-0x000ad878, 0x000ad950-0x000adbc0, 0x000b7080-0x000b7354, 0x000b7450-0x000b75b4, vtables 0x2f60b0, 0x2f7590 |
| `src/game/gui/MAComponentSlider.h/.cpp` | 220 / 432 | P | 0x000a7e60-0x000a8158, 0x000a82b0-0x000a83d1, 0x000a8460-0x000a8606, 0x000a8880-0x000a914d, 0x000a9400-0x000a992a, 0x000a9c10-0x000aa1dd, vtables 0x2f56e0, 0x2f54e8 |
| `src/game/gui/MAComponentList.h/.cpp` | 209 / 405 | P | 0x000aa1e0-0x000ac7cf, vtable 0x2f5db0 |
| `src/game/gui/MAComponentCheck.h/.cpp` | 102 / 144 | P | 0x000ac7d0-0x000ac8b6, 0x000ac9b0-0x000accde, 0x000ad040-0x000ad583, 0x000a8d40, vtable 0x2f5fc8 |
| `src/game/gui/RegisterG35.cpp`, `G35.regunit` | 47 / 1 | P | 0x00234d80-0x00234e73, 0x00235000-0x00235013, 0x00235040-0x00235093 |
| `src/game/gui/G35Pending.h/.cpp` | 77 / 64 | O | the pending stubs (PLAN 4.7) |
| `tests/game/gui/test_g35_components.cpp` | 732 | O | unit tests |
| `tests/game/gui/test_retail_g35.cpp` | 385 | O | the retail forms' components, the options and 'Mech selection screens, gated on `OPENMA_GAME_DATA` |

Original address ranges (units.json): 0xa6c90-0xa6f11, 0xa7030-0xa70e5,
0xa7140-0xa7467, 0xa7570-0xa77e7, 0xa7840-0xa7bea, 0xa7ca0-0xa7d47,
0xa7da0-0xa8158, 0xa82b0-0xa83d1, 0xa8460-0xa8606, 0xa8880-0xa914d,
0xa9400-0xa992a, 0xa9c10-0xaa246, 0xaa2b0-0xac8b6, 0xac9b0-0xaccde,
0xad040-0xad878, 0xad950-0xadbc0, 0xb7080-0xb7354, 0xb7450-0xb7636,
0xb7680-0xb7ec6, 0xb8340-0xb8b05, 0xb8b60-0xba03e, 0xbaf40-0xbc77e and the
static initialiser stubs; 286 functions (editor-layer functions excluded).

Classes (RuntimeClass; vtables 22 slots unless said): `MAComponentCycle`
(0x2f8240, 0x1d8 bytes), `MAComponentCycleMechs` (0x2f7700, 0x1d8),
`MAComponentCycleMission` (0x2f7828, 0x1d8), `MAComponentCycleSelectionText`
(0x2f50c8, 24 slots, 0x124), `MAComponentCycleSelectionMovie` (0x2f5218,
0xcc), `MAComponentCycleSelectionSprite` (0x2f5388, 0xe0),
`MAComponentCycleArrow` (0x2f60b0, 0xd8), `MAComponentMechSelectionProfile`
(0x2f7590, 0xdc), `MAComponentSlider` (0x2f56e0, 0x110),
`MAComponentSliderArrow` (0x2f54e8, 0xd8), `MAComponentList` (0x2f5db0,
0x14c), `MAComponentCheck` (0x2f5fc8, 26 slots, 0x140). The secondary
interfaces (+0xc, the editor's attributes; +0x10, destructor only) are not
ported (PLAN 4.6), nor their thunks (two per class, under "Not ported").

How it was read: every function of the unit decompiled fresh with REA
(`batch_decompile`, all 286 resolved; the export for reading); the assembly
of the functions that store, compare or convert floats or whose arguments
the pseudocode lost: 0x000a8b30 (the flash), 0x000a88a0, 0x000a8990,
0x000a8930, 0x000a8d60, 0x000a8ec0 (the slider), 0x000aa2d0, 0x000aa580
(the list), 0x000b8960, 0x000b89e0, 0x000b8ee0, 0x000b8a70, 0x000b9180,
0x000b9430, 0x000baf40 (the barrel), 0x000b7830, 0x000b7780 (the 'Mech
barrel), 0x000b70b0 (the profile), 0x000a7930, 0x000a7ed0 (the arrows),
0x000aca00 (the check box); the vtables 0x2f8240, 0x2f5db0, 0x2f5fc8,
0x2f56e0, 0x2f50c8 and the listener vtables 0x2f2438 / 0x2f2444
(MAMenuNetNewGame's); the jumps at 0x000aa2b0 / 0x000aa2c0; the constants
0x0034bb90 and 0x002eba2c (0.25f), 0x002eb7c0 (128.0f), 0x002eb7cc
(0.0078125f), 0x002e8dc0 (1.0f), 0x002e9e64 (0.5f), 0x002ecff0 (1.2f),
0x002f5c84 (0.01f), 0x002f8360 (L"Item %d") and 0x001a9fa0 (`xor al, al;
ret`) as bytes. The front end's and multiplayer screens' uses of the barrel
(the listener at +0x94: 0x000914b0, 0x00091060; the limits +0x198-+0x1a0:
0x00091830; the port +0x1bc: 0x000926f0, 0x000942a0) and of the list's row
words (0x000840e0, 0x00086dc0) were read for the meanings only.

Barrel layout. The barrel keeps its items in an STLport vector (+0x98) of
0x18-byte records: a wide string, an id (+0xc, what the screens read back
by `GetSelectedIndex`, which is really the id), a value (+0x10: the item
sprites' frame and the value the selection components add to their own)
and an active byte (+0x14: sprites 2 and 3 instead of 0 and 1). The
selected item is drawn in the viewport; a vertical barrel draws up to three
rows (`+0x1b4`: viewport height / item height, at most 3; the item height
`+0x1b0` is the font's line height, at least sprites 3 and 2's height plus
one; the gap `+0x1b8` spreads the rows), the selected one in the middle
when three fit, the next below and the previous above. Moving the
selection starts a scroll of one row (`+0x1c0`, pixels) that moves at
(height + gap) / ScrollTime pixels a second (the fraction kept in +0x1c8);
no input is taken while it scrolls. The item sprites are animated: each
keeps a frame offset (+0x13c) that moves on by the frames the sprite
advanced, and item `i` shows frame (offset + multiplier x value) mod
frames, the multiplier (+0x128) 1 except for the 'Mech barrel, which splits
the frames among 23 'Mechs.

Linked components. The selection text, movie and sprite and the arrows find
their barrel or slider in their form by its tab id: `LinkedID` is compared
with the component's +0x68 (MAComponentLink's search, MA 0x000c3380, unit
G37). The retail forms confirm it: all 76 links name a barrel or slider of
their form by tab id (`RetailG35.LinkedIdsNameTabIds`). The 'Mech profile
looks its barrel up by run-time id instead (DBNodeDB::FindNode); no form
holds one.

Frame rate (PLAN 4.11): Update (slot 14) runs in game frames and Render
(slot 13) in drawn frames. Three Renders change state a game frame reads,
and OpenMA does those writes at the end of the update for a component the
form draws (`MAComponent::isDrawnByForm`), as G34 does: the barrel's
layout (+0x1b0, +0x1b4, +0x1b8, which the next update's scroll start reads)
and the frames it sets on its item sprites (from which the next update's
sprite update goes on); the check box's sprite frame; the list's clamps
(the first row 0 when all fit, a selection past the last row dropped).
Render then repeats the same computations on the unchanged game state, so
drawing leaves the state as the game frame left it, at any rate. The
original's update and render of a form are adjacent in its frame, so the
only difference is when a screen writes a component between its update and
its render in the same frame (the list's clamps then wait for the next game
frame). Nothing is blended: menus show the last game frame's state.

x87: the unit has no function on the review list; the five `ftol` callers
(0x000a8990, 0x000a8b30, 0x000aa2d0, 0x000b8960, 0x000b9180) and the other
float stores were checked against the assembly; their rows say what was
checked. Nothing depends on FSIN/FCOS/FPATAN.

## Functions

### MAComponentCycle

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentCycle::MAComponentCycle`, `create` | `0x000b9b70 MAComponentCycle::ctor`, `0x000b9fc0 Create` (0x1d8 bytes) | verified | as listed in the header; ScrollTime 0x3e000000 (0.125), three rows shown, vertical, text drawn, port -1, selection -1; DBNode flags \|= 0x11 |
| `~MAComponentCycle` | `0x000b9da0 MAComponentCycle::dtor`, `0x000ba020` (deleting), `0x000b9710` (the item vector's free) | verified | the sprites are freed by Release only, as the original |
| `runtimeClass`, `staticClassId`, `from` | `0x000b7e20 GetRuntimeClass` (0x34bb78), id 0x003845f8 | verified | `from` is OpenMA's IsKindOf cast |
| `typeDescription`, `helpText` | `0x000b7eb0`, `0x000b7ec0` | verified | "Barrel (Generic)", "A 'Barrel' list-box of sprite and text items." |
| `loadProperties` | `0x000baf40 MAComponentCycle::LoadProperties` (assembly) | verified | key order of the header; FocusedAlpha / UnFocusedAlpha: the default a float Variant of float(percent x 128.0f), read as an int, times 0.0078125f in x87, 1.0 unless less than 1 (`test ah, 5`), the key read again for the value, stored as float; then the percent keys override; FontColor/FontAlpha/SpriteItemTypePath 0-4 |
| `saveProperties` | `0x000bbb40 MAComponentCycle::WriteAttributes` | verified | no FocusedAlpha / UnFocusedAlpha |
| `initialize`, `loadSprite` | `0x000bc550 MAComponentCycle::Initialize`, `0x000b84a0` | verified | writer: font, release, h/v justification, shadow, blending 3/2, shadow colour {1, 0, 0, 0.1} (0x3dcccccd), offset (1, 2); the press sprite, then the five sprites in order until the answer is false (sprite 0 is loaded even when the press sprite failed); placeholders in the editor's form mode |
| (same) | | deviation | no font manager gives false (the original's World always has one); a writer from an earlier Initialize is replaced (the original leaks it) |
| `release` | `0x000b84e0 MAComponentCycle::Release` | verified | writer, press sprite, item sprites (unload, delete), GoGuiComponent's |
| `onStateChanged` | `0x000b8aa0` (named OnParentStateChanged) | verified | slot 21: on a change the listener's slot 2; becoming pressed (2) plays ActivateSound unless the form's +0x3c |
| `addItem` | `0x000bc360 AddItem`, `0x000b9b00` (the item), `0x000b9e60`, `0x000b98d0`, `0x000b9930`, `0x000b9a10`, `0x000b9f8b` (STLport insert) | verified | the text up to its NUL; a selection below 1 becomes 0 |
| `addItemA` | `0x000bc420` | verified | widened by 0x0007ae00 |
| `clear` | `0x000bc4a0 Clear`, `0x000bc450`, `0x000bc2f0` (STLport erase) | verified | selection -1 |
| `indexOfId`, `itemId`, `itemValue` | `0x000b8410`, `0x000b86f0`, `0x000b8730` | verified | unsigned / signed range tests as the original |
| `selectedId` | `0x000b90f0` (named GetSelectedIndex) | verified | the selected item's id; 0 when the selection as unsigned is past the items |
| `selectedValue` | `0x000b9130` | verified | -1 without one |
| `selectedText` | `0x000b86a0 GetSelectedText` | deviation | returns a copy instead of the static wide buffer 0x00384708; a selection past the items gives the empty text (the original reads past them) |
| `selectedTextA` | `0x000b8630` | deviation | the low bytes of the characters; at most 0x103 (the original copies wcslen + 1, at most 0x104, into 0x00384600, unterminated at the limit); a selection past the items gives the empty text |
| `setSelected`, `setSelectedIndex`, `selectFirst` | `0x000b8440 SetSelected`, `0x000b8b60`, `0x000b8340` | verified | the listener's slot 1 with `notify` (always for selectFirst) |
| `startScroll` | `0x000b8360` | verified | +/- (gap + item height) |
| `selectPrevious` | `0x000b8c40` | verified | wraps only looping and not with fewer than three on a vertical barrel; listener; vertical: scrolling back, offset -(gap + height); at or below the lower limit (index > 0) true without the sound; else CycleSound unless the editor's form mode, when visible |
| `selectNext` | `0x000b8d90` | verified | likewise forward; false while scrolling |
| `canMove` | `0x000b8830` | verified | the arrows' test, the limits only on a barrel that does not loop |
| `takesInput`, `isHighlighted` | `0x000b85e0`, `0x000b8a70` (assembly) | verified | port set or state 2-4; port set or state 3 or 2 |
| `scrollStep` | `0x000b8960` (assembly) | verified | x87: 0 when ScrollTime equals 0 (`jnp`, NaN goes on); speed = ftol(int(height + gap) / ScrollTime); +0x1c8 = float(fmod(+0x1c8, 1)) (Math::FMod, `math::fmod`); +0x1c8 = float(dt x speed + the unrounded remainder); returns ftol of the unrounded sum |
| `advanceScroll` | `0x000b89e0` (assembly) | verified | back: offset += step, stops when the 32-bit sum is not negative or ScrollTime equals 0 (`jp`); forward: offset -= step, stops at <= 0 or ScrollTime 0 |
| `handleInput` | `0x000b8ee0` (assembly) | verified | the device: the port + 1, or the menu device 0x003838f8; vertical: Down (pressed, or held with +0x1d4 not less than 0.25 and not scrolling) next, else the held time float(dt + held) or 0.25 when not less (`test ah, 5`), 0 when let go; then Up likewise (the flags as Down left them); horizontal: Right pressed, or channel 3 non-zero (`test ah, 0x44`) for more than 0.25 s (`test ah, 0x41`) and not scrolling, next; Left / channel 2 previous |
| `updateSprites` | `0x000b8390` | verified | the press sprite's update; each sprite's frames advanced (over the wrap) added to its offset modulo its multiplier |
| (same) | | deviation | a zero multiplier (never set by the original) skips the modulo instead of dividing by zero |
| `update` | `0x000b93d0 MAComponentCycle::Update` | verified | scroll, GoGuiComponent's, the input when not scrolling and taking it, the sprites |
| `prepareDraw` | the state writes of `0x000b9430` | openma | frame-rate split (above): the layout and each drawn item's sprite frame at the end of update for a drawn barrel |
| `computeItemHeight` | `0x000b7e30` | verified | -1 without a writer; the line height (0x0007b5f0) of the writer's font, at least sprite 3's then sprite 2's height + 1 |
| `layout` | `0x000b8570` | verified | rows = viewport height / height, at most 3; gap 0 below 2 rows, else (height of viewport - rows x height) / (rows - 1) |
| (same) | | deviation | an item height of 0 (no font lines, no sprites) lays nothing out (the original divides by zero) |
| `spriteFrame` | `0x000b8bc0` | verified | -1 without the sprite; (offset + multiplier x min(value, frames - 1)) mod frames |
| (same) | | deviation | a sprite without frames gives -1 (the original divides by zero) |
| `drawSprite` | `0x000b8780` | verified | MAComponent's Render; the sprite's rect, blending 3/2, draw; without a sprite the cyan outline in the editor |
| `drawItem` | `0x000b9180` (assembly) | verified | x87: the sprite colour 0x80 0x80 0x80 and the low byte of ftol(focused or unfocused percent x 128.0f) (highlighted: port set or state 3/2); the frame set when in range; colour state 4 with a press sprite: sprite 2 at the frame (unchecked) and the press sprite over it; the text right of the sprite in the state's colour (0x0008c8c0 of the four bytes) and alpha, clipped to its rectangle |
| (same) | | deviation | without sprite 2 the press sprite alone is drawn (the original calls through null) |
| `render`, `forEachDrawnItem` | `0x000b9430 MAComponentCycle::Render` (assembly) | verified | white outline in the editor; false without a selection or layout; the selected item (types 0/1 inactive, 2/3 active, 3 with colour 4 when pressed; highlighted only while not scrolling); vertical: the next item below when looping with three or more or not last, when it fits; the previous above when looping with three or more or not first, when its top is inside |
| `fillPlaceholderItems` | `0x000bc4d0` | verified | "Item %d" (0x002f8360), MaxItems or 4, id 0, value i, active |
| `Listener` | vtable 0x2f2438 (slot 0 `0x00090f10`, slots 1, 2 `_purecall`) | verified | the screens' sub-object at +0x94; slot 1 selection changed, slot 2 state changed (MAMenuNetNewGame: 0x00091330, 0x00091040) |
| `setListener`, `setPort`, `setLimits`, `setDrawText`, accessors | the fields +0x94, +0x1bc, +0x198-+0x1a0, +0x1a8 | openma | what the screens (units G33, G38) write directly |

### MAComponentCycleMechs and MAComponentCycleMission

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentCycleMechs::MAComponentCycleMechs`, `create` | `0x000b76c0 ctor`, `0x000b7710 Create` | verified | |
| `~MAComponentCycleMechs` | `0x000b75d0 dtor`, `0x000b76f0` (deleting) | verified | |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000b75c0`, `0x000b7620`, `0x000b7630` | verified | |
| (inherited) | `0x000b75f0` (Release: jump to 0x000b84e0), `0x000b7600` / `0x000b7610` (Render / Update: calls of the barrel's), `0x000b7680` / `0x000b7690` (jumps to LoadProperties / WriteAttributes), shared with CycleMission | verified | the slots are the barrel's |
| `initialize` | `0x000b7830 MAComponentCycleMechs::Initialize` (assembly) | verified | the barrel's; Clear; the Game's library (0x0006b910), or the World's template library in the editor's mode (0x00368630); GameOptions' allowed 'Mechs (+0x128), or outside the editor's form mode player 0's vehicle's template; each template (FindByUID in the template library) that is an MAMech: text 0x42 + type, its UID (+0x28), its type, active; each sprite's multiplier frames / 23, at least 1 |
| (same) | | inferred | editor's mode only: the collected template ids go to the template root's MARoot allowed list (+0x98, `MARoot::setAllowedMechs`); retail never sets the mode |
| `mechNameText` | `0x000b7780` (assembly) | verified | template library FindByUID(uid, 1); 0x42 + type |
| (same) | | deviation | without the template 0x42 (the original reads through null) |
| `collectMechTemplateCB`, `collectedMechTemplates` | `0x000b77c0`, the vector 0x003845e0 | verified | |
| `MAComponentCycleMission::MAComponentCycleMission`, `create`, `~` | `0x000b7af0`, `0x000b7db0`, `0x000b7a90`, `0x000b7b20` | verified | |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000b7a80`, `0x000b7ab0`, `0x000b7ac0` | verified | |
| `initialize` | `0x000b7b40 MAComponentCycleMission::Initialize` with its parts `0x000b7bd6`, `0x000b7be0` | verified | the barrel's; Clear; Missions\MissionList.ini through the file layer (IniFile::Load 0x001ff510), its [Missions] names (`fmt::readMissionList`, the foundation's part of 0x000b7b40) as items (id 0, value -1, active), false without the section; then each D:\Missions\*.wdf not listed, searched by stepping the selection back from the first item (selectPrevious, its sound and scroll included) and compared without case |
| (same) | | deviation | the drive search (XAPI FindFirstFileA 0x0001b50a) is a pending stub that finds nothing: OpenMA's file layer lists no drive folders yet. The retail disc has no D:\Missions folder, so the original finds nothing there either |

### Selection text, movie and sprite

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentCycleSelectionText` ctor, `create`, dtor | `0x000a6e20`, `0x000a6e80`, `0x000a6ca0`, `0x000a6e60` | verified | |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000a6c90`, `0x000a6dc0`, `0x000a6dd0` | verified | |
| `loadProperties`, `saveProperties` | `0x000a7140`, `0x000a7030` | verified | Write calls slot 22 with the base id before saving, so FontTextID saves as loaded |
| `initialize` | `0x000a6cc0` | verified | the text's; MAComponentLink's search (pending, unit G37) for a barrel with tab id LinkedID |
| (inherited) | `0x000a6d00` (Release, shared with Wep and StatText) | verified | the code of MAComponentDebugText's Release (0x0008cb10) |
| `render` | `0x000a6d10` | verified | the text's with a steady barrel |
| `update` | `0x000a6d60` | verified | +0xb0 = base + the selected value (no typing restart), then the text's |
| `setText` | `0x000a6de0` (slot 22) | verified | |
| `MAComponentCycleSelectionMovie` ctor, `create`, dtor | `0x000a7370`, `0x000a73d0`, `0x000a7210`, `0x000a73b0` | verified | value shown -1 |
| `runtimeClass`, `typeDescription`, `helpText`, `loadProperties`, `saveProperties` | `0x000a7200`, `0x000a7330`, `0x000a7340`, `0x000a7840`, `0x000a7740` | verified | |
| `initialize`, `release` | `0x000a7230`, `0x000a72b0` | verified | the movie of the Movie path unloaded at once; the barrel looked up |
| (same) | | deviation | the unloaded movie is also freed (the original only unloads it, leaking the object), here and in Update and `loadValueMovie` |
| `render`, `update` | `0x000a72e0`, `0x000a76b0` | verified | with a steady barrel; a new selected value >= 0 loads its movie, then the movie component's Update |
| `loadValueMovie`, `loadSelectedMovie`, `valueMoviePath` | `0x000a7570`, `0x000a7670` | verified | _splitpath, the name less its last two characters + "%.2d", _makepath with ".mgv" (C runtime, replaced: `fmt::cSplitPath` and a local _makepath); names of two characters or fewer load nothing |
| `MAComponentCycleSelectionSprite` ctor, `create`, dtor | `0x000a79e0`, `0x000a7b90`, `0x000a7910`, `0x000a7a40` | verified | |
| `runtimeClass`, `typeDescription`, `helpText`, `loadProperties`, `saveProperties` | `0x000a7900`, `0x000a79a0`, `0x000a79b0`, `0x000a7da0`, `0x000a7ca0` | verified | |
| `initialize` | `0x000a7930` (assembly) | verified | true after the sprite's (the frames per item 1) |
| (inherited) | `0x000a7980` (Release), `0x000a7990` (Render), shared with the arrows, StatSwipe, SpriteStat and the 'Mech profile | verified | the code of MAComponentSprite's slots |
| `update` | `0x000a7a60` | verified | frames per item = frames / items (+0xd0, set only in the editor's form mode), at least 1 below 2; first frame = selected value x that |
| (same) | | deviation | an item count of 0 counts as 1, a sprite without frames keeps its frame (the original divides by zero) |

### Arrows and the 'Mech profile

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentCycleArrow` ctor, `create`, dtor | `0x000ad680`, `0x000ad7e0`, `0x000ad5a0`, `0x000ad6c0` | verified | up arrow |
| `runtimeClass`, `typeDescription`, `helpText`, `loadProperties`, `saveProperties` | `0x000ad590`, `0x000ad640`, `0x000ad650`, `0x000ada80`, `0x000ad950` | verified | UpArrow (int), LinkedID |
| `initialize` | `0x000ad5c0` | verified | |
| `pressedBy` | `0x000ad600` | verified | up: the barrel scrolls back; down: forward |
| `update` | `0x000ad6e0` | verified | visible (flag 2) when the barrel takes the input and can move this way; frame in the half moved on by the frames advanced, the pressed half while pressed |
| (same) | | deviation | a sprite of fewer than two frames keeps its frame (the original divides by zero) |
| `MAComponentSliderArrow` ctor, `create`, dtor, `runtimeClass`, type texts, load, save, `initialize` | `0x000a7f60`, `0x000a80c0`, `0x000a7e70`, `0x000a7fa0`, `0x000a7e60`, `0x000a7f20`, `0x000a7f30`, `0x000a8460`, `0x000a82b0`, `0x000a7e90` | verified | the slider class (0x00384554) in the search |
| `pressedBy` | `0x000a7ed0` (assembly) | verified | both slider tests are 0x001a9fa0 (`xor al, al; ret`): never pressed |
| `update` | `0x000a7fc0` | verified | as the barrel arrow's with the slider's 0x000a8d40 and 0x000a8930 |
| (same) | | deviation | as the barrel arrow's |
| `MAComponentMechSelectionProfile` ctor, `create`, dtor, `runtimeClass`, type texts, load, save | `0x000b7230`, `0x000b72a0`, `0x000b7090`, `0x000b7280`, `0x000b7080`, `0x000b71f0`, `0x000b7200`, `0x000b7500`, `0x000b7450` | verified | |
| `initialize` | `0x000b70b0` (assembly) | verified | the form's node with run-time id LinkedID (DBNodeDB::FindNode(id, 1)); frames per 'Mech frames / 23 when more than 1 |
| `update` | `0x000b7150` | verified | first frame = the 'Mech barrel's (0x003845dc) selected value x frames per 'Mech |
| (same) | | deviation | a sprite without frames keeps its frame |

### MAComponentSlider

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentSlider::MAComponentSlider`, `create`, dtor | `0x000a8a50`, `0x000a8e60`, `0x000a85b0`, `0x000a8b10` | verified | as listed in the header; the held time +0x100 is left unset by the original (OpenMA 0) |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000a85a0`, `0x000a85f0`, `0x000a8600` | verified | |
| (inherited) | `0x000a85d0` (Initialize), `0x000a85e0` (Release) | verified | the masked image's code |
| `loadProperties`, `saveProperties` | `0x000a9c10`, `0x000a9400` | verified | the test value +0x10c is not an attribute |
| `render` | `0x000a8880` | verified | the masked image's when the value is above 0 |
| `step`, `setPosition` | `0x000a88a0` (assembly) | verified | x87: position += delta (32-bit), negative 0 (`jns`), above NumValues - 1 that; value = position / (NumValues - 1) (FIDIV, stored), 0 below 0 (`test ah, 5`), 1 above 1 (`test ah, 0x41`), NaN kept |
| `setValueSnapped` | `0x000a8990` (assembly) | verified | x87: ftol(value x (NumValues - 1) + 0.5f), the same tail |
| `value`, `canMove`, `takesInput` | `0x000a8980 GetValue`, `0x000a8930` (assembly), `0x000a8d40` | verified | type 0/1 only: up while above 0 (`jz` on C0\|C3), down while below 1 (`jp`) |
| `updateFlash` | `0x000a8b30` (named SetValue, assembly) | verified | x87: inside when (no lower limit or value >= lower, ordered) and (no upper limit or value <= upper, `test ah, 0x41 / jnp`); outside: stage 0, alpha +0xa4 = ftol(max x 128.0f); inside: dtF = float(frame dt), stage time = float(dt + time) with the unrounded sum kept; stage 1: alpha - (max - min) / t1 x dtF, stage 3: (max - min) / t3 x dtF + alpha (stored), 0 and 2 the extremes; kept between the alphas; +0xa4 = ftol(alpha x 128.0f); next stage (signed modulo 4, then up to four more past zero times) when the unrounded sum is ordered greater than the stage's time; stage time 0 |
| `handleInput` | `0x000a8d60` (assembly) | verified | the menu device; held time compared ordered greater than 0.25; after a step 0, otherwise float(dt + held) whether a direction is held or not |
| `update` | `0x000a8ec0` (assembly) | verified | types 0/1: the pad in state 2-4; editor's form mode: the test value; else (a game, local player PlayerID, its vehicle, or nothing more): 2 hit points / maximum (a mech: its armour's location 0, 0 when the mech has none left), 3 jump jets (+0x50c / +0x514), 4 min(heat, 1.2f x limit) / (1.2f x limit), skipped when the product is 0 or the mech type is 0x16, 5 the defense percentage x 0.01f (0 without hit points), 6 MAMover's defense meter, 7 and 8 the corporal's selected weapon group (0x000e7a90, 0x000e6150); then the flash |
| (same) | | deviation | type 7 on a vehicle that is no corporal reads 0 (the original calls the corporal's member unchecked) |

### MAComponentList

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentList::MAComponentList`, `create`, dtor | `0x000ac070`, `0x000ac430`, `0x000ac230`, `0x000ac490` | verified | the colours of the header (0x3e9a0000, 0x3e840000, 0x3df80000), highlight 0x2e 0x41 0x80 0x15, rows 0x20 high, +0x140-+0x143 set |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000aa1e0`, `0x000aa230`, `0x000aa240` | verified | |
| (inherited) | `0x000aa2b0`, `0x000aa2c0` (jumps to MAComponent's attributes, shared with MsnMovie) | verified | the list has no attributes |
| `initialize`, `release` | `0x000ac620`, `0x000aa1f0` | verified | writer: left, top, blending 1, shadow on, {1, 0, 0, 0}, (1, 2); rows cleared, nothing selected, first row 0 |
| `addRow`, `clearRows` | `0x000ac500`, `0x000ac5e0` | verified | the row's data then cell 0's text and icon; the index |
| (same) | | deviation | the row's second word is 0 (the original copies an uninitialised stack word) |
| `setRowData`, `setRowData2`, `rowData`, `rowData2` | `0x000aa960`, `0x000aa9b0`, `0x000aaa70`, `0x000aaab0` | verified | G32's stubs named the first "row colour" and the third "select row"; they are the row's words |
| `setCellText`, `setCellTextId`, `setCellIcon`, `cellAt` | `0x000abad0`, `0x000abb30`, `0x000abb90`, `0x000ab710`, `0x000ab540`, `0x000ab8d0` | verified | cells grown to the column |
| `setHeaderTextId`, `setHeaderText`, `setHeaderIcon` | `0x000aba70`, `0x000aba90`, `0x000abab0` | verified | |
| `cellText` | `0x000aaa00` | verified | the empty string 0x0052ab14 outside |
| `setCellHighlight` | `0x000aa8d0` | deviation | the column one past the last (which the original writes past the cells) is ignored |
| `setColumnWidth` | `0x000aab40` | verified | missing columns appended with the same width |
| `selectRow`, `scrollToRow`, `rowsShown` | `0x000aa580` (assembly), `0x000aa4f0` | verified | |
| (same) | | deviation | a row height of 0 shows no rows (the original divides by zero) |
| `drawCell` | `0x000aa2d0` (assembly) | verified | x87: the icon colour's bytes the low bytes of ftol(v[3..0] x 255.0f); icon (texture slot 3 size) centred, the row's height square unless +0x140 is clear; the highlight behind the rest; the text in the given colour, the writer's colour restored |
| (same) | | deviation | no text drawn without a writer (the original calls through null) |
| `drawRow`, `drawRows`, `clampForDraw`, `render` | `0x000aa5a0`, `0x000aa680`, `0x000aa7d0` | verified | a row without cells takes no height; the selected row in the rows' colour unless +0x142 is clear; in the editor's form mode two outlines (0x00 0xff 0xff 0x80, the second inset by 2 at the top left only) |
| `update` | slot 14: `0x0008b690` (shared with MAComponentHealth::Update: GoGuiComponent's `0x00011690` as a bool) | openma | frame-rate split: the clamps of 0x000aa680 at the end of update for a drawn list |
| (replaced) | `0x000aaaf0`, `0x000aad50`, `0x000aad90`, `0x000aae10`, `0x000aae40`, `0x000aaf70`, `0x000aaff0`, `0x000ab050`, `0x000ab140`, `0x000ab220`, `0x000ab2af`, `0x000ab2d0`, `0x000ab3fb`, `0x000ab430`, `0x000ab4c0`, `0x000abbf0`, `0x000abc50`, `0x000abd80`, `0x000abdb0`, `0x000abe40`, `0x000ac010`, `0x000ac2d0`, `0x000ac3fb`, `0x000ac4b0` | verified | STLport vector and wstring code: std::vector, std::u16string |

### MAComponentCheck

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentCheck::MAComponentCheck`, `create`, dtor | `0x000acb10`, `0x000acc60`, `0x000acbe0`, `0x000accc0` | verified | |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000ac7d0`, `0x000ac8a0`, `0x000ac8b0` | verified | |
| `loadProperties`, `saveProperties` | `0x000ad040`, `0x000ad330` | verified | the two flags are bool Variants (type 0x10) |
| `initialize`, `release` | `0x000ac9b0`, `0x000ac7e0` | verified | the sprite played looping (slot 3 with 1) |
| `takesInput`, `pollToggleInput` | `0x000a8d40` (slot 24), `0x000ac860` (slot 25) | verified | any pad (device 0) |
| `update` | `0x000ac820` | verified | |
| `render`, `spriteFrame` | `0x000aca00` (assembly) | verified | the text's (its answer ignored); the sprite at (x, h/2 - sprite h/2 + y) in its size, colour with the alpha's low byte, blending 3/2, frame (focused) + 2 x (ticked) |
| (same, in `update`) | the frame of `0x000aca00` | openma | frame-rate split: the frame set at the end of update for a drawn box |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG35` | `0x00234d80`, `0x00234da0`, `0x00234dc0`, `0x00234de0`, `0x00234e00`, `0x00234e20`, `0x00234e40`, `0x00234e60`, `0x00235000`, `0x00235040`, `0x00235060`, `0x00235080` (StaticInit_Register_*) | verified | the twelve factories; the class registrations are the registry's slots 101-108, 121, 123-125 |

## Not ported

| MA | Why |
| --- | --- |
| `0x000a6e00`, `0x000a6e10`, `0x000a7350`, `0x000a7360`, `0x000a79c0`, `0x000a79d0`, `0x000a7f40`, `0x000a7f50`, `0x000a8a30`, `0x000a8a40`, `0x000ac210`, `0x000ac220`, `0x000acbc0`, `0x000acbd0`, `0x000ad660`, `0x000ad670`, `0x000b7210`, `0x000b7220`, `0x000b76a0`, `0x000b76b0`, `0x000b7ad0`, `0x000b7ae0`, `0x000b9d80`, `0x000b9d90` | the destructor thunks of the secondary interfaces (+0xc, +0x10), PLAN 4.6 |
| `0x000b7300` | the editor's enumeration of the 'Mech barrels for the profile's property sheet |

## Reassigned

None. `0x000b7b40 MAComponentCycleMission::Initialize`'s MissionList.ini part
is the fmt foundation's (`fmt::readMissionList`), called here.

## Names corrected (for `local/re/names/_merged.tsv`)

| MA | Old name | New name |
| --- | --- | --- |
| `0x000b90f0` | MAComponentCycle::GetSelectedIndex | MAComponentCycle::GetSelectedId |
| `0x000a8b30` | MAComponentSlider::SetValue | MAComponentSlider::UpdateFlash |
| `0x000a8d40` | maybe_MAComponentCheck::Slot24 | MAComponentCheck::TakesInput (shared with MAComponentSlider) |
| `0x000a8990` | maybe_MAComponentSlider::Helper_a8990 | MAComponentSlider::SetValueSnapped |
| `0x000a88a0` | maybe_MAComponentSlider::Helper_a88a0 | MAComponentSlider::Step |
| `0x000a8930` | maybe_MAComponentSlider::Helper_a8930 | MAComponentSlider::CanMove |
| `0x000b8aa0` | MAComponentCycle::OnParentStateChanged | MAComponentCycle::OnStateChanged |
| `0x000b8c40` / `0x000b8d90` | maybe_MAComponentCycle::Helper_b8c40 / _b8d90 | MAComponentCycle::SelectPrevious / SelectNext |
| `0x000b8830` | maybe_MAComponentCycle::Helper_b8830 | MAComponentCycle::CanMove |
| `0x000b8960` / `0x000b89e0` | maybe_MAComponentCycle::Helper_b8960 / _b89e0 | MAComponentCycle::ScrollStep / AdvanceScroll |
| `0x000b8ee0` | maybe_MAComponentCycle::Helper_b8ee0 | MAComponentCycle::HandleInput |
| `0x000b8390` | maybe_MAComponentCycle::Helper_b8390 | MAComponentCycle::UpdateSprites |
| `0x000b8570` / `0x000b7e30` | maybe_MAComponentCycle::Helper_b8570 / _b7e30 | MAComponentCycle::Layout / ItemHeight |
| `0x000b9180` / `0x000b8780` / `0x000b8bc0` | maybe_MAComponentCycle::Helper_b9180 / _b8780 / _b8bc0 | MAComponentCycle::DrawItem / DrawSprite / SpriteFrame |
| `0x000b8410` / `0x000b86f0` / `0x000b8730` / `0x000b9130` | maybe_MAComponentCycle::Helper_b8410 / _b86f0 / _b8730 / _b9130 | MAComponentCycle::IndexOfId / ItemId / ItemValue / SelectedValue |
| `0x000b8630` / `0x000b8340` / `0x000b8b60` | maybe_MAComponentCycle::Helper_b8630 / _b8340 / _b8b60 | MAComponentCycle::SelectedTextA / SelectFirst / SetSelectedIndex |
| `0x000b85e0` / `0x000b8a70` | maybe_MAComponentCycle::Helper_b85e0 / _b8a70 | MAComponentCycle::TakesInput / IsHighlighted |
| `0x000bc4d0` | maybe_MAComponentCycle::Helper_bc4d0 | MAComponentCycle::FillPlaceholderItems |
| `0x000b7780` / `0x000b77c0` | maybe_MAComponentCycleMechs::Helper_b7780 / FUN_000b77c0 | MAComponentCycleMechs::MechNameText / CollectMechTemplateCB |
| `0x000a7570` / `0x000a7670` | maybe_MAComponentCycleSelectionMovie::Helper_a7570 / _a7670 | MAComponentCycleSelectionMovie::LoadValueMovie / LoadSelectedMovie |
| `0x000a6de0` | maybe_MAComponentCycleSelectionText::Slot22 | MAComponentCycleSelectionText::SetText |
| `0x000ad600` / `0x000a7ed0` | maybe_MAComponentCycleArrow::Helper_ad600 / maybe_MAComponentSliderArrow::Helper_a7ed0 | ...::PressedBy |
| `0x000aa960` / `0x000aa9b0` / `0x000aaa70` / `0x000aaab0` | maybe_MAComponentList::Helper_* | MAComponentList::SetRowData / SetRowData2 / RowData / RowData2 |
| `0x000aaa00` / `0x000aa8d0` / `0x000aab40` | maybe_MAComponentList::Helper_* | MAComponentList::CellText / SetCellHighlight / SetColumnWidth |
| `0x000aa4f0` / `0x000aa580` | maybe_MAComponentList::Helper_* | MAComponentList::ScrollToRow / SelectRow |
| `0x000aa2d0` / `0x000aa5a0` / `0x000aa680` | maybe_MAComponentList::Helper_* | MAComponentList::DrawCell / DrawRow / DrawRows |
| `0x000ac500` / `0x000ac5e0` | maybe_MAComponentList::Helper_* | MAComponentList::AddRow / ClearRows |
| `0x000aba70` / `0x000aba90` / `0x000abab0` | maybe_MAComponentList::Helper_* | MAComponentList::SetHeaderTextId / SetHeaderText / SetHeaderIcon |
| `0x000abad0` / `0x000abb30` / `0x000abb90` | maybe_MAComponentList::Helper_* | MAComponentList::SetCellText / SetCellTextId / SetCellIcon |

## Pending calls (unit G35Pending)

G37 (MAComponentLink's form search, MA 0x000c32f0 and 0x000c3380: without
it the selection components and arrows find no barrel or slider, so they
show nothing), G05 (MAMech's type +0x4bc, armour +0x1e4, jump jets and heat:
the 'Mech barrel names every 'Mech as type 0, the stat sliders read
nothing), G08 (the defense percentages 0x00109b00), and XAPI's
FindFirstFileA (0x0001b50a: the file layer lists no drive folder yet).
GameOptions, the players (G03), MechArmor, MAMover (G07), MACorporal (G04),
MARoot (G27), ChatterBox (G30), the 2D layer, text and movies (E06) and
the input layer are called directly.

The stubs of other units to this unit's functions are gone: G34's
stand-in factories of the twelve classes and G32's MAComponentList stubs
(0x000aab40, 0x000aba90, 0x000ac5e0, 0x000ac500, 0x000abad0, 0x000aa960,
0x000aaa00, 0x000aaa70 and the row count, font path, row height and +0x142
fields) are replaced by direct calls.

## Missing

| MA | What porting it needs |
| --- | --- |
| (none) | |

## Review

A second reading against REA (fresh `procedure_assembly` / `procedure_pseudo_code`,
`read_bytes` for the vtables 0x2f8240, 0x2f5db0, 0x2f50c8 and the flash's
jump table 0x000a8d2c) found the port as the original in: 0x000b8960 and
0x000b89e0 (the scroll: the fmod result and the sum stored with FST and
used unrounded, `ftol` of the unrounded sum, the `jns` / `jle` stops and
the ScrollTime NaN polarity), 0x000b8ee0 (the held times: the sum compared
unrounded and stored as a float, ordered not-less for the repeat, ordered
greater for the horizontal channel duration), 0x000b9180 (the frame
checks, `gotoFrame` of sprite 2 unchecked under the press sprite, the
alpha byte `ftol(alpha * 128.0f)`, the text box right of the sprite, the
packed colour), 0x000b9430 (the item types and colour states, the row
positions and their fit tests; the index pushed is EDX, which 0x000b8a70
leaves alone), 0x000b8830, 0x000b8c40, 0x000b8d90, 0x000b8570, 0x000b7e30,
0x000b8bc0, 0x000b8390, 0x000b93d0, 0x000baf40 (the 0-128 alphas: the
float default `percent * 128.0f` stored, read as an integer), 0x000bc550
(the first item sprite loaded after a failed press sprite), 0x000bc4d0,
0x000b9b70, 0x000bc360, 0x000a8b30 (the flash: the frame time stored over
the argument as a float while the stage time adds the double, the four
stages by the jump table, the clamps, `ftol(alpha * 128.0f)`, the ordered
greater stage end and the zero-time skip loop), 0x000a8990 and 0x000a88a0
(the snap `ftol(value * (n - 1) + 0.5f)`, the stored value and its 0 / 1
limits with NaN kept), 0x000a8930, 0x000a8d60, 0x000a8ec0 (the stat
sources, the heat limit `+0x590 * 1.2f` unrounded against +0x598 and its
zero test), 0x000a9c10 (which flag and limit is upper and lower),
0x000a8a50, 0x000aa2d0 (the icon rectangles, the colour bytes
`ftol(c * 255.0f)` from v[3] down to v[0]), 0x000aa4f0, 0x000aa5a0,
0x000aa680, 0x000aa7d0, 0x000aa8d0, 0x000aab40, 0x000ac070, 0x000ac500,
0x000ac620, 0x000aca00, 0x000ac820, 0x000ac860, 0x000a6d10, 0x000a6d60,
0x000a7030, 0x000a7230, 0x000a7570, 0x000a76b0, 0x000a7930, 0x000a7a60,
0x000ad600, 0x000ad6e0, 0x000a7fc0, 0x000b70b0, 0x000b7150, 0x000b7780,
0x000b7830 and 0x000b7b40. 0x000b7300, not ported, is referenced only by
MAComponentMechSelectionProfile::DeclareAttributes (0x000b7360, the
editor layer). The coverage check (`local/work/G35/coverage.py`): 286
functions, 261 cited in `src/`, 25 listed here as not ported, none missing.

Tests added by the review: `G35BarrelWithFont.LaysOutItsFontAndScrollsARow`
(a page-less 12-high test font: the layout 12 / 3 rows / gap 12 in a
60-high viewport, and the row scroll 24 -> 18, 12, 5, 0 and -24 -> -17,
-11, -5, 0 at 1/30 s, computed by hand from 0x000b8960, which only holds
when the fraction is carried as the listing carries it) and
`G35BarrelWithFont.UpdateDoesRendersLayoutForADrawnBarrel` (the frame-rate
split: a drawn barrel is laid out by Update, a hidden one is not).

## Summary

Rows: 130. Verified 106, fixed 0, deviation 19, inferred 1, open 0, openma 4. Missing: 0.
