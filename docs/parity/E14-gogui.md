# Parity record: E14 (GoGui framework: the menu stack, forms, screens, components)

## Scope

Unit E14 of the port plan: the engine's GoGui framework, which the front
end, the in-game menus and the HUD are built on. The menu stack
(`GoGuiManager`), one screen (`GoGuiDispatch`, the base of MAGoGuiDispatch
and every menu of units G32-G39), one loaded `.ggf` form (`GoGuiForm`, a
DBNode database of unit E01) and the widgets (`GoGuiComponent`, the base of
every MAComponent class, and `GoGuiRootComponent`, the root of every form).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/gogui/GoGuiManager.h/.cpp` | 100 / 138 | P | 0x00068210-0x00068265, 0x00068400-0x0006875e, vtable 0x2ed014 |
| `src/engine/gogui/GoGuiDispatch.h/.cpp` | 185 / 248 | P | 0x00068cb0-0x00068dea, 0x00068e30-0x000690a3, 0x00069240-0x00069378, 0x000693c0-0x000694b6, vtable 0x2ed078 |
| `src/engine/gogui/GoGuiForm.h/.cpp` | 115 / 207 | P | 0x00068760-0x00068c68, vtable 0x2ed020 |
| `src/engine/gogui/GoGuiComponent.h/.cpp` | 220 / 254 | P | 0x00069380-0x00069d8c, 0x00069dd0-0x0006a238, 0x0006aa10-0x0006af0c, vtable 0x2ed330 |
| `src/engine/gogui/GoGuiRootComponent.h/.cpp` | 66 / 68 | P | 0x0006af10-0x0006af65, 0x0006b050-0x0006b16a, 0x0006b260-0x0006b4be, 0x0006b5b0-0x0006b854, vtable 0x2ed460 |
| `src/engine/gogui/RegisterE14.cpp`, `E14.regunit` | 22 / 1 | P | 0x002345c0-0x00234612 |
| `tests/engine/gogui/test_gogui_{component,form,dispatch,manager}.cpp`, `GoGuiTestSupport.h` | 1293 | O | unit tests |
| `tests/engine/gogui/test_retail_gogui.cpp` | 180 | O | every retail `.ggf` into components, gated on `OPENMA_GAME_DATA` |

Original address ranges (units.json): 0x681d0-0x69842, 0x699ee-0x6a239,
0x6aa10-0x6af65, 0x6b050-0x6b16a, 0x6b260-0x6b4bf, 0x6b5b0-0x6b855,
0x2345c0-0x234613; 92 functions.

Classes: `GoGuiManager` (vtable 0x2ed014, 3 slots, 0x1c bytes),
`GoGuiDispatch` (RT, 0x2ed078, 18 slots, 0x20 bytes), `GoGuiForm`
(0x2ed020, 12 slots, 0x94 bytes, a DBNodeDB), `GoGuiComponent` (RT,
0x2ed330, 22 slots, 0x94 bytes, a DBNode) and `GoGuiRootComponent` (RT,
0x2ed460, 22 slots, 0xa8 bytes). The secondary interfaces of the two
component classes (+0xc: the editor's DeclareAttributes / SetAttribute /
GetAttribute, MA 0x00069850, 0x0006a4a0, 0x0006a690, 0x0006af70,
0x0006b4c0, 0x0006b170; +0x10: destructor only) are not ported (PLAN 4.6;
units.json lists them as not ported, editor-only).

How it was read: every function with REA's pseudocode; the assembly of the
x87 review function (0x000688e0), of every function storing or comparing
floats (0x00068b60, 0x00068ee0, 0x000694c0, 0x00069530, 0x000696b0,
0x00069720, 0x000699f0, 0x000689d0) and of the functions whose register
arguments the pseudocode lost (0x00068ce0, 0x00068d50, 0x00068d80,
0x00068b00, 0x00068c00, 0x000688a0, 0x000685e0, 0x00068210); the vtables
0x2ed014, 0x2ed020, 0x2ed078, 0x2ed31c-0x2ed388 and 0x2ed448-0x2ed4b8, the
shared stubs they hold (0x002134c0 `mov al, 1; ret 8`, 0x001a9f80
`xor eax, eax; ret 4`, 0x00011b30, 0x00011b40, 0x000117e0, 0x00011690,
0x00071750), the jump table of 0x00069530 and the constants 0x00346534,
0x002e9e64, 0x002e98bc as bytes. MAGoGuiDispatch's users (0x000867a0
LoadForm, 0x00086960 Open, 0x00086550, 0x00086570, 0x000865a0, 0x000869f0)
and MAFrontEndManager's slot 1 (0x000813f0) were read for the slot
meanings and the form flags only.

Names corrected (for `local/re/names/_merged.tsv`):

| MA | Was | Is | Why |
| --- | --- | --- | --- |
| `0x00068c00` | maybe_GoGuiDispatch::SetFormsActive | GoGuiForm::SetVisible | a form method (+0x40 flags, +0x2c root); clears bit 0, which MAGoGuiDispatch::RenderForm tests |
| `0x00068c70` | maybe_GoGuiDispatch::FindComponentByTabId | GoGuiForm::FindComponentByRefId | a form method; compares +0x6c, "ref_id" |
| `0x00069020` | GoGuiDispatch::AddForm | GoGuiDispatch::RemoveForm | erases the form from the list (MAGoGuiDispatch::Open uses it to take the background form off the list LoadForm added it to) |
| `0x00069330` | maybe_GoGuiDispatch::AttachForm | GoGuiDispatch::AddForm | sets the form's dispatch and appends it |
| `0x00069270` | GoGuiDispatch::FreeOnClose | GoGuiDispatch::KeepOnBackStack | SwitchTo pushes the screen's class id on the back stack when it answers true |
| `0x00069720` | maybe_GoGuiComponent::Slot12 | GoGuiComponent::HitTest | returns 0 / 1 / handle 2-9 for a point |
| `0x00069a40`, `0x00069a80` | maybe_GoGuiComponent::BroadcastSlot19 / 20 | GoGuiComponent::OnFocus / OnUnfocus | SetFocus calls them on the new and the old focus |
| `0x00069ac0` | GoGuiComponent::OnParentStateChanged | GoGuiComponent::OnStateChanged | SetState (0x00069510) calls it on the component itself; the base passes it to the listeners |
| `0x000694c0` | GoGuiComponent::ResetPosition | GoGuiComponent::SetCenter | the viewport moved to centre the point |
| `0x00069dd0`, `0x0006b260` | ...::WriteAttributes | ...::SaveProperties | RT slot 5 (DBNode's SaveProperties) |
| `0x000681d0` | FUN_000681d0 | TerrainVertexShader::SetColor | see "Reassigned" |
| `0x00068770`, `0x00068790`, `0x000687b0`, `0x000687e0`, `0x00068820`, `0x00068850`, `0x000688e0` | FUN_ | GoGuiForm visitors: VisibleFilter, EnabledFilter, UpdateVisitor, RenderVisitor, UnfocusVisitor, RefIdVisitor, DirectionVisitor | the tree walks' callbacks |
| `0x000688a0`, `0x00068b00`, `0x00068b30`, `0x00068b60` | FUN_ | GoGuiForm::FindFirstButton, Render, Update, FindComponentInDirection | |
| `0x00068dd0` | FUN_ | GoGuiDispatch::DestroyBackgroundForm | |
| `0x00069380`, `0x00069500`, `0x00069510`, `0x00069530`, `0x000696b0`, `0x00069b10`, `0x00069d70` | FUN_ | GoGuiComponent::SetButton, ClearFocused, SetState, GetHandlePoint, GetHandleRect, RemoveListener, AddListener | |
| `0x000684e0`, `0x00068880` | FUN_ | GoGuiManager / GoGuiForm scalar deleting destructors | |

Frame rate (PLAN 4.11): the framework already keeps the update and the
drawing apart: GoGuiDispatch::process / update (slots 4, 5), GoGuiForm::update
(slot 9) and GoGuiComponent::update (slot 14) run in game frames;
GoGuiDispatch::render / renderUnderlay (slots 6, 7), GoGuiForm::render
(slot 10) and GoGuiComponent::render (slot 13) in drawn frames. Nothing is
blended: menus and the HUD show the last game frame's state. No call was
split.

x87: one function on the review list (0x000688e0) and five more that do
float arithmetic; the rows say which stores were checked. FCOS is involved
in one comparison (the d-pad cone): ulp-level until hardware reference data
exists (the cosine of 0.34906584f compared with a float projection; only a
projection within one double ulp of it could differ).

## Functions

### GoGuiManager

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `GoGuiManager::GoGuiManager`, `~GoGuiManager`, `instance` | `0x00068400 GoGuiManager::ctor`, `0x00068470 GoGuiManager::dtor`, `0x000684e0` (deleting), the global 0x003684d8 | verified | no current screen, no pop pending, no screens, an empty list; the instance set; the destructor destroys every screen, clears the instance and frees the list and the vector |
| `start`, `canSwitch` | slot 1 `0x000117e0`, slot 2 `0x002134c0` | verified | a no-op (MAFrontEndManager opens the first menu there, 0x000813f0) and `return true` |
| `findOrCreateDispatch` | `0x00068530 GoGuiManager::FindOrCreateDispatch`, `0x0001d230` (moe), `0x00068270` (vector insert, STL) | verified | the list searched by slot 2 (class id); else the registry's object, the manager set at +0x18, appended |
| (same) | | deviation | the original asks IsKindOf(GoGuiDispatch) and ignores the answer (a command naming a non-screen class would fault); the port refuses and logs it. No retail command names one |
| `pushBackStack` | `0x00068500 GoGuiManager::PushBackStack` (classified STL: the list's push_back) | verified | |
| `switchTo` | `0x000685e0 GoGuiManager::SwitchTo` (assembly), `0x0002ed20` (the list's push_back, ICF-shared) | verified | find or make (false when none); the current one: true; slot 2 must agree; old: Close (slot 14), then its class id pushed when slot 17 answers true; new current, Open (slot 13); true |
| `requestPop` | `0x00068660 GoGuiManager::RequestPop` | verified | the top's screen must be makeable; then the pending flag |
| `popBackStack` | `0x00068690 GoGuiManager::PopBackStack` | verified | the flag cleared first; empty: false; the top's screen and slot 2; Close the current (not pushed), Open the top's (even when it is the current one), pop; true |
| `handleCommand` | `0x00068710 GoGuiManager::HandleCommand` | verified | 0-5: true; anything else (6 included, which no class has) SwitchTo |
| `processPendingPop` | `0x00068750 GoGuiManager::ProcessPendingPop` | verified | always true |
| `destroyAllDispatches` | `0x00068210 GoGuiManager::DestroyAllDispatches` (assembly) | verified | slot 3 with 1 on each in list order, the list emptied, no current, then a tail jump to 0x00068dd0; the back stack stays |

### GoGuiDispatch

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `GoGuiDispatch::GoGuiDispatch`, `create` | `0x00069240 GoGuiDispatch::ctor`, `0x000692d0 GoGuiDispatch::Create` | verified | 0x20 bytes: forms, focus, pressed, manager 0, +0x1c (background) 0, +0x1d (keep on back stack) 1 |
| `~GoGuiDispatch` | `0x00069280 GoGuiDispatch::dtor`, `0x00069310` (deleting) | verified | the list emptied, focus and pressed cleared, the vector freed; the forms are not destroyed |
| `runtimeClass`, `staticClassId` | `0x00068cb0 GoGuiDispatch::GetRuntimeClass` (descriptor 0x346538), id global 0x003684ec | verified | |
| `process`, `render` | `0x00068cd0 GoGuiDispatch::Process`, `0x00068cc0 GoGuiDispatch::Render` | verified | jumps to slots 5 and 7 |
| `update` | `0x00068e30 GoGuiDispatch::Update` | verified | the background form's slot 15 when +0x1c and the global are set (answer ignored); each form's slot 15, the first non-zero answer returned; the list's end read each time round |
| `renderUnderlay` | `0x00068df0 GoGuiDispatch::RenderUnderlay` | verified | the same with slot 16 |
| `description` | `0x00068dc0 GoGuiDispatch::GetDescription` | verified | "Generic Dispatch" |
| `notifyCommand`, `onNavigate`, `onAccept`, `onFocusChanged`, `open`, `close`, `updateForm`, `renderForm` | slots 9-16: `0x00011b40`, `0x00011b40`, `0x00011b30`, `0x00011b40`, `0x000117e0`, `0x000117e0`, `0x001a9f80`, `0x00011b30` | verified | no-ops and `return 0`; the argument shapes from MAGoGuiDispatch's calls (slot 9 (kind, component), slot 10 (direction, 0)) |
| `keepOnBackStack` | `0x00069270 GoGuiDispatch::KeepOnBackStack` | verified | +0x1d |
| `setFocus` | `0x00068ce0 GoGuiDispatch::SetFocus` (assembly) | verified | the same component: focused again (SetState 3) only when its state is not 3; else old: SetState 1, slot 20 (arg); new: SetState 3, slot 19 (arg); slot 12 (old focus read again, new); the focus moves |
| `clearPressed`, `setPressed` | `0x00068d50 GoGuiDispatch::ClearPressed`, `0x00068d80 GoGuiDispatch::SetPressed` (assembly) | verified | pressed back to 3 when focused, else 1; press: SetFocus(c, 0), SetState 2 |
| (same) | | deviation | `setPressed(nullptr)` returns false (the original makes the null component's state 2 and faults) |
| `focusFirstComponent` | `0x00068e70 GoGuiDispatch::FocusFirstComponent` | verified | forms with flags 1 and 2; the form's first button (0x000688a0) must be visible, a button and not state 5; SetFocus(c, 0) |
| `findComponentInDirection` | `0x00068ee0 GoGuiDispatch::FindComponentInDirection` (assembly) | verified | x87: the distance `SqrtClamped(float((dz*dz + dy*dy) + dx*dx))` of the second centre minus the first, the sum stored as the float argument, the result stored to the float local; later hits replace only when ordered less (`test ah, 5 / jp`). Both centres come from GetCenter, whose one static vector (0x00368500) both calls return: the differences are read after the second call and are 0, so every distance is 0 and the first visible, enabled form with a hit wins (a later form's nearer hit never replaces it). Kept |
| `addForm`, `removeForm`, `removeAllForms` | `0x00069330 GoGuiDispatch::AddForm`, `0x00069020 GoGuiDispatch::RemoveForm`, `0x00069070 GoGuiDispatch::RemoveAllForms`, `0x000690b0` (vector insert, STL) | verified | add sets the form's +0x44; remove erases the first entry, shifting the rest; remove-all also clears focus and pressed |
| `enumSystemCommands` | `0x000693c0 GoGuiDispatch::EnumSystemCommands` | verified | the seven names and values through the editor builder's slot 2; the port hands them to a callback. Only the editor (0x00069850) calls it |
| `enumDispatchClasses` | `0x00069440 GoGuiDispatch::EnumDispatchClasses`, `0x0001d100` (moe), `0x0001cfd0 RuntimeObj::IsClass` (moe) | deviation | newest registered first (the registry's slot order), IsKindOf(GoGuiDispatch) and not the class itself, (description, id). The original makes an object of every RuntimeClass and frees it without its destructor; the port asks only classes whose factory is ported and destroys the objects. Only the editor calls it |
| `backgroundForm`, `setBackgroundForm`, `showsBackground`, `setShowsBackground` | the global 0x003684f0, +0x1c | openma | accessors; MAGoGuiDispatch::Open (G32) loads "menus\FEBackground\FEBackground.ggf" into the global |
| `destroyBackgroundForm` | `0x00068dd0` | verified | its deleting destructor, then null |

### GoGuiForm

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `GoGuiForm::GoGuiForm` | `0x000689d0 GoGuiForm::ctor` (assembly), `0x001f74e0 OBB::Set` (core) | verified | DBNodeDB's constructor; flags 3; dispatch 0; the box at +0x48 (vtable 0x2eba0c) centre 0, world axes, half extents 0.5f; +0x88, +0x8c, +0x90 zero; stream type 0. The temporary GoGuiComponent and GoGuiRootComponent the original builds and destroys on the stack are not made (no effect) |
| `~GoGuiForm` | `0x00068760 GoGuiForm::dtor`, `0x00068880` (deleting) | verified | DBNodeDB's destructor (`0x00023600`) |
| `update` | `0x00068b30 GoGuiForm::Update`, `0x000687b0`, `0x00068790` | verified | pre-order from the root with arg 0; the visitor calls slot 14 on components with flag 4; the filter enters children with flag 4; returns 0 |
| `render`, `onComponentRendered` | `0x00068b00 GoGuiForm::Render` (assembly), `0x000687e0`, `0x00068770`, slot 11 `0x00011b30` | verified | the form as the walk's argument; slot 13 on components with flag 2, then the form's slot 11 with it; the filter enters children with flag 2 |
| `setVisible` | `0x00068c00 GoGuiForm::SetVisible` (assembly), `0x00068820`, `0x00069500` | verified | on: bit 0 set. off: bit 0 cleared; each child subtree of the root post-order (next sibling read first; a false walk stops everything), then the root: state 3 becomes 1 without SetState |
| `findComponentByRefId` | `0x00068c70 GoGuiForm::FindComponentByRefId`, `0x00068850` | verified | pre-order, the visitor stops at +0x6c == id; the result in the global 0x003684dc (a query structure in the port) |
| `findFirstButton` | `0x000688a0` (assembly) | verified | over the database's node list (+0x30, next +0x40), buttons only, the smallest tab id unsigned (`jnc`), the first of equals |
| `findComponentInDirection` | `0x00068b60` (assembly), `0x000688e0` (assembly, x87 review), `0x00037c50 Vector3::Normalize` (core), `0x000300e0 Vec3::Sub` (core), `0x001f5a70 Math::Cos` (core), `0x00037c20` (E03's `vec3Length`) | verified | the query: the direction normalized (length dropped), from's centre copied, best 0 (the global 0x0036537c, which DBNodeDB::findNode also uses as scratch; the port's query keeps it), distance 0, exclude from. The visitor: flags 2 and 0x20, state not 5, flag 4, not from; x87: the projection `((dz*Dz + dy*Dy) + dx*Dx)` of the unrounded differences, spilled as a float (FSTP to the argument slot) across Math::Cos(0.34906584f), kept when `cos <= projection` (FCOMP, `test ah, 0x41 / jp`: ordered); then centre minus from's centre (Vec3::Sub, floats), its length (0x00037c20, unrounded); the first kept, a later one when ordered less (`test ah, 5 / jnp`), the distance stored as a float. The projection is in pixels (the offset is not normalized): a button 1 px ahead counts however far to the side. FCOS: ulp-level |
| (same) | | deviation | null `from` gives null (the original asks it for its centre) |
| `formFlags`, `dispatch`, `box`, `rootComponent` | +0x40, +0x44, +0x48, +0x2c | openma | accessors |
| `GoGuiComponent::fromNode` and its use in the walks | the IsKindOf(GoGuiComponent) calls of 0x00068770-0x000688e0 and 0x00068c00 | deviation | the original asks and ignores the answer, reading any node as a component; the port skips a node that is not one (filters refuse it, visitors pass it). A loaded form holds only components (the retail test checks every node), so nothing differs |

### GoGuiComponent

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `GoGuiComponent::GoGuiComponent`, `create` | `0x00069bb0 GoGuiComponent::ctor`, `0x00069cf0 GoGuiComponent::Create` (0x94 bytes) | verified | state 1; position 0; viewport 0, 0, 128, 128; tab and ref ids 0; flags 0x1e; +0x74 4; +0x78 0; +0x7c 0; listeners empty; command 0; DBNode flag 0x10 |
| (same) | | deviation | the form pointer (+0x80) starts null; the original leaves it unset until SetOwnerForm (no effect: every reader runs after the load) |
| `~GoGuiComponent` | `0x00069c80 GoGuiComponent::dtor`, `0x00069d50` (deleting), thunks `0x00069c60`, `0x00069c70` | verified | the listener vector freed, then DBNode's |
| `runtimeClass`, `staticClassId` | `0x000693a0 GoGuiComponent::GetRuntimeClass` (descriptor 0x346550), id global 0x003684f8 | verified | |
| `loadProperties` | `0x0006aa10 GoGuiComponent::LoadProperties` | verified | in order, each defaulting to the current value: "activatecommand" (uint32), "position" (vec3) handed to slot 17 (not stored: the viewport is centred on it with the width and height of that moment), "tab_id", "ref_id" (uint32), "IsButton" (int32 of bit 5; non-zero sets it), "ViewportX", "ViewportY", "ViewportWidth", "ViewportHeight" (int32), "IsFrozen" (int32 of +0x78; non-zero); then DBNode's answer. A 128 x 128 component without "position", "ViewportX" and "ViewportY" therefore sits at -64, -64 |
| `saveProperties` | `0x00069dd0 GoGuiComponent::SaveProperties` | verified | the same keys and types (position from +0x4c), then DBNode's |
| `initialize`, `release` | `0x000693b0 GoGuiComponent::Initialize`, `0x00069b70 GoGuiComponent::Release` | verified | state 1 directly (no slot 21), true; the listener list emptied |
| `typeDescription`, `helpText` | `0x00069c40`, `0x00069c50` | verified | "Generic Component", "No description is available" |
| `setOwner`, `form` | `0x00069b00 GoGuiComponent::SetOwnerForm` | verified | +0x44 and +0x80 |
| `hitTest` | `0x00069720 GoGuiComponent::HitTest` (assembly) | verified | x87: no stores; FILD of the integer bounds (left, `left + size` added in 32 bits) compared with the float point: `left <= x` (`test ah, 0x41 / jp`) and `left + size > x` (`test ah, 0x41 / jnz`), so NaN holds nothing; the handles 2-9 only with the argument, the owner's flag 4 and the component's flag 0x10 |
| (same) | | deviation | a component without a form has no handles (the original reads the flags through the null owner and faults; only the editor asks for handles) |
| `render`, `update` | slots 13, 14 `0x00011690` | verified | `return true` |
| `center` | `0x000699f0 GoGuiComponent::GetCenter` (assembly) | verified | x87: FILD width, FMUL 0.5f (0x002e9e64), FIADD x, FSTP float, the same for y, z 0, into the function's static 0x00368500 (guard 0x0036850c), whose address is returned. The port returns a reference to one file-static vector, so callers see the sharing the original has |
| `setCenter` | `0x000694c0 GoGuiComponent::SetCenter` (assembly) | verified | x87: `ftol(c.x - width * 0.5f)` (FSUBR) to x, the same for y; nothing stored as a float |
| `onFocus`, `onUnfocus`, `onStateChanged` | `0x00069a40`, `0x00069a80`, `0x00069ac0` | verified | the listeners' slots 19, 20, 21 with the same arguments, the end read each time round |
| `setButton`, `clearFocused`, `setState` | `0x00069380`, `0x00069500`, `0x00069510` | verified | SetState stores, then slot 21 (old, new) |
| `handlePoint` | `0x00069530` (assembly, jump table 0x00069690) | verified | 2 (x, y), 3 (x + w/2, y), 4 (x + w - 1, y), 5 (x + w - 1, y + h/2), 6 (x + w - 1, y + h - 1), 7 (x + w/2, y + h - 1), 8 (x, y + h - 1), 9 (x, y + h/2), else (0, 0); halves by `cdq / sub / sar` (toward zero), sums in 32 bits, FILD / FSTP float |
| `handleRect` | `0x000696b0` (assembly) | verified | x87: the size +0x74 loaded as unsigned (FILD, + 2^32 (0x002e98bc) when negative), `ftol(point - size)` for left and top, width and height `size * 2` in 32 bits |
| `addListener`, `removeListener`, `listeners` | `0x00069d70`, `0x00069b10`, +0x84 (vector insert `0x00015a80`, STL) | verified | append unless listed; erase the first entry |

### GoGuiRootComponent

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `GoGuiRootComponent::GoGuiRootComponent`, `create` | `0x0006b070 GoGuiRootComponent::ctor`, `0x0006b110 GoGuiRootComponent::Create` (0xa8 bytes) | verified | GoGuiComponent's; +0x94 0; FormX/Y 0, 640 x 480; viewport 0, 0, 0, 0; DBNode flag 0x10 and component flag 8 cleared |
| `~GoGuiRootComponent` | `0x0006af20 GoGuiRootComponent::dtor`, `0x0006b0f0` (deleting), thunks `0x0006b050`, `0x0006b060` | verified | |
| `runtimeClass`, `staticClassId`, `typeDescription` | `0x0006af10` (descriptor 0x346568), id global 0x003685c4, `0x0006af40` | verified | "Form" (0x2ed4b8) |
| `loadProperties`, `saveProperties` | `0x0006b5b0 GoGuiRootComponent::LoadProperties`, `0x0006b260 GoGuiRootComponent::SaveProperties` | verified | "FormX", "FormY", "FormWidth", "FormHeight" (int32), "Demo Interrupt" (int32 of +0x94, non-zero), then GoGuiComponent's |
| `initialize`, `release` | `0x0006af50`, `0x0006af60` | verified | GoGuiComponent's Initialize, its answer `!= 0`; a jump to GoGuiComponent's Release |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerE14` | `0x002345c0 StaticInit_Register_GoGuiDispatch`, `0x002345e0 StaticInit_Register_GoGuiComponent`, `0x00234600 StaticInit_Register_GoGuiRootComponent` | verified | the three factories (the class table is B01's) |

### OpenMA additions (the mouse in the menus, OpenMA's own screens)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `GoGuiDispatch::componentsAt`, `buttonAt` | none (the original's menus read only the pads) | openma | the components under a point of the 640x480 screen in drawing order (the background form's, then each visible form's, pre-order, a subtree only while its root is visible; `hitTest` without the editor's handles); the topmost button of an enabled form that is enabled and not disabled |
| `GoGuiPointer` (`GoGuiPointer.h`) | none | openma | the mouse between drawn and game frames: position (640x480), presses, releases, right releases and wheel notches since the last game frame took them; dropped after 0.25 s without a game frame; unavailable while a recording plays back, a binding is captured, the window is in the background or the game has captured the mouse (the last position kept: back where it was is not a move that takes the focus; `place` puts it where the cursor was set as the game lets the mouse go for a menu, without a move; a button held meanwhile is no click when it is let go) |
| `cloneComponent`, `offsetComponentTree`, `findComponentNamed` (`GoGuiClone.h`) | the classes' SaveProperties / LoadProperties (`0x00069dd0`, `0x0006aa10` and each MA class's) | openma | a copy of a loaded component (and its subtree) in another form: the class made by id through the registry (`DBNodeDB::createNode`, a fresh id), its saved properties without the tree links and stream id loaded back; OpenMA's option screens copy the original's rows this way |
| `GoGuiManager::registerOpenMADispatch` | `0x00068530 GoGuiManager::FindOrCreateDispatch` | openma | screen classes of OpenMA's own (not in the original's class table, `moe::addExtensionClass`): findOrCreateDispatch makes them when the registry has no factory for the id; the original's classes and their ids are untouched |

### Not code, or reassigned

| MA | What |
| --- | --- |
| `0x000699ee` | two `nop` bytes of padding after GoGuiComponent::DeclareAttributes (read as bytes) |
| `0x000681d0` | TerrainVertexShader::SetColor: called only by Terrain::CreateCellMesh (`0x000648d0`, unit E13) on the vertex shader object whose constructor (`0x00068000`) E13 ports; it stores the colour's four bytes at +0x10..+0x13 and then the alpha byte again as `ftol(alpha * 0.25f)` (0x002eba2c). Reassigned to E13 (its address only falls in E14's range). The plan's segment rule (`local/work/scripts/port/segments.py`) now starts E14 at 0x00068210, so the next regeneration of the plan lists it under E13 |

## Tests

`tests/engine/gogui/`: the defaults, loading and saving of both component
classes, the shared centre, SetCenter's truncation, the handles and the hit
test (`test_gogui_component.cpp`); the form's constructor, loading a stream
into registered components, the update and draw walks and their filters,
hiding, the ref id and tab searches and the d-pad search, its cone in pixels
included (`test_gogui_form.cpp`); the screen's form list, update and draw
order with the background form, focus, pressed, first focus, the search over
forms where the first form wins, and the command lists
(`test_gogui_dispatch.cpp`); the manager's instance, making screens by class
id, switching with Close/Open and the back stack, popping, commands, the
pending pop and the teardown, with test screens taking three MA screens'
classes (`test_gogui_manager.cpp`). Retail (`test_retail_gogui.cpp`): the
107 distinct `.ggf` forms load into GoGuiForms (2,003 objects, census.md
4.7), every form's first object its only GoGuiRootComponent, every node a
component (MA classes stand in as GoGuiComponent until their units land;
the one unregistered id 0x94204817 of TacticalMap.ggf once), the walks and
searches run on each; `OPENMA_DEBUG_GOGUI_DUMP=<file>` writes the trees.

## Missing

Nothing: every function of the unit is ported or reassigned.

## Summary

verified 57, fixed 0, deviation 7, inferred 0, open 0, openma 6 (rows;
several rows cover more than one function); 90 of the unit's 92 functions
ported, `0x000699ee` padding, `0x000681d0` reassigned to E13; missing 0
(the vector length the d-pad search ranks by, `0x00037c20`, was a pending
stub until E03 landed; it now calls E03's `vec3Length`).
