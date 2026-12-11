# Parity record: G36 (GoGui components C: the mission and statistic widgets)

## Scope

Unit G36 of the port plan: the GoGui component classes the menus and the
HUD use for the mission being briefed (its voice, movie and still), the
button sounds, the statistic-linked sprites (a frame or a swipe chosen by a
player's vehicle's armour, jump jets, heat, weapons or defense), and three
widgets no retail form holds (an early right-hand HUD band, a 3D model
viewer and a frame rate graph).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/gui/MAComponentSound.h/.cpp` | 83 / 83 | P | 0x000bc780-0x000bc8ac (but 0x000bc7b0), 0x000bc9e0-0x000bcb6e, 0x000bcc00-0x000bce26, vtable 0x2f8450 |
| `src/game/gui/MAComponentMsnSound.h/.cpp` | 85 / 75 | P | 0x000adbc0-0x000adde2 (but the thunks), vtable 0x2f6208 (27 slots) |
| `src/game/gui/MAComponentMsnMovie.h/.cpp` | 71 / 79 | P | 0x000addf0-0x000ade36, 0x000ade80-0x000ae079, vtable 0x2f6330 |
| `src/game/gui/MAComponentMsnImage.h/.cpp` | 95 / 103 | P | 0x000ae080-0x000ae0f6, 0x000ae1f0-0x000ae428, 0x000ae510-0x000ae6e1, 0x000ae820-0x000aea43, vtable 0x2f6428 |
| `src/game/gui/MAComponentStatSwipe.h/.cpp` | 95 / 169 | P | 0x000aea50-0x000aeab6, 0x000aebf0-0x000aef91, 0x000af040-0x000af1cb, 0x000af2b0-0x000af462, vtable 0x2f6648 |
| `src/game/gui/MAComponentSpriteStat.h/.cpp` | 139 / 345 | P | 0x000af470-0x000af4c6, 0x000af740-0x000afe2d, 0x000b00c0-0x000b0580, 0x000b0820-0x000b0d6e, vtable 0x2f6788 |
| `src/game/gui/MAComponentRHUD.h/.cpp` | 102 / 168 | P | 0x000b1e00-0x000b1e96, 0x000b1f40-0x000b231a, 0x000b23a0-0x000b24c0, 0x000b25c0-0x000b26fa, vtable 0x2f6a48 |
| `src/game/gui/MAComponent3D.h/.cpp` | 107 / 150 | P | 0x000b2700-0x000b2726, 0x000b2830-0x000b2d7e (but the thunks), 0x000b3100-0x000b343a, vtable 0x2f6c68 |
| `src/game/gui/MAComponentFrameRateGraph.h/.cpp` | 96 / 130 | P | 0x000b3440-0x000b3466, 0x000b3530-0x000b3888, 0x000b3960-0x000b3986, 0x000b3b60-0x000b3f74 (but the thunks), vtable 0x2f6dd0 |
| `src/game/gui/StatMath.h` | 33 | P | the 32-bit IMUL / ADD / SUB wraps and the IDIV the statistic widgets use |
| `src/game/gui/RegisterG36.cpp`, `G36.regunit` | 39 / 1 | P | 0x00234e80-0x00234f13, 0x00234f40-0x00234f93, 0x002350a0-0x002350b3 |
| `src/game/gui/G36Pending.h/.cpp` | 74 / 73 | O | the pending stubs (PLAN 4.7) |
| `tests/game/gui/test_gui_g36.cpp` | 487 | O | unit tests |
| `tests/game/gui/test_retail_gui_g36.cpp` | 191 | O | every retail `.ggf` component of these classes, gated on `OPENMA_GAME_DATA` |

Original address ranges (units.json): 0xadbc0-0xade36, 0xade60-0xae0f6,
0xae1d0-0xae428, 0xae510-0xae6e1, 0xae820-0xaeab6, 0xaebd0-0xaef91,
0xaf040-0xaf1cb, 0xaf2b0-0xaf4c6, 0xaf720-0xafe2d, 0xb00c0-0xb0580,
0xb0820-0xb0d6e, 0xb1e00-0xb1e96, 0xb1f20-0xb231a, 0xb23a0-0xb24c0,
0xb25c0-0xb2726, 0xb2830-0xb2d7e, 0xb3100-0xb3466, 0xb34d0-0xb3888,
0xb38e0-0xb3e6a, 0xb3ec0-0xb3f74, 0xbc780-0xbc8ac, 0xbc9e0-0xbcb6e,
0xbcc00-0xbce26 and the static initialiser stubs; 136 functions (editor-layer
functions excluded) and two bodies without a function (0x000bc78b,
0x000bc798).

Classes (RuntimeClass; vtables 22 slots, 27 for MsnSound): `MAComponentMsnSound`
(0x2f6208, 0x9c bytes), `MAComponentMsnMovie` (0x2f6330, 0x98),
`MAComponentMsnImage` (0x2f6428, 0xa8), `MAComponentStatSwipe` (0x2f6648,
0xd4, parent MAComponentSprite), `MAComponentSpriteStat` (0x2f6788, 0x108,
parent MAComponentSprite), `MAComponentRHUD` (0x2f6a48, 0xfc),
`MAComponent3D` (0x2f6c68, 0xc0), `MAComponentFrameRateGraph` (0x2f6dd0,
0xc4), `MAComponentSound` (0x2f8450, 0xa4); the others' parent is
MAComponent. The secondary interfaces (+0xc, the editor's attributes; +0x10,
destructor only) are not ported (PLAN 4.6), nor their thunks.

How it was read: every function with REA's pseudocode; the assembly of the
functions that store or compare floats, call `_ftol2` or whose arguments the
pseudocode lost: 0x000bc820 (the listener's object), 0x000bc860 (the play
conditions), 0x000ae270 (the source rectangle and the colour bytes),
0x000aec50 (the swipe's statistic, its x87 and its source rectangles),
0x000af810 (the flash: its float stores, the unrounded timer compare, the
stage skip), 0x000afa80 (the stat sprite's eight statistics and the clamp),
0x000b2160 and 0x000b2170 (the right HUD's levels and colours), 0x000c2e60
(G37's texture draw it calls, for its arguments), 0x000b2830 and 0x000b2a90
(the 3D component's scene, lens and camera), 0x000b3530 and 0x000b3c10 (the
graph's lines and samples), 0x000e6180 (MACorporal's barrel count, unit
G04, which returns the count); the vtables 0x2f6208 (27 slots), 0x2f6330,
0x2f6428, 0x2f6648, 0x2f6788, 0x2f6a48, 0x2f6c68, 0x2f6dd0, 0x2f8450; the
jump tables 0x000aeed4, 0x000aeee4, 0x000afa0c, 0x000afe30, 0x000afe50; the
constants 0x002ecff0 (1.2f), 0x002f5c84 (0.01f), 0x002eb7c0 (128.0f),
0x002e83ac (0.0f), 0x002e98bc (2^32 as a float), the double 0x00364600 (the
game timer's frame time); the string 0x002f83c8 ("Hot", the sound's play
state 4 in the editor's list); the bytes at 0x000bc780 and 0x000aa2b0 (the
padding the two body-less entries sit in; MsnMovie's slots 4 and 5, jumps to
MAComponent's). The callers of MsnSound's slots (MAMenuMissionBriefing,
0x00087560, 0x000875a0, 0x00087710) were read for the meanings.

Frame rate (PLAN 4.11): Update (slot 14) runs in game frames and Render
(slot 13) in drawn frames, and every class here already keeps them apart:
the statistic sprites decide their frame, flash and visibility (+0x104 and
the visible flag) in Update and Render only draws; the swipe sets its source
rectangle in Update; the movie advances in Update; the button sound plays
from the parent's state change (the dispatch's, a game frame); the frame
rate graph samples in Update. The right HUD has no update and reads the
'Mech in Render (its cached pointer +0x98 is drawing state only); the 3D
component updates its own scene (0 ms) in Render. Nothing is blended.

x87: the unit has no function on the review list; the rows of the functions
with float stores or `_ftol2` (0x000aec50, 0x000af810, 0x000afa80, and
0x000b3530 / 0x000b3c10) say which were checked. Nothing depends on
FSIN/FCOS/FPATAN.

## Functions

### MAComponentSound

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentSound::MAComponentSound`, `create`, `~` | `0x000bc9e0 ctor`, `0x000bcaf0 Create` (0xa4), `0x000bca80 dtor`, `0x000bcb50` | verified | no event, play state 0; DBNode flags \|= 0x11; component flags &= ~0x19 (0x1f becomes 0x6) |
| `runtimeClass`, `staticClassId`, `from` | `0x000bc780` (0x34bb94, id 0x00384910) | verified | `from` is OpenMA's class test |
| `typeDescription`, `helpText` | `0x000bc790`, `0x000bc7a0` | verified | "Sound Component", "Sound Effect - based on its parent component state" |
| `loadProperties`, `saveProperties` | `0x000bcc00`, `0x000bcd30` | verified | "SoundEvent" string, "PlayState" int32 |
| `initialize` | `0x000bc820 MAComponentSound::Initialize` (assembly) | verified | the base's; the parent (+0x14) gets this as a listener (MA 0x00069d70 with ECX the parent) |
| (same) | | deviation | a parent that is not a GoGui component takes no listener (the original reads every node as one; a form holds only components) |
| `release` | `0x000bc840 MAComponentSound::Release` | verified | removed from the parent's listeners (MA 0x00069b10), then GoGuiComponent's |
| `onStateChanged` | `0x000bc860 MAComponentSound::OnParentStateChanged` (assembly; slot 21) | verified | plays (ChatterBox::Get, PlayEvent(name, no owner, 0)) when the form's flags lack bit 2, the new state is the play state, the event string is not empty and the form's +0x3c is clear; the base's passing on is not called |
| (same) | | deviation | without a form it plays (the original reads through it) |
| render, update | `0x000c24c0` (MAComponentHUDArrow::Render's body, /OPT:ICF), `0x0008b690` (shared) | verified | MAComponent's and GoGuiComponent's, not overridden |

### MAComponentMsnSound

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentMsnSound::MAComponentMsnSound`, `create`, `~` | `0x000adca0 ctor`, `0x000add10 Create` (0x9c), `0x000adbd0 dtor`, `0x000adcf0` | verified | component flags &= ~0x19; handle 0, index -1; DBNode flags \|= 0x11 |
| `runtimeClass`, `staticClassId`, `from` | `0x000adbc0` (0x34ba10, id 0x00384574) | verified | |
| `typeDescription`, `helpText` | `0x000adc10`, `0x000adc20` | verified | "Mission Specific (Briefing) Sound" |
| `setIndex`, `index` | `0x000adbf0` (slot 22), `0x000adc00` (slot 23) | verified | +0x98 |
| `play` | `0x000add70` (slot 24) | verified | 0 outside 0-4; GameOptions' briefing sound (+0x48 + index * 0xc) played (no owner) when its length is not 0 and the form's +0x3c is clear; the handle (+0x94) answered, the previous one when nothing played |
| (same) | | deviation | without a form it plays (the original reads through it) |
| `stop` | `0x000adc30` (slot 25) | verified | StopEvent(handle), handle 0, when there is one |
| `isPlaying` | `0x000adc60` (slot 26) | verified | IsEventPlaying(handle); false without one |
| loadProperties, saveProperties, initialize, release, render, update | `0x000c38f0`, `0x000c3900`, `0x000693b0`, `0x00069b70`, `0x001433e0`, `0x00011690` | verified | the bases', not overridden |

The briefing screen (unit G32's `MAMenuMissionBriefing`, MA 0x00087560,
0x000875a0, 0x00087710) now calls slots 22, 24 and 25 directly; its pending
stubs (MA_PENDING 0x000adbf0, 0x000add70, 0x000adc30) are deleted.

### MAComponentMsnMovie and MAComponentMsnImage

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentMsnMovie::MAComponentMsnMovie`, `create`, `~` | `0x000ade80 ctor`, `0x000adf90 Create` (0x98, the constructor inlined), `0x000ade00 dtor`, `0x000adeb0` | verified | DBNode flags \|= 0x11, no movie |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000addf0` (0x34ba28, id 0x0038457c), `0x000ade20`, `0x000ade30` | verified | |
| `initialize` | `0x000ae020 MAComponentMsnMovie::Initialize` | verified | GameOptions' briefing movie (+0x3c) loaded when its length is not 0 (MovieManager::Get(0), LoadDescriptor); false when it does not load |
| `release`, `update` | `0x00087ce0 MAComponentMovie::Release`, `0x00087d20 MAComponentMovie::Update` (shared slots) | verified | MAComponentMovie's bodies (`MAComponentMovie::releaseMovie`) |
| `render` | `0x000aded0 MAComponentMsnMovie::Render` | verified | MAComponent's; the outline (0x00 0xff 0xff 0xff) in edit mode; playing (slot 11) and not paused (slot 9): SetRect (12), Draw (22); no colour or blending set |
| loadProperties, saveProperties | `0x000aa2b0`, `0x000aa2c0` (MAComponentList's /OPT:ICF jumps to `0x000c38f0`, `0x000c3900`) | verified | MAComponent's |
| `MAComponentMsnImage::MAComponentMsnImage`, `create`, `~` | `0x000ae1f0 ctor`, `0x000ae350 Create` (0xa8), `0x000ae090 dtor`, `0x000ae250` | verified | colour 80 80 80 ff, alpha 0x80, DBNode flags \|= 0x11, grey rectangle on, type 0 |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000ae080` (0x34ba40, id 0x00384584), `0x000ae0e0`, `0x000ae0f0` | verified | |
| `loadProperties`, `saveProperties` | `0x000ae820`, `0x000ae510` | verified | "TextureColor" colour, "TextureAlpha", "MAMAImageType" int32; "GrayRectForNullTexture" read with a Variant bool default (moe's conversion gives 0, so a form without the key loses the rectangle, as MAComponentColorOverlay's "EnableFrame"), saved as an int32 |
| `initialize` | `0x000ae3b0 MAComponentMsnImage::Initialize` | verified | Renderer::GetChecked; type 1: GameOptions +0x30 (map image), else +0x24 (mission image); findTexture (slot 16) when the length is not 0, its answer ignored; true |
| (same) | | deviation | no renderer: no texture (the original calls through it) |
| `release` | `0x000ae0b0 MAComponentMsnImage::Release` | verified | texture slot 10 |
| `render` | `0x000ae270 MAComponentMsnImage::Render` (assembly) | verified | MAComponent's; texture: getSize (slot 3), DrawTexture(texture, {0, 0, w, h}, viewport, the colour's three bytes and the alpha's low byte, blending 1); none: DrawRect(viewport, 40 40 40 80, no material) when the grey rectangle is on |
| update | `0x0008b690` (shared) | verified | GoGuiComponent's |

### MAComponentStatSwipe

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentStatSwipe::MAComponentStatSwipe`, `create`, `~` | `0x000aebf0 ctor`, `0x000aef00 Create` (0xd4, the constructor inlined), `0x000aea60 dtor`, `0x000aec30` | verified | player 0, armour, to the right; DBNode flags \|= 0x11 |
| `runtimeClass`, `typeDescription` | `0x000aea50` (0x34ba58, id 0x0038458c), `0x000aeab0` | verified | "Sprite Swipe (Stat linked)"; help text MAComponentSprite's (0x000b0d90) |
| `loadProperties`, `saveProperties` | `0x000af2b0`, `0x000af040` | verified | "StatType", "SwipeType" int32, "PlayerID" uint32; then the sprite's |
| `initialize` | `0x000aea80 MAComponentStatSwipe::Initialize` (shared with SpriteStat) | verified | the sprite's, then the sprite paused (slot 4) |
| release, render | `0x000a7980` (a jump to `0x00087ce0` MAComponentMovie::Release), `0x000a7990` (a call of `0x000b1130` MAComponentSprite::Render, as a bool); both named MAComponentCycleSelectionSprite's, /OPT:ICF | verified | the sprite's; MAComponentSpriteStat's slot 7 is the same |
| `update`, `statValue` | `0x000aec50 MAComponentStatSwipe::Update` (assembly) | verified | the sprite's; with a sprite, a game (GameOptions +0x124), the local player (+0xc8) and its vehicle: size = width (slot 15) for swipes 0 and 1, else height (16); the statistic: armour IsKindOf(MAMech) location 0 cur * size / max (IMUL / IDIV, skipped for max 0), else +0x88 * size / +0x84; jump jets ftol(fuel / duration * size) (FDIV, FIMUL) unless the duration ordered-equals 0; heat ftol(size / max * (max > heat ? heat : max)) unless max equals 0; charged weapon percent(player +0xa8) * size / 100 (magic division, toward zero); then SetSourceRect (slot 13): right (0, 0, v, h), left (w - v - 1, 0, v, h), bottom (0, 0, w, v), top (0, h - v - 1, w, v), other (0, 0, w, h), the sprite's sizes read in the original's order |
| (same) | | deviation | a 'Mech without armour (MAMech pending) or a vehicle that is not an MAEntity reads 0; INT_MIN / -1 gives INT_MIN (a divide error in the original); the subtractions wrap |

### MAComponentSpriteStat

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentSpriteStat::MAComponentSpriteStat`, `create`, `~` | `0x000af740 ctor`, `0x000afa20 Create` (0x108), `0x000af480 dtor`, `0x000af7f0` | verified | DBNode flags \|= 0x11; player 0, armour, stage 0, no flash and no limits (lower 0, upper 1.0), stage times 0.5, 0.25, 0, 0.25, max 1.0, min 0.4f (0x3ecccccd), timer 0, flash alpha 1.0, test value 1.0, shown |
| `runtimeClass`, `typeDescription` | `0x000af470` (0x34ba70, id 0x00384594), `0x000af4c0` | verified | "Sprite (Stat linked)" |
| `loadProperties`, `saveProperties` | `0x000b0820`, `0x000b00c0` | verified | "StatType" int32, "PlayerID" uint32, "FlashComponent", "UseUpperLimit" int32, "FlashRangeUpperLimit" float, "UseLowerLimit", "FlashRangeLowerLimit", "MaxOpaqueAlpha", "MinOpaqueAlpha", "TimeAtFlashStage%d" 0-3 floats (sprintf'd keys); then the sprite's. The test value is not saved |
| `initialize` | `0x000aea80` (shared) | verified | |
| `render` | `0x000af4a0 MAComponentSpriteStat::Render` | verified | the sprite's when +0x104, else true |
| `update` | `0x000afa80 MAComponentSpriteStat::Update` (assembly) | verified | +0x104 = 1; the sprite's (false: 0, false); no sprite: 0; value -1.0f, frames (slot 17); the editor (form +0x3c): value = test value, frame ftol(frames * value); else (no game, player or vehicle: 0, true) by StatType: 0 armour ('Mech: frame cur * frames / max, value float(cur / max) with the hit points read again; other: value float(+0x88 / +0x84), frame ftol(frames * value)); 1 jump jets ('Mech with hit points: value float(fuel / duration) stored before duration is tested for ordered 0, frame ftol(frames * value)); 2 heat ('Mech with hit points: s = max * 1.2f unrounded, m = s > heat ? heat : s, unless s equals 0: value float(m / max), frame ftol(frames / s * m)); 3 weapon type (no loadout +0xbc: +0x104 = 0 and on; else the loadout's group of the selected class +0x104: frame +0x9c * 3 + +0xb0); 4 charged weapon (with hit points: value float(percent * 0.01f), frame ftol(frames * value)); 5 jump jets available (visible flag off, on when the loadout has a group of class 3; not visible: 0, true); 6 defense type (visible off; IsKindOf(MAMover) +0x1bc 1-4: frame type - 1, visible; not visible: 0, true); 7 barrels (0x000e6180's count < 2: visible off, 0, true; else visible, frame count - 2); the frame clamped to 0 .. frames - 1 (SETLE / DEC / AND, then JL), GotoFrame (slot 7), flash(value) |
| (same) | | deviation | the original reads +0xbc and +0x104 of any vehicle and +0x88 without a class test; OpenMA tests MACorporal / MAEntity (every vehicle is one); a 'Mech without armour (MAMech pending) reads a maximum of 0 |
| `flash` | `0x000af810` (named maybe_MAComponentSpriteStat::Helper_af810; assembly) | verified | x87 checked: the limits are ordered compares (`test ah,1/jz` for value >= lower, `test ah,0x41/jnp` for value <= upper); outside: stage 0, alpha ftol(max * 128.0f); inside: dt the double 0x00364600, FST float (the argument's slot) for the stages, the timer FADD float then FST float with the unrounded sum kept; stage 0 max, 1 cur - (max - min) / time1 * dtF (FSUBR), 2 min, 3 (max - min) / time3 * dtF + cur, each FSTP float; the clamp min-if-greater then max-if-smaller (`test ah,0x41/jnz`), FST float, FMUL 128.0f, ftol; then the unrounded sum against the stage's time (ordered greater): the next stage ((stage + 1) & 0x80000003 with the sign fix, i.e. % 4), skipping stages whose time ordered-equals 0.0f (at most four), the timer 0 |
| (same) | | deviation | a stage outside 0-3 (never set) reads no time (the original reads past the array) |

### MAComponentRHUD

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentRHUD::MAComponentRHUD`, `create`, `~` | `0x000b1f40 ctor`, `0x000b22c0 Create` (0xfc), `0x000b1e10 dtor`, `0x000b1fa0` | verified | player 0, no 'Mech, band alpha 0x80, 2 x 11 textures and the background none; DBNode flags \|= 0x10 only |
| `runtimeClass`, `typeDescription` | `0x000b1e00` (0x34baa0, id 0x003845a4), `0x000b1e90` | verified | "HUD: Right HUD"; the help text is GoGuiComponent's (slot 15 0x00069c50) |
| `loadProperties`, `saveProperties` | `0x000b25c0`, `0x000b23a0` | verified | "PlayerID" uint32, "BandAlpha" int32 |
| `initialize` | `0x000b2020 MAComponentRHUD::Initialize`, `0x000b2083` (its loop, seeded as a function) | verified | the base's; findMech; findTexture of "menus\\hud\\hudright\\hud-right_b0.tif", then for 0-10 "..._h%d.tif" into +0xc8 and "..._a%d.tif" into +0x9c; false at the first not found |
| (same) | | deviation | no renderer: false (the original calls through it) |
| `release` | `0x000b1e30 MAComponentRHUD::Release` | verified | per level the heat then the armour texture (slot 10), the background, +0x98 = 0, GoGuiComponent's |
| `findMech` | `0x000b1fc0` (named maybe_MAComponentRHUD::Helper_b1fc0) | verified | +0x98 = the local player's vehicle when in a game and IsKindOf(MAMech) |
| `render`, `heatLevel`, `armorLevel` | `0x000b2160 MAComponentRHUD::Render`, `0x000b2170` (its body, seeded as a function; assembly) | verified | MAComponent's; findMech; the background in 80 80 80 c0; with a 'Mech: heat level +0x59c / 10 (magic division) clamped 0-10, armour level cur * 10 / max (LEA / SHL, IDIV) clamped 0-10 (the hit points read up to four times); without: 4 and 9; the heat then the armour texture in 80 80 80 with the band alpha's low byte; each through MA 0x000c2e60 (unit G37) |
| (same) | | deviation | a 'Mech without armour (MAMech pending) or a maximum of 0 (a divide error in the original) gives armour level 0 |

### MAComponent3D

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponent3D::MAComponent3D`, `create`, `~` | `0x000b2bd0 ctor`, `0x000b2d00 Create` (0xc0), `0x000b2c90 dtor`, `0x000b2d60` | verified | no scene, model, camera; rotation 0; distance 20.0f (0x41a00000); +0xb0 = 1; DBNode flags \|= 0x11 |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000b2700` (0x34bab8, id 0x003845ac), `0x000b2710`, `0x000b2720` | verified | "3D Model Component", "Not yet fully functional." |
| `loadProperties`, `saveProperties` | `0x000b3100`, `0x000b32d0` | verified | "sModelName" string, "CamRotation" vec3, "CamDist" float |
| `initialize` | `0x000b2830 MAComponent3D::Initialize` (assembly) | verified | the base's; World::Get; a SceneMgr (0x3c bytes) on the World's renderer (+0x28, MA 0x000c6eb0); InitWithDummySDS (false: false); fog and shadows off; with a model name the World's ResourceCache (+0x58) InstantiateNode (none: false), position 0 (slot 12), rotation SetEuler(0, 0, 0) (slot 13), AddToScene(1, 1); CreateCamera, SetViewport(viewport), SetLens(0, 200, 64, 0), position (0, 0, -10) (slot 12), LookAt(0, 0, 0), SetVisible(1, 1), +0x16c = 1, AddToScene(1, 1); true |
| (same) | | deviation | no renderer: false; the scene gets the World's file manager (OpenMA's SceneMgr takes it; the original's uses the FileManager singleton); a World without its resource cache finds no model; a factory that made no camera leaves it unset |
| `release` | `0x000b2a20 MAComponent3D::Release` | verified | with a scene: the model's and the camera's DestroyTree (slot 4), the scene's destructor and delete |
| `render` | `0x000b2a90 MAComponent3D::Render` (assembly) | verified | MAComponent's; false without the camera or the scene; SetViewport; with a model, the camera at (0, 0, -CamDist) (FCHS, FSTP float) and the model's rotation SetPosDir(CamRotation, (0, 1, 0)) (MA 0x001f56e0); the renderer's Clear(2, 0, 1.0f, 0) (slot 21); the scene's Update(0) and Render; in edit mode the frame ff ff ff 80. OpenMA: its scene updates in drawn frames; only the frame driver ends the blending's game frame (App::gameFrame), so that update does not stop the World's nodes blending |
| (same) | | deviation | no renderer: no clear |

### MAComponentFrameRateGraph

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentFrameRateGraph::MAComponentFrameRateGraph`, `create`, `~` | `0x000b3cc0 ctor`, `0x000b3e10 Create` (0xc4), `0x000b3b60 dtor`, `0x000b3bf0` | verified | an empty deque; DBNode flags \|= 0x11; 50 ticks (0x32), interval 5 |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000b3440` (0x34bad0, id 0x003845b4), `0x000b3450`, `0x000b3460` | verified | "TESTING: Frame Rate Graph" |
| `loadProperties`, `saveProperties` | `0x000b3ec0`, `0x000b3d60` | verified | "DisplayTicks" uint32 |
| initialize | `0x0006af50` (GoGuiRootComponent::Initialize's body, shared) | verified | GoGuiComponent's |
| `release` | `0x000b3960 MAComponentFrameRateGraph::Release` | verified | the deque cleared when not empty (MA 0x00045ea0) |
| `update` | `0x000b3c10 MAComponentFrameRateGraph::Update` (assembly) | verified | x87: Timer::GetFPS(interval) FSTP float; when the timer's frame count (0x003645f4) % interval (DIV) is 0: push_front, then pop_back when the size reaches DisplayTicks (unsigned) |
| (same) | | deviation | an interval of 0 (never set) takes no sample (the original's DIV faults) |
| `render` | `0x000b3530 MAComponentFrameRateGraph::Render` (assembly) | verified | MAComponent's; edit mode: DrawRect(viewport, ff ff ff 80) only; x = DisplayTicks - size (unsigned); per sample, x += 2, from the second on a line (layer 3) from (x + pos, bottom - rate) to (x + prev, float(bottom) - previous rate), red 00 00 a0 ff (each FILD of the unsigned position with the 2^32 fix-up, FADD of float(x), FSTP float); the 30 line blue a0 00 00 ff from (x, bottom - 30) to (x + pos, bottom - 30); 16 ticks grey a0 a0 a0 ff every 10 pixels up from the bottom, 5 long every fifth, else 2 |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG36` | `0x00234e80`, `0x00234ea0`, `0x00234ec0`, `0x00234ee0`, `0x00234f00`, `0x00234f40`, `0x00234f60`, `0x00234f80`, `0x002350a0` (StaticInit_Register_*) | verified | the factories; the registration itself is the registry's (B01). G34's stand-in factories for these nine classes (G34Pending) are deleted |

### Helpers

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `stat_math::mul32`, `add32`, `sub32`, `div32` | the IMUL, LEA, ADD, SUB and CDQ / IDIV of 0x000aec50, 0x000afa80, 0x000b2170 | openma | 32-bit wraps; INT_MIN / -1 gives INT_MIN |
| `MACorporal::countSelectedBarrels` (unit G04's) | `0x000e6180` (assembly) | fixed | it returns the loadout's count (EAX, 0 without a loadout), which the stat sprite's "Number of Barrels" reads; G04's port returned nothing. Its G04 pending stub (MA 0x000c58f0) now answers 0 |

## Not ported

| MA | Why |
| --- | --- |
| `0x000adc80`, `0x000adc90`, `0x000ade60`, `0x000ade70`, `0x000ae1d0`, `0x000ae1e0`, `0x000aebd0`, `0x000aebe0`, `0x000af720`, `0x000af730`, `0x000b1f20`, `0x000b1f30`, `0x000b2c70`, `0x000b2c80`, `0x000b3bd0`, `0x000b3be0`, `0x000bca60`, `0x000bca70` | the secondary interfaces' slot 0 (the editor's +0xc and the destructor-only +0x10): thunks to the deleting destructor; the interfaces are omitted (PLAN 4.6) |
| `0x000bc7b0` | the editor's play-state choice list of DeclareAttributes (0x000bc8b0, editor only; "<none>", "Normal", "Pressed", "Focused", "Hot", "Disabled") |
| `0x000b34d0`, `0x000b38e0`, `0x000b39e0`, `0x000b3ac2` | STLport's deque (the iterator's operator-, the map's node allocation and set-up, the set-up's unwind handler): replaced by std::deque, whose order is the same |
| `0x000bc78b`, `0x000bc798` | not functions: NOP alignment bytes the analysis listed as bodies without a function |

## Names corrected (for `local/re/names/_merged.tsv`)

| MA | Was | Is |
| --- | --- | --- |
| `0x000adbf0` | maybe_MAComponentMsnSound::Slot22 | MAComponentMsnSound::SetIndex |
| `0x000adc00` | maybe_MAComponentMsnSound::Slot23 | MAComponentMsnSound::GetIndex |
| `0x000add70` | maybe_MAComponentMsnSound::Slot24 | MAComponentMsnSound::Play |
| `0x000adc30` | maybe_MAComponentMsnSound::Slot25 | MAComponentMsnSound::Stop |
| `0x000adc60` | maybe_MAComponentMsnSound::Slot26 | MAComponentMsnSound::IsPlaying |
| `0x000af810` | maybe_MAComponentSpriteStat::Helper_af810 | MAComponentSpriteStat::Flash |
| `0x000b1fc0` | maybe_MAComponentRHUD::Helper_b1fc0 | MAComponentRHUD::FindMech |
| `0x000b2083` | maybe_MAComponentRHUD::Helper_b2083 | (not a function: MAComponentRHUD::Initialize's loop) |
| `0x000b2170` | maybe_MAComponentRHUD::Helper_b2170 | (not a function: MAComponentRHUD::Render's body) |
| `0x000b34d0` | maybe_MAComponentFrameRateGraph::Helper_b34d0 | STLport deque<float>::iterator::operator- |
| `0x000b38e0` | maybe_MAComponentFrameRateGraph::Helper_b38e0 | STLport deque<float>::_M_create_nodes |
| `0x000b39e0` | maybe_MAComponentFrameRateGraph::Helper_b39e0 | STLport deque<float>::_M_initialize_map |
| `0x000bc7b0` | maybe_MAComponentSound::Helper_bc7b0 | MAComponentSound::AddPlayStateChoices (editor) |
| `0x000aea80` | MAComponentStatSwipe::Initialize | (confirmed; also MAComponentSpriteStat's slot 6) |
| `0x000c2e60` | maybe_MAComponentDamage::Helper_c2e60 | MAComponentDamage::DrawTexture (unit G37; the right HUD calls it) |
| `0x000c5180` | FUN_000c5180 | MAWeaponLoadout::GetSelectedGroup (unit G08) |
| `0x00109b00` | FUN_00109b00 | ChargedWeaponPercent (unit G08; the table 0x00388b38 by player slot) |

## Pending calls (unit G36Pending)

G05 (MAMech fields: the armour +0x1e4, the jump jets +0x50c and +0x514, the
heat +0x590 and +0x598, the heat percent +0x59c), G08 (the loadout's
selected group of a fire class MA 0x000c5180, the charged weapon percent MA
0x00109b00), G43 (MAWpnGrp +0x9c and +0xb0 "WpnUpgradeLevel") and G37
(MAComponentDamage's texture draw MA 0x000c2e60, which the right HUD draws
with). The rest is called directly: GameOptions, the players and their
vehicles (G03), MAEntity's hit points and MACorporal's loadout, selected
group and barrel count (G04), MechArmor and MAMover's defense type (G07),
ChatterBox (G30), the movies, the 2D layer and textures (E04, E06), the
scene manager, cameras and the resource cache (E07, E10, G27), the World
(G02).

## Missing

| MA | What porting it needs |
| --- | --- |
| (none) | |

## Summary

Rows: 77. Verified 63, fixed 1, deviation 12, inferred 0, open 0, openma 1. Missing: 0.
