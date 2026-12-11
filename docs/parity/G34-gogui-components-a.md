# Parity record: G34 (GoGui components A: the MA component bases and the controller monitor)

## Scope

Unit G34 of the port plan: the base of every MechAssault GoGui component
(`MAComponent`) and the nine component classes the menus and the HUD are
mostly built from (text, image, conditional image, powerup icon, masked
image, colour overlay, indicator bar, sprite, movie), the colour and
rectangle helpers they share, and the monitor the screens show while a
controller is unplugged.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/gui/MAComponent.h/.cpp` | 96 / 74 | P | 0x000c3880-0x000c3985, 0x001433e0, vtable 0x2f9898 |
| `src/game/gui/MAComponentDebugText.h/.cpp` | 204 / 338 | P | 0x0008c7e0-0x0008d69b (but 0x0008c8c0, 0x0008c810), 0x0008e0a0-0x0008ed51, vtable 0x2f1cf8 |
| `src/game/gui/MAComponentImage.h/.cpp` | 111 / 149 | P | 0x0008ed60-0x0008f4d7, 0x0008f990-0x0008ffc3, vtable 0x2f1ff0 |
| `src/game/gui/MAComponentConditionalImage.h/.cpp` | 62 / 55 | P | 0x000a66e0-0x000a6c90, vtable 0x2f4ee8 |
| `src/game/gui/MAComponentPowerupIcon.h/.cpp` | 118 / 149 | P | 0x000a4080-0x000a472a, 0x000a4ca0-0x000a534c, vtable 0x2f4a10 |
| `src/game/gui/MAComponentMaskedImage.h/.cpp` | 118 / 213 | P | 0x000c3d80-0x000c3de6, 0x000c3f70-0x000c46aa, 0x000c4a40-0x000c4f90, vtable 0x2f99c8 |
| `src/game/gui/MAComponentColorOverlay.h/.cpp` | 129 / 174 | P | 0x000a5350-0x000a53c6, 0x000a5590-0x000a58f6, 0x000a5ae0-0x000a66d7, 0x000c3a60, 0x00084eb0, vtable 0x2f4ad8 |
| `src/game/gui/MAComponentHealth.h/.cpp` | 136 / 205 | P | 0x0008b660-0x0008b6b6, 0x0008b830-0x0008bcc4, 0x0008be40-0x0008c7d0, vtable 0x2f1528 |
| `src/game/gui/MAComponentSprite.h/.cpp` | 116 / 148 | P | 0x000b0d70-0x000b0d96, 0x000b0f40-0x000b13fe, 0x000b1700-0x000b1df8, vtable 0x2f69a0 |
| `src/game/gui/MAComponentMovie.h/.cpp` | 102 / 123 | P | 0x00087cd0-0x00087d66, 0x00087f00-0x0008832e, 0x00088460 (cited), 0x000886e0-0x00088c88, vtable 0x2f11b0 |
| `src/game/gui/ComponentColor.h/.cpp` | 71 / 58 | P | 0x00087fd0, 0x00088460 (moe's), 0x0008c8c0, 0x0008f3e0, 0x000d4ef0 |
| `src/game/gui/ControllerMonitor.h/.cpp` | 138 / 286 | P | 0x000c39f0-0x000c3d79 (but 0x000c3a60) |
| `src/game/gui/RegisterG34.cpp`, `G34.regunit` | 46 / 1 | P | 0x00234780-0x00234813, 0x00234d20-0x00234d73, 0x00234f20-0x00234f33, 0x002351a0-0x002351d3 |
| `src/game/gui/G34Pending.h/.cpp` | 114 / 256 | O | the pending stubs (PLAN 4.7), with the stand-in factories of the component classes of units G35-G37 |
| `tests/game/gui/test_gui_components.cpp`, `GuiTestSupport.h` | 536 / 63 | O | unit tests |
| `tests/game/gui/test_retail_gui.cpp` | 201 | O | every retail `.ggf` component of these classes, gated on `OPENMA_GAME_DATA` |

Original address ranges (units.json): 0x87cd0-0x87d66, 0x87f00-0x8832e,
0x88460-0x88553, 0x886e0-0x88c88, 0x8b660-0x8b6b6, 0x8b830-0x8bcc4,
0x8be40-0x8c19a, 0x8c400-0x8cb62, 0x8ce60-0x8d69b, 0x8e0a0-0x8edb6,
0x8efa0-0x8f4d7, 0x8f990-0x8ffc3, 0xa4080-0xa4116, 0xa42d0-0xa472a,
0xa4ca0-0xa53c6, 0xa5590-0xa58f6, 0xa5ae0-0xa5f0c, 0xa61e0-0xa6726,
0xa67b0-0xa68d4, 0xa6960-0xa6a81, 0xa6b50-0xa6c90, 0xb0d70-0xb0d96,
0xb0f40-0xb13fe, 0xb1700-0xb1df8, 0xc3880-0xc38b6, 0xc38f0-0xc3de6,
0xc3f70-0xc46aa, 0xc4a40-0xc4f90, 0xd4ef0-0xd4f3f, 0x1433e0-0x1433e5 and the
static initialiser stubs; 184 functions (editor-layer functions excluded).

Classes (RuntimeClass, vtables 22 slots, 24 for DebugText): `MAComponent`
(0x2f9898, 0x94 bytes), `MAComponentDebugText` (0x2f1cf8, 0x118),
`MAComponentImage` (0x2f1ff0, 0xc4), `MAComponentConditionalImage`
(0x2f4ee8, 0xd0), `MAComponentPowerupIcon` (0x2f4a10, 0xd0),
`MAComponentMaskedImage` (0x2f99c8, 0xc8), `MAComponentColorOverlay`
(0x2f4ad8, 0xc0), `MAComponentHealth` (0x2f1528, 0xb8), `MAComponentSprite`
(0x2f69a0, 0xc8), `MAComponentMovie` (0x2f11b0, 0xc0); the controller
monitor (no vtable, 0x1c bytes). The secondary interfaces (+0xc, the
editor's attributes; +0x10, destructor only) are not ported (PLAN 4.6),
nor their thunks (two per class, listed under "Not ported").

How it was read: every function with REA's pseudocode; the assembly of the
functions that store or compare floats or whose arguments the pseudocode
lost: 0x00088030 (the movie's slots and their arguments), 0x0008c8c0,
0x000d4ef0, 0x0008c960, 0x0008d2f0 (the typing's time compare and store),
0x0008f070 (the texture size outputs and the clamp), 0x000a4330 (the
powerup alpha, its compare and ftol), 0x000a5670 and 0x000a5810 (the
overlay's ftol and material state), 0x000b1030 (the sprite's step test),
0x000c3f70, 0x000c4170 and 0x000c42a0 (the masked image's materials,
render state and stencil sequence), 0x0008ba20 and 0x0008b900 (the bar's
divisions), 0x000c3b00 (the message's swprintf arguments); the vtables
0x2f9898 and slots 13-15 of 0x2f99c8; BinkMovie's vtable 0x31adc8 (for the
movie slots' meanings with gameobj map 13); the constants 0x002e97f4
(1/255), 0x002e8518 (255.0f), 0x002eb7c0 (128.0f), 0x002e83ac (0.0f),
0x002e8db8 / 0x002e9558 (the doubles 0.0 / 1.0), 0x002f99b0 (0.99999f,
0x3f7ff972), 0x0034ffd0 ({1, 0, 0, 0}), 0x002e8393 (the empty string) as
bytes; the bytes at 0x0008b6a0 and 0x000a6710 (the two seeded "functions"
inside NOP padding). The callers of the controller monitor (0x000868d0,
0x00086350, 0x000862b0, 0x000961b0) and the briefing's use of the text's
+0xc1 (0x000877b0, 0x000876a0, 0x00087450) were read for the meanings only.

Colours. A component keeps a colour as four bytes in the original's memory
order (`Rgba8`); a Variant colour holds them as one 32-bit value, byte 0
low (0x00087fd0 / 0x00088460). The indicator bar serialises its colours as
uint32 values with byte 0 in bits 16-23 instead. The text colour goes to
the text writer as four floats, the packed value's top byte first
(0x0008c8c0).

Frame rate (PLAN 4.11): Update (slot 14) runs in game frames and Render
(slot 13) in drawn frames. Two Renders change state a game frame reads, and
OpenMA moves that part into the update: the text's typing "done" decision
(the typed prefix as long as the text; Update stops the typing sound on
it) and the powerup icon's query of the player (the icon index and the
time left, which clears the player's slot flag when the time is out). Both
run at the end of the update for a component the form draws
(`MAComponent::isDrawnByForm`: the component and its ancestors visible,
the form visible), as the original's Render would in the same frame (the
HUD's update and draw are adjacent in the frame). The bar's Render reads
the player's vehicle and changes only what it draws, so it stays in the
draw. The sprites and movies advance in Update and only draw in Render.
Nothing is blended: menus and the HUD show the last game frame's state.

x87: the unit has no function on the review list; the rows of the
functions with float stores say which were checked. Nothing depends on
FSIN/FCOS/FPATAN.

## Functions

### MAComponent

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponent::MAComponent`, `create` | `0x000c3930 MAComponent::ctor`, `0x000c3980 MAComponent::Create` (0x94 bytes) | verified | GoGuiComponent's, then component flags \|= 9 |
| `~MAComponent` | `0x000c3890 MAComponent::dtor`, `0x000c3960` (deleting) | verified | |
| `runtimeClass`, `staticClassId` | `0x000c3880 MAComponent::GetRuntimeClass` (descriptor 0x34bca0), id global 0x00384958 | verified | |
| `loadProperties`, `saveProperties` | `0x000c38f0 MAComponent::ReadAttributes`, `0x000c3900 MAComponent::WriteAttributes` | verified | jumps to GoGuiComponent's (0x0006aa10, 0x00069dd0) |
| `typeDescription` | `0x000c38b0 MAComponent::GetTypeName` | verified | "MA Base Component" |
| `render` | `0x001433e0 MAComponent::Render` | verified | `return true` (shared with other families) |
| `parentStateAllows` | `0x00087f50`, `0x0008eff0`, `0x000b0fa0`, `0x000c40f0` (each class's copy) | verified | 0: any; 4: parent state 3 or 2; else equal; the parent must be a GoGuiComponent (IsKindOf), else false |
| `formShowsOutlines`, `formFlag3c`, `isDrawnByForm` | the reads of the form's +0x40 bit 2 and +0x3c | openma | helpers; without a form OpenMA answers false (the original reads through it) |

### MAComponentDebugText

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentDebugText::MAComponentDebugText`, `create` | `0x0008d3d0 MAComponentDebugText::ctor`, `0x0008d5c0 Create` (0x118 bytes) | verified | text id 0xffffffff, SecondsPerChar -1 (0xbf800000), from id, six colours 0x80 x4 with alpha 1.0, shadow on; DBNode flags \|= 0x11 |
| `~MAComponentDebugText` | `0x0008d520 MAComponentDebugText::dtor`, `0x0008d620` (deleting) | deviation | the original frees only the wide text and the strings, leaking a writer Release did not free; the port frees it |
| `runtimeClass`, `staticClassId` | `0x0008c7e0 GetRuntimeClass` (0x34aef4), id 0x00383a80 | verified | |
| `typeDescription`, `helpText` | `0x0008c7f0`, `0x0008c800` | verified | "Text Component", "Resource text." |
| `loadProperties` | `0x0008e0a0 MAComponentDebugText::LoadProperties` | verified | key order and Variant types as listed in the header; FontTextID goes through slot 22 (SetText, which subclasses override); FontColor%d / FontAlpha%d for 0-5; each default the current value |
| `saveProperties` | `0x0008e770 MAComponentDebugText::WriteAttributes` | verified | same keys and types |
| `initialize` | `0x0008c960 MAComponentDebugText::Initialize` (assembly), `0x0007b3e0` (the World's +0x30, a shared getter) | verified | base; +0xb8 = 0, +0xc1 = 0; with a font path a writer (0x40 bytes) set up: font, its release, h/v justification, shadow byte, {1,0,0,0} (0x0034ffd0), (1, 2), blending 3 or 2; failure frees the writer, false |
| (same) | | deviation | a writer left by an earlier Initialize is freed first (the original leaks it) |
| `release` | `0x0008cb10 MAComponentDebugText::Release` | verified | sound stopped, writer freed, GoGuiComponent's |
| `render` | `0x0008cf50 MAComponentDebugText::Render`, `0x0008c8c0` | verified | outline 0xff x4 in edit mode; false without a writer; colour and alpha of the state; whole text (by id / wide / narrow widened; the narrow path's leading-digit count is unused) when done or -1; else the wcsncpy'd prefix; rect = viewport, clip = (0, 0, w, h) |
| (same) | | deviation | the "typing done" store moved to `decideTypingDone` (frame rate, above); a state outside 0-5 uses entry 0 (the original reads past the arrays; the dispatch never sets one); an empty narrow text counts as length 0 (the original's wcslen of a null source faults) |
| `update` | `0x0008d2f0 MAComponentDebugText::Update` (assembly) | verified | visible: -1 (bit compare) or skipped: done; else not done and fewer shown than the length: when the game time (double 0x364610) is ordered greater than the float time, one more, next = float(time + SecondsPerChar), on the first the sound restarted; the sound stopped unless visible and still typing |
| `decideTypingDone` | the end of `0x0008cf50` | deviation | frame-rate split: done = shown == wcslen(source), for a component the form draws, with a writer, still typing. It runs from Update, so a text that is drawn but not updated (visible, but it or an ancestor without the enabled flag 0x4) never decides it; the original's Render would, and since such a text shows no characters (Update types them), only an empty text would become done there |
| `setText`, `getText` | `0x0008d2b0 SetText` (slot 22), `0x0008d4f0 GetText` (slot 23) | verified | the id and a typing restart (the source flags untouched); the empty string 0x0052ab14 |
| `setTextW`, `setTextA` | `0x0008ced0`, `0x0008d640` | verified | wide: from-id off, wide on; narrow: from-id off, the wide flag left (so a wide text set before still counts) |
| `restartTyping`, `stopTypingSound`, `playTypingSound` | `0x0008ce60`, `0x0008c890`, `0x0008ce90` | fixed | unless skipped: done off, 0 shown, next = float(game time); StopEvent; PlayEvent(name, 0, 0) unless the name is empty or the form's +0x3c is set. +0xc4 holds the ChatterBox handle PlayEvent answers (MA 0x000d2060 returns PlayEventObject's handle; StopEvent takes it): the first port kept it as an EventInstance pointer, through stubs |
| `from`, `setFontPath`, `setStateColour`, `setJustification`, `setAllAlphas`, `setTypingDone` | the front end's casts and direct writes (+0x94, +0xde + 4s and +0xf8 + 4s, +0xd4/+0xd8, +0xf8..+0x10c, +0xc0; unit G32) | openma | the class test the front end's casts need (null for another class) and the field writes as members; `restartTyping` is public for the briefing (MA 0x0008ce60) |
| `isTypingDone`, `isTypingSkippedAndDone`, `textLength` | `0x0008c840`, `0x0008c860`, `0x0008d250` | verified | the narrow length is the string's byte count |

### MAComponentImage and MAComponentConditionalImage

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentImage::MAComponentImage`, `create`, `~` | `0x0008f1a0 ctor`, `0x0008f300 Create` (0xc4), `0x0008f290 dtor`, `0x0008f360` | verified | alpha 0x80, colour 80 80 80 ff, blending 2; flags \|= 0x11; the texture is released by Release only |
| `runtimeClass`, `typeDescription`, `helpText` | `0x0008ed60` (0x34af0c, id 0x00383a88), `0x0008eda0`, `0x0008edb0` | verified | |
| `loadProperties`, `saveProperties` | `0x0008f990`, `0x0008fd30` | verified | "AdditiveBlend" (default 0) sets blending 3 before "TextureBlending" is read with it as default; not saved |
| `initialize` | `0x0008efa0 MAComponentImage::Initialize` | verified | the renderer's findTexture (slot 16), its answer |
| (same) | | deviation | no renderer: false (the original calls through it) |
| `release` | `0x0008ed70 MAComponentImage::Release` | verified | texture slot 10, GoGuiComponent's |
| `render`, `sourceRect` | `0x0008f070 MAComponentImage::Render` (assembly) | verified | hidden by the parent state: true; texture getSize(w, h) (slot 3); whole texture when the source has no width or height, else each side min(source, texture) or 0 when not positive; colour with the alpha's low byte; DrawTexture(texture, src, viewport, colour, blending) |
| `update` | `0x0008b690` (shared) | verified | GoGuiComponent's, as a bool |
| `setTexture`, `parentStateShows` | `0x0008f380`, `0x0008eff0` | verified | |
| `MAComponentImage::from`, `setTextureName` | the front end's cast and its write of "TextureName" (+0x94; MA 0x00085280, unit G32) | openma | |
| `MAComponentConditionalImage::*` | `0x000a67d0 ctor`, `0x000a6840 Create` (0xd0), `0x000a66f0 dtor`, `0x000a6810`, `0x000a66e0` (0x34b938, id 0x00384210), `0x000a6710`, `0x000a6720`, `0x000a6b50`, `0x000a6960`, `0x000a6830 Render` | verified | player 0, +0xc8 0, zoomed only; PlayerID, ZoomOnlyDisplay then Image's; Render is the image's (no condition is tested) |

### MAComponentPowerupIcon

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentPowerupIcon::MAComponentPowerupIcon`, `create`, `~` | `0x000a45f0 ctor`, `0x000a46d0 Create` (0xd0), `0x000a4540 dtor`, `0x000a45d0` | verified | derives from MAComponent in the code (its descriptor's parent is MAComponentImage); alpha 1.0, blending 2, icon -1, fade 2.0 (0x40000000) |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000a4080` (0x34b908, id 0x00384200), `0x000a4100`, `0x000a4110` | verified | |
| `loadProperties`, `saveProperties` | `0x000a4ca0`, `0x000a5050` | verified | |
| `initialize` | `0x000a42d0` | verified | test image only with the form's +0x3c (the editor) |
| `release`, `setIcon` | `0x000a4090`, `0x000a40c0` | verified | the icon table's texture (with a reference) |
| `render` | `0x000a4330 MAComponentPowerupIcon::Render` (assembly) | verified | outline in edit mode; skipped only when the alpha is ordered equal to 0.0f (0x002e83ac; `test ah, 0x44 / jnp`); colour alpha ftol(alpha * 128.0f) (0x002eb7c0) |
| `update`, `refreshIcon` | `0x0008b690` (shared) and the game part of `0x000a4330` | deviation | frame-rate split: the icon change and alpha = float((time left / fade) * alpha) (FDIV, FMUL of the floats, FSTP) computed in the game frame for a component the form draws; `drawAlpha` is the original's Render local |

### MAComponentMaskedImage

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentMaskedImage::MAComponentMaskedImage`, `create`, `~` | `0x000c4580 ctor`, `0x000c4650 Create` (0xc8), `0x000c44c0 dtor`, `0x000c4560` | verified | the only class here that leaves the DBNode flags |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000c3d80` (0x34bcb8, id 0x00384960), `0x000c3dd0`, `0x000c3de0` | verified | |
| `loadProperties`, `saveProperties` | `0x000c4a40`, `0x000c4d40` | verified | |
| `initialize` | `0x000c3f70` (assembly) | verified | findTexture false: false; a texture: a type-1 material with it (flag 1), the old released; the mask likewise (flag 0) with mask \|= 0x10, bits \|= 0x100; the textures released |
| (same) | | deviation | no renderer, or a renderer that made no material (a test's), skips the calls through them |
| `release` | `0x000c3d90` | verified | mask material, then material (slot 14) |
| `render` | `0x000c42a0` (assembly) | verified | reference clamped: < 0 gives 0, > 0x3f7ff972 gives it (NaN kept); slots 28(1, ref), 24(3,1), 24(1,0), 24(2,0), 25(3,1), 27(2,2,0), 26(3,0), 26(1,2); the mask (UV 0-1, 80 80 80 ff); 25(3,1), 24(1,1), 26(3,2), 27(0,0,0), 26(1,4), 28(0,0); apply; the image; 25(3,0), 24(2,1) |
| `applyRenderState` | `0x000c4170` (assembly) | verified | x87: the opacity is n * (1/255f) unrounded, compared with the doubles 0.0 (`test ah,5 / jnp`) and 1.0 (`test ah,0x41 / jz`), stored as a float; 0xff gives 1.0000000591 > 1, so no opacity (MaterialRenderState::setAlpha would round first and accept it) |
| `parentStateShows` | `0x000c40f0` | verified | |

### MAComponentColorOverlay

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentColorOverlay::MAComponentColorOverlay`, `create`, `~` | `0x000a55b0 ctor`, `0x000a57b0 Create` (0xc0), `0x000a5360 dtor`, `0x000a5650` | verified | overlay 80 80 80 80 alpha 1.0, inset 5, thickness 1, frame 00 80 80 ff alpha 1.0, blending 1 |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000a5350` (0x34b920, id 0x00384208), `0x000a53b0`, `0x000a53c0` | verified | |
| `loadProperties`, `saveProperties` | `0x000a61e0`, `0x000a5ae0` | verified | "EnableFrame" defaults to a Variant bool, which the conversion table does not turn into an int32 (moe's Variant::ConvertFrom): a form without the key loses the frame; saved as int32 |
| `initialize` | `0x000a5810` (assembly) | verified | a solid material (type 0) with state mask \|= 0x21, bits = bits & ~0x202 \| 1; SetBlend on the material's state; x87: alpha byte ftol(alpha * 128.0f) for blending 2, else 0x80 |
| (same) | | deviation | the material's state is set only when the renderer made one (a test's renderer makes none) |
| `release` | `0x000a5380` | verified | material slot 14 |
| `render` | `0x000a5670` (assembly) | verified | blendings 1, 2: DrawRect plain; 3, 4: through the material; others none; frame inset on each side (32-bit wrap), alpha ftol(frame alpha * 128.0f), one-pixel frame for thickness 1, else the thick one |
| `overlayColour`, `setOverlayColour` | `0x000c3a60` (named MAComponent::Helper_c3a60), `0x00084eb0` (named MAFrontEnd::Helper_84eb0, unit G32's list) | verified | the colour; set: colour and alpha = float(byte 3 * 1/255f). 0x00084eb0 is ported here: see "Reassigned"; G32's `frontend::setOverlayColour` calls it |
| `MAComponentColorOverlay::from`, `setOverlay`, `setFrameEnabled`, `setFrameStyle`, `setBlending` | the front end's cast and its writes of the popups' overlays (+0x99..+0xb8; MA 0x000854c0, unit G32) | openma | |

### MAComponentHealth

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentHealth::MAComponentHealth`, `create`, `~` | `0x0008b850 ctor`, `0x0008b9c0 Create` (0xb8), `0x0008b670 dtor`, `0x0008b8e0` | verified | fill alpha 0x80, fill 00 40 80 ff, border ff x4 |
| `runtimeClass`, `typeDescription`, `helpText` | `0x0008b660` (0x34aedc, id 0x00383a78), `0x0008b6a0`, `0x0008b6b0` | verified | |
| `loadProperties`, `saveProperties`, `colourToUInt`, `colourFromUInt` | `0x0008c400`, `0x0008be40` | verified | the colours as uint32 (byte 0 in bits 16-23, alpha byte untouched); FillAlpha a uint8; the write order differs from the read order |
| `update` | `0x0008b690 MAComponentHealth::Update` | verified | the shared body |
| `render` | `0x0008bbf0` | verified | length = width or height; fill; horizontal: width = length; vertical: y += height - length, height = length; the alpha byte into both colours; border 2 px |
| `fill` | `0x0008ba20` (assembly) | verified | vehicle refreshed in a game; IsKindOf(MAMech) armour location 0 (IMUL / IDIV); else +0x88 / +0x84 (MAEntity's hit points); jump jets ftol(charge / capacity * len) unless capacity ordered-equals 0; heat ftol(len / a * (a > b ? b : a)) unless a equals 0; custom: unsigned DIV; 3-6: fillAmmo |
| (same) | | deviation | a vehicle that is not an MAEntity reads as 0 (none is); IDIV of INT_MIN by -1 gives INT_MIN (a divide error in the original) |
| `fillAmmo` | `0x0008b900` (assembly) | verified | IsKindOf(MACorporal), loadout (+0xbc), type = indicator - 3 |
| `MAComponentHealth::from`, `setCustomMax`, `setCustomValue` | the casts and the title's writes of +0xb0 and +0xb4 (MA 0x00087b30, 0x00087c10, unit G32) | openma | |

### MAComponentSprite and MAComponentMovie

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAComponentSprite::MAComponentSprite`, `create`, `~` | `0x000b1230 ctor`, `0x000b1380 Create` (0xc8), `0x000b1310 dtor`, `0x000b13e0` | verified | fixed frame -1, autoplay, blending 2 |
| (same) | | deviation | +0xb8 (frames advanced) starts at 0; the original leaves it unset until Update |
| `runtimeClass`, `typeDescription`, `helpText` | `0x000b0d70` (0x34ba88, id 0x0038459c), `0x000b0d80`, `0x000b0d90` | verified | |
| `loadProperties`, `saveProperties` | `0x000b1700`, `0x000b1b10` | verified | |
| `initialize` | `0x000b0f40` | verified | descriptor loaded; paused (slot 4) unless autoplay |
| `release` | `0x00087ce0` (the movie's Release, shared) | verified | |
| `render`, `showsNow` | `0x000b1130`, `0x000b0fa0` | verified | a fixed frame always shows |
| `update` | `0x000b1030` (assembly) | verified | fixed frame: GotoFrame, done; else Update (slot 20), or while paused with > 1 frames: step when float(duration) / frames is ordered less than Clock::Seconds() - float(last) (`test ah,5 / jp`), GotoFrame((cur + 1) % n), last = float(Clock::Seconds()); frames advanced over the wrap. Clock::Seconds is the real clock (`realClockSeconds`) |
| `MAComponentMovie::MAComponentMovie`, `create`, `~` | `0x00088150 ctor`, `0x000882b0 Create` (0xc0), `0x00088230 dtor`, `0x00088310` | verified | the target string starts as "" (0x002e8393) |
| `runtimeClass`, `typeDescription`, `helpText` | `0x00087cd0` (0x34aea0, id 0x00383920), `0x00087d50`, `0x00087d60` | verified | |
| `loadProperties`, `saveProperties` | `0x000886e0`, `0x00088a40` | verified | |
| `initialize`, `update` | `0x00087f00`, `0x00087d20` | verified | |
| `release`, `releaseMovie` | `0x00087ce0 MAComponentMovie::Release` | verified | slot 2 (Unload), slot 0 (deleting destructor) |
| `render`, `parentStateShows` | `0x00088030` (assembly), `0x00087f50` | verified | outline; IsPlaying (slot 11) and not IsPaused (slot 9): SetRect(x, y, w, h) (12), SetColor (14), the blending (21), Draw (22) |

### Colour helpers

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `colourVariant` | `0x00087fd0` (named MAComponentMovie::Helper_87fd0) | verified | a Variant colour of the four bytes |
| `variantColour` | `0x00088460 Variant::AsColour` (named MAComponentMovie::Helper_88460) | verified | moe's `Variant::asColour` ports it (foundation; a non-colour gives 0 where the original recurses without end) |
| `variantRect`, `rectVariant` | `0x0008f3e0` (named MAComponentImage::Helper_8f3e0; OpenMA: Variant::AsRect) | verified | |
| (same) | | deviation | a non-rect gives the empty rectangle (the original converts to None and recurses without end) |
| `ColorF::fromPacked` | `0x0008c8c0 ColorF::FromPackedRGBA` (assembly) | verified | x87: FILD of each byte (the unsigned fix-up never applies), FMUL 1/255f, FSTP |
| `ColorF::toPacked` | `0x000d4ef0 ColorF::ToPackedARGB` (assembly) | verified | ftol(v * 255.0f) for each, shifted and OR'd unmasked |

### The controller monitor

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ControllerMonitor::ControllerMonitor`, `instance` | `0x000c3a90` (named MAComponent::Helper_c3a90), the global 0x00383900 | verified | +0x00..+0x0c zero; the singleton |
| (same) | | deviation | the connected flags start false (the original leaves them unset; attach sets them first) |
| `networkCheck`, `setNetworkCheck` | the byte 0x0038495d (written by 0x000862b0, G32, and 0x000961b0, G38) | openma | accessors for the units that write it |
| `hasForm` | `0x000c39f0` | verified | |
| `clearForm` | `0x000119d0` (an /OPT:ICF `*this = 0`, filed with unit G01 as the STL's) | verified | the form forgotten; MAGoGuiDispatch (unit G32) calls it |
| `attach` | `0x000c3d20` | verified | network: all connected, then checkActivePorts; findLostPort; root's first child visited, walk(its sibling), walk(its child) |
| (same) | | deviation | a form without a root walks nothing (the original reads through it) |
| `update` | `0x000c3cb0` | verified | |
| `findLostPort` | `0x000c3a00` | verified | |
| `checkActivePorts` | `0x000c3ab0 Controllers::CheckActivePorts` | verified | the mask 0x0034e19c; Input::IsDeviceConnected(i + 1) |
| `checkLocalPlayers` | `0x000c3b70 Controllers::CheckLocalPlayers` | verified | single player: START (channel 4) released after the previous stamp (0x0035662c) marks it back |
| (same) | | deviation | without an input layer nothing is connected; a device the table lacks counts as START not released |
| `updateText`, `formatWithInt` | `0x000c3b00` (assembly), `0x001d10ba swprintf` (replaced) | verified | text 0x7d65 in multiplayer or for a network check, else 0x7d64, formatted with the port |
| (same) | | deviation | no text component: nothing (the original writes through null); the swprintf replacement handles one int conversion (d, i, u, x, X with flags and width) |
| `visit` | `0x000c3c00` | verified | RuntimeObj::IsClass(MAComponentDebugText) (exact): tab 1 kept, tab 2 kept and written; others: tab 3 shown for a local check, hidden for a network one; network and tab 4 and IsKindOf(ColorOverlay): its colour with alpha 0xff |
| `walk` | `0x000c3cf0` | verified | down the child chain, each node visited, then the sibling walked (not pre-order) |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG34` | `0x00234780`, `0x002347c0`, `0x002347e0`, `0x00234800`, `0x00234d20`, `0x00234d40`, `0x00234d60`, `0x00234f20`, `0x002351a0`, `0x002351c0` (StaticInit_Register_*) | verified | the factories; the registration itself is the registry's (B01) |

## Not ported

| MA | Why |
| --- | --- |
| `0x00088210`, `0x00088220`, `0x0008b830`, `0x0008b840`, `0x0008d500`, `0x0008d510`, `0x0008f270`, `0x0008f280`, `0x000a45b0`, `0x000a45c0`, `0x000a5590`, `0x000a55a0`, `0x000a67b0`, `0x000a67c0`, `0x000b12f0`, `0x000b1300`, `0x000c3910`, `0x000c3920`, `0x000c4540`, `0x000c4550` | the secondary interfaces' slot 0 (the editor's +0xc and the destructor-only +0x10): thunks to the deleting destructor; the interfaces are omitted (PLAN 4.6) |
| `0x0008c810` | the editor's text-id choice callback of DeclareAttributes (0x0008cb70, editor only) |
| `0x0008b6ad`, `0x000a671e` | not functions: NOP alignment bytes the analysis seeded as functions |

## Reassigned

| MA | Was | Is | Why |
| --- | --- | --- | --- |
| `0x00084eb0` | maybe_MAFrontEnd::Helper_84eb0 (unit G32) | MAComponentColorOverlay::SetOverlayColor (G34) | its this is a colour overlay (+0x99..+0xa0); its only caller is the controller monitor's visitor (0x000c3c00). Ported here; G32 should not port it |

## Names corrected (for `local/re/names/_merged.tsv`)

| MA | Was | Is |
| --- | --- | --- |
| `0x00087f50` | maybe_MAComponentMovie::Helper_87f50 | MAComponentMovie::ParentStateShows |
| `0x00087fd0` | maybe_MAComponentMovie::Helper_87fd0 | Variant::MakeColour |
| `0x00088460` | maybe_MAComponentMovie::Helper_88460 | Variant::AsColour |
| `0x0008b900` | maybe_MAComponentHealth::Helper_8b900 | MAComponentHealth::FillAmmo |
| `0x0008ba20` | maybe_MAComponentHealth::Helper_8ba20 | MAComponentHealth::Fill |
| `0x0008c840` | maybe_MAComponentDebugText::Helper_8c840 | MAComponentDebugText::IsTypingDone |
| `0x0008c860` | maybe_MAComponentDebugText::Helper_8c860 | MAComponentDebugText::IsTypingSkippedAndDone |
| `0x0008c890` | maybe_MAComponentDebugText::Helper_8c890 | MAComponentDebugText::StopTypingSound |
| `0x0008ce60` | maybe_MAComponentDebugText::Helper_8ce60 | MAComponentDebugText::RestartTyping |
| `0x0008ce90` | maybe_MAComponentDebugText::Helper_8ce90 | MAComponentDebugText::PlayTypingSound |
| `0x0008d250` | maybe_MAComponentDebugText::Helper_8d250 | MAComponentDebugText::GetTextLength |
| `0x0008eff0` | maybe_MAComponentImage::Helper_8eff0 | MAComponentImage::ParentStateShows |
| `0x0008f3e0` | maybe_MAComponentImage::Helper_8f3e0 | Variant::AsRect |
| `0x000a40c0` | maybe_MAComponentPowerupIcon::Helper_a40c0 | MAComponentPowerupIcon::SetIcon |
| `0x000b0fa0` | maybe_MAComponentSprite::Helper_b0fa0 | MAComponentSprite::ShowsNow |
| `0x000c39f0` | maybe_MAComponent::Helper_c39f0 | ControllerMonitor::HasForm |
| `0x000c3a00` | maybe_MAComponent::Helper_c3a00 | ControllerMonitor::FindLostPort |
| `0x000c3a60` | maybe_MAComponent::Helper_c3a60 | MAComponentColorOverlay::GetOverlayColor |
| `0x000c3a90` | maybe_MAComponent::Helper_c3a90 | ControllerMonitor::ControllerMonitor |
| `0x000c3ab0` | Controllers::CheckActivePorts | ControllerMonitor::CheckActivePorts |
| `0x000c3b00` | maybe_MAComponent::Helper_c3b00 | ControllerMonitor::UpdateText |
| `0x000c3b70` | Controllers::CheckLocalPlayers | ControllerMonitor::CheckLocalPlayers |
| `0x000c3c00` | maybe_MAComponent::Helper_c3c00 | ControllerMonitor::Visit |
| `0x000c3cb0` | maybe_MAComponent::Helper_c3cb0 | ControllerMonitor::Update |
| `0x000c3cf0` | maybe_MAComponent::Helper_c3cf0 | ControllerMonitor::Walk |
| `0x000c3d20` | maybe_MAComponent::Helper_c3d20 | ControllerMonitor::Attach |
| `0x000c40f0` | maybe_MAComponentMaskedImage::Helper_c40f0 | MAComponentMaskedImage::ParentStateShows |
| `0x000c4170` | maybe_MAComponentMaskedImage::Helper_c4170 | MAComponentMaskedImage::ApplyRenderState |
| `0x0008ced0`, `0x0008d640` | maybe_MAComponentDebugText::SetTextW / SetTextA | (confirmed) |
| `0x00084eb0` | maybe_MAFrontEnd::Helper_84eb0 | MAComponentColorOverlay::SetOverlayColor |

## Pending calls (unit G34Pending)

G05 (MAMech fields: the armour pointer +0x1e4, the jump jets and the heat),
G08 (the weapon loadout's ammunition), G21 (the powerup icons), G41 (the
active port mask), and the create functions of the 30 component classes of
units G35 (MAComponentCheck, Cycle, CycleArrow, CycleMechs, CycleMission,
CycleSelectionMovie/Sprite/Text, List, MechSelectionProfile, Slider,
SliderArrow), G36 (MAComponent3D, FrameRateGraph, MsnImage, MsnMovie,
MsnSound, RHUD, Sound, SpriteStat, StatSwipe) and G37 (MAComponentCompass,
Damage, Directicator, HUDArrow, Link, Radar, StatText,
TargetingModeIndicator, Wep). The forms hold them (105 MAComponentSound in
the retail `.ggf` files, the main menu's among them) and a stream with a
class the registry cannot make loads nothing (MA 0x0002c1f0), so until
those units land each is registered with a stub factory that makes its
nearest ancestor ported here (MAComponent, MAComponentDebugText,
MAComponentSprite, MAComponentMaskedImage or MAComponentMovie, from the
class table's parents; plain MAComponent for StatText, Wep and
CycleSelectionText, whose words the class computes: a stand-in text would
draw the string table's entry for their FontTextID, "NULL" for the HUD's
ammunition count): the form loads, and those components load the attributes
they share and draw as their ancestor does. The unit that ports a
class deletes its stub and its line in `registerPendingComponentClasses`
(unit G35 has: its twelve classes are made as their own). Since the stub sweep after wave 3 the 2D layer, the text
writer, fonts, text and movies (E06, with `Sprite2DMgr::get` for G01's
SpriteBatch::Get), the players, the local players' inputs and GameOptions
(G03), MechArmor (G07), ChatterBox (G30) and the render state (E05) are
called directly; the movies through `engine::Movie`'s slots (BinkMovie's
vtable 0x31adc8, SpriteMovie's 0x31aec8).

## Missing

| MA | What porting it needs |
| --- | --- |
| (none) | |

## Summary

Rows: 108. Verified 86, fixed 1, deviation 15, inferred 0, open 0, openma 6. Missing: 0.
