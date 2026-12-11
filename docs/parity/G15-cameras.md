# Parity record: G15 (the cameras)

## Scope

Unit G15 of the port plan: the game's cameras (local/re/maps/camera.md 1-9,
15; gameobj.md 13). The camera manager puts cameras into the screen's
slots (slot 0 the full screen for cut-scenes, slot i the view of local
player i - 1; the 640x480 viewport table); MACamera owns a render camera in
the scene (MACameraNode, which hands the scene renderer's view hooks to the
camera), the fade and letterbox overlays and the cut-scene sequence a
camera can be part of; MACameraThird is the player's chase camera
(UpdateView: the chased heading and angle, the user's pitch, two collision
rays, the pull-in, the ground clearance, the transparent blockers),
MACameraFirst a first-person camera, MACameraSpiral and MACameraPan the
cut-scene cameras (Pan on waypoints or a Catmull-Rom spline), MACameraFree
the spectator. The unit also holds the load log (the 0x00352484 singleton
the App's level load fills) by its addresses.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/camera/CameraManager.h/.cpp` | 157 / 344 | P | 0x00011820, 0x000dce10-0x000dd8b0 |
| `src/game/camera/MACamera.h/.cpp` | 324 / 568 | P | MACamera (0x12c bytes, vtable 0x3077d8, 32 slots): 0x0013f050-0x00141780, 0x0013fff0 (no function) |
| `src/game/camera/MACameraThird.h/.cpp` | 239 / 664 | P | MACameraThird (0x1c0 bytes, vtable 0x2fc358), CameraRayFilter (vtable 0x2fc314): 0x000e22e0-0x000e4b40 |
| `src/game/camera/MACameraFirst.h/.cpp` | 84 / 141 | P | MACameraFirst (0x150 bytes, vtable 0x2fbfa8): 0x000e1720-0x000e2060 |
| `src/game/camera/MACameraSpiral.h/.cpp` | 108 / 149 | P | MACameraSpiral (0x168 bytes, vtable 0x2fbd38): 0x000e0580-0x000e1220 |
| `src/game/camera/MACameraPan.h/.cpp` | 207 / 479 | P | MACameraPan (0x240 bytes, vtable 0x3070d8) and the CatmullRom helpers: 0x0013ca60-0x0013e6f0 |
| `src/game/camera/MACameraFree.h/.cpp` | 58 / 124 | P | MACameraFree (0x12c bytes, vtable 0x3071c8): 0x0013eb30-0x0013efc0 |
| `src/game/camera/MACameraNode.h/.cpp` | 53 / 37 | M | MACameraNode (0x190 bytes, vtable 0x311ac8): 0x00192790-0x00192850; OpenMA: the view hooks kept paired |
| `src/game/camera/MACameraActiveMsg.h/.cpp` | 43 / 27 | P | MACameraActiveMsg (0x1c bytes, type 0x68, vtable 0x311aa4): 0x00192610-0x001926a0 |
| `src/game/camera/LoadLog.h/.cpp` | 58 / 24 | P | the load log: 0x000dd910-0x000ddc10 |
| `src/game/camera/RegisterG15.cpp`, `G15.regunit` | 27 / 1 | P | 0x00235380-0x002353c0, 0x00235af0-0x00235b30 |
| `src/game/camera/G15Pending.h/.cpp` | 72 / 84 | O | the stubs of G15's calls into units G05, G13, G17, G18, G19, G20 |
| `src/core/Vector.h/.cpp` (`rotateY`) | | P | 0x00037d00 Vec3::RotateY (foundation-owned, missing from core; added with its first user) |
| `tests/game/camera/test_cameras.cpp` | 700 | O | unit tests |
| `tests/game/camera/test_retail_cameras.cpp` | 189 | O | Mission01's cameras, gated on `OPENMA_GAME_DATA` |
| `tests/game/camera/test_retail_camera_blockers.cpp` | 378 | O | the chase camera's blockers on a Mission02 forest cluster, gated on `OPENMA_GAME_DATA` and a renderer |

Original address ranges (units.json): 0x11820-0x1188d, 0xdce10-0xddca0,
0xe0580-0xe05f4, 0xe0730-0xe08de, 0xe0b50-0xe175b, 0xe1840-0xe194e,
0xe1ad0-0xe2325, 0xe24c0-0xe2790, 0xe2ae0-0xe50fd, 0x13ca60-0x13cab6,
0x13cbe0-0x13cc63, 0x13cec0-0x13d787, 0x13d810-0x13f0a3, 0x13f370-0x13f4f7,
0x13fac0-0x1422a9, 0x192610-0x19286e, 0x235380-0x2353d8, 0x235af0-0x235b48;
181 functions (editor-layer functions excluded) and the two bodies without a
Ghidra function (0x13fff0, 0x140000).

How it was read: every function with REA's pseudocode (batch decompiles of
the unit's ranges); the assembly of every function that stores or compares
floats or whose arguments the pseudocode loses: 0x0013fcd0 RotateToward,
0x001406e0, 0x001407f0, 0x001400c0, 0x00140050 (the fades), 0x001408d0
Update, 0x0013fac0, 0x0013fbe0 (the view and its message), 0x00140120
Activate, 0x001405c0 StartSequence, 0x000e2690 Activate, 0x000e3110
UpdateView, 0x000e41e0 MakeBlockersTransparent, 0x000e2ae0
DebugCameraInput, 0x000e2f80, 0x000e3000, 0x000e3bb0, 0x000e0bb0,
0x000e1ad0, 0x0013dba0, 0x0013d2e0, 0x0013da50, 0x0013d440, 0x0013d580,
0x0013d660, 0x0013d6d0, 0x0013cf70, 0x0013ed40; the body 0x0013fff0 from its
bytes (`tools/re/carve.py` and REA read_bytes); the vtables 0x2fbd28,
0x2fbf94, 0x2fc348, 0x3070c8, 0x3071b8, 0x3077c4, 0x311aa4-0x311b8c and the
constants (0x2e8518, 0x2e9aa4, 0x2eba20, 0x2ecc68, 0x2fc330-0x2fc347,
0x34be28-0x34be33) with REA read_bytes.

### Frame rate (PLAN 4.11)

The cameras compute their view in game frames only (the Update pass, slot
21 -> 24). The render camera is a CameraNode: a view drawn between two game
frames is the node's world matrix blended by the drawn frame's alpha (unit
E10's CameraNode::beginView), with the lens and viewport of the current
game frame; game logic (aim rays, targeting, the range tests of
MAGameState and the modifiers) reads the game frame's camera. A game frame
that is not drawn prepares its view (SceneRenderer::prepareView) with
BeginView only; MACameraNode then ends the open view before the next one
begins, so that the third-person camera's blockers are restored and made
transparent again around every view it draws (OpenMA, below). The
camera's OnViewBegin work (the sky, the HUD markers, the environment) runs
per drawn view, as in the original per presented frame.

### Interfaces and slot order

MACamera's slots 24-31 are declared in MACamera in slot order (UpdateView,
GetFollowTarget, StartSequence, StartSequenceDelayed, NextInSequence,
OnViewBegin, OnViewEnd, ConfigureForSlot); slot 21 is MAEntity's
`syncModelToBody` (UpdateViewIfActive for the cameras). The /OPT:ICF copies
the subclasses' vtables name (MA 0x000e22f0 OnRemove, 0x000e2320
IsValidParent, 0x000e24c0 Update, 0x000e0780 NextInSequence, 0x000e1840
HandleMessage) are the inherited functions and cited there. The
editor slots 16-18 of every class are not ported (PLAN 4.6).

## Tests

`tests/game/camera/test_cameras.cpp`: the base camera's defaults;
RotateToward (the retail 5000/5000 lock snaps, the quadratic rate and its
clamps, the short way across 0, -90 as 270); StartSequenceDelayed (a
negative delay at once, a delayed start once the game time passes it, a
NaN never), the slow-motion time scale; a two-camera sequence advancing by
Duration and ending with the slot restored and the time scale 1; the
fade-in (0.75 after a quarter, cleared at the end), the letterbox bars'
rectangles, the fade-out armed 0.4 s before the end; the camera message
reaching the parent MAPlayer (its camera UID set and cleared); validation
and parents; the properties and the packed transition colour; the render
node's hooks and the OpenMA pairing; a render camera destroyed first being
forgotten; the viewport table for 0-4 local
players; the manager's registry, the player slots, the next camera, a
cut-scene freezing and unfreezing the player; the load log; the
third-person defaults, Activate's distance (tan 0 as 1), ConfigureForMech,
the user pitch's rate and clamps, the heading offset and its undo,
UpdateView following a corporal (the arm, the look-at point, the 90-degree
swing, the 12-unit arm at the minimum pitch) and without one; the
first-person camera on a mover; the spiral's radius, angle and height; the
spline segments' control points, the curve through P1 and P2, the arc
length of a straight segment and the parameter at half its length; the
free camera's Activate and Move with the ground clearance.
`test_retail_cameras.cpp` (gated): every key the five classes read is in
every Mission01 record of the class, loading a record gives its values;
the level's active cameras each have a render camera and are the
manager's; InitPlayerCameras gives slot 1 an enabled camera; 300 fixed
frames keep every view finite; the unload empties the manager.

`test_retail_camera_blockers.cpp` (gated, a hidden window): MakeBlockersTransparent
on the Mission02 Env_Forest_Cluster2 the Mission02 playback passes, loaded
from its model with its record (Transparent When Blocking Camera,
collidable) and the "Camera - Third Person Locked" record (focus (0, 10,
-2.5), angle 13: a 37.43 segment of the 40): the cluster is faded (alpha
0.15, no z write, two-sided) and restored when the segment enters its .bv
boxes from behind the cluster or starts inside one; with the camera up in
the canopy, among the trees (a type-3 query meets a tree within a unit) but
above and beside the boxes, nothing is faded; made non-collidable (a record
with IsCollidable 0) it is never a blocker.

The units.json test "Mission01 intro pan and chase camera matrices for 300
fixed frames" needs the player's MAMech (unit G05) for the chase and the
waypoint groups (unit G13) for the pan: until they land the chase camera
follows no corporal and the pans do not move, so the retail test checks
the frames run and stay finite; the matrices themselves are for the
integration once G05 and G13 are in.

### The blockers on the retail data

The chase camera fades only what the segment's type-2 query finds, and a
tree cluster's .bv decides that, not its trees: Env_Forest_Cluster2.bv
covers the cluster's footprint with four boxes that reach 8 to 10 units
above its base (its trees stand 25 tall) and covers the children, so the
query never reaches the trees' meshes. In the Mission02 playback (frames
1880-1890) and the Mission01 one (2090-2101) the camera, 9 units above the
look-at point and 17 to 18 above the cluster's base, is up in the canopy:
the segment passes 0.6 to 6 units outside every box (an independent float64
slab test of the logged world boxes agrees with the port), and the trees
around the camera stay opaque. The whole path was re-read against the
executable for this (0x000e41e0 with its assembly: the segment from the
render camera, +0x9c, to the look-at point; 0x0004bbd0; 0x00051f70 InitRay,
collidables only; 0x00051ec0; 0x0004d890, 0x0004d410, 0x0004d550,
0x0004ce40, 0x0004cde0; 0x0004cff0 LoadBoundingVolume and 0x0004d9c0
ParseOBB, no axis change; 0x001f8790 and 0x001fb2b0 into 0x001f9cf0
Ray::IntersectOBB and 0x001f90e0, which writes the plane distance whatever
its sign; 0x001fb2d0 OBBVolume::Transform; 0x001f7d20 Ray::Set, the
direction normalised; 0x000e8680 LoadModel's IsCollidable): the port does
what the original does, so the original leaves these canopies opaque too.
Trees are not crushed by a walking 'Mech either (0x000f2a90 PostDamage:
a TreeGroup sender only sets +0x984 for the leaf effect), and they do not
force the camera up (their ForcesCameraUp is 0, CameraRayFilter 0x000e2f20).
Clusters whose records say IsCollidable 0 (Mission02's Env_Forest_Cluster3
to 7, Mission01's Env_Tree_Cluster3, Env_Forest_Cluster5 and 6) are never
blockers, for the same collidables-only query.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `CameraManager::get` | `0x00011820 CameraManager::Get` | deviation | made on first use; OpenMA owns it in a `unique_ptr` (`destroy` for tests) |
| `CameraManager::playerSlot` | `0x000dce10 CameraManager::GetPlayerSlot` | deviation | local index + 1; OpenMA: slot 1 for no player (the original reads the index of none) |
| `CameraManager::cameraCount` | `0x000dce30 CameraManager::GetCameraCount` | verified |  |
| `CameraManager::cameraAt` | `0x000dce40 CameraManager::GetCameraAt` | deviation | the original only rejects negative indices (its `&&` lets an index past the end read past the list); OpenMA answers none for both |
| `CameraManager::findCameraByUid` | `0x000dce70 CameraManager::FindCameraByUID` | verified |  |
| `CameraManager::slotViewport` | `0x000dceb0 CameraManager::GetSlotViewport` | verified | the 640x480 table by local player count: side by side for two, quarters for three and four |
| `CameraManager::findDefaultCamera` | `0x000dcfe0 CameraManager::FindDefaultCamera` | verified |  |
| `CameraManager::removeCamera` | `0x000dd010 CameraManager::RemoveCamera` | verified | the first entry erased |
| `CameraManager::setSlotCamera` | `0x000dd060 CameraManager::SetSlotCamera` | deviation | OpenMA: a render camera without a renderer camera takes no viewport; slots outside 0-12 are not written |
| `CameraManager::disableSlotCamera` | `0x000dd0d0 CameraManager::DisableSlotCamera` | verified |  |
| `CameraManager::disablePlayerSlots` | `0x000dd110 CameraManager::DisablePlayerSlots` | verified | min(player count, 12) slots; MAPlayer::SetFrozen(1) |
| `CameraManager::unregisterCamera` | `0x000dd1d0 CameraManager::Unregister` | verified |  |
| `CameraManager::activateCamera` | `0x000dd200 CameraManager::ActivateCamera` | verified | slot 0 disables slot 0 and every player slot first |
| `CameraManager::reset` | `0x000dd270 CameraManager::Reset` | verified |  |
| `CameraManager::CameraManager` | `0x000dd470 CameraManager::CameraManager` | verified |  |
| `CameraManager::registerCamera` | `0x000dd4a0 CameraManager::Register` | verified | once per UID |
| `CameraManager::registerCamera` | `0x000dd500 CameraManager::Register_thunk` | verified | the copy MACamera::Activate calls |
| `CameraManager::collectPlayerCameras` | `0x000dd510 CameraManager::CollectPlayerCameras` | verified |  |
| `CameraManager::nextPlayerCamera` | `0x000dd5a0 CameraManager::GetNextPlayerCamera` | deviation | OpenMA: none for a player without cameras (the original reads the empty list); MAPlayer::OnInputMsg then activates nothing |
| `CameraManager::findPlayerDefaultCamera` | `0x000dd5f0 CameraManager::FindPlayerDefaultCamera` | verified |  |
| `CameraManager::setPlayerCamera` | `0x000dd640 CameraManager::SetPlayerCamera` | verified |  |
| `CameraManager::initPlayerCameras` | `0x000dd6c0 CameraManager::InitPlayerCameras` | verified | no cap at 12 players, as the original |
| `CameraManager::restoreSlot` | `0x000dd7a0 CameraManager::RestoreSlot` | deviation | OpenMA: no local player for the slot does nothing (the original reads its index) |
| `CameraManager::restorePlayerSlots` | `0x000dd840 CameraManager::RestorePlayerSlots` | verified |  |
| `CameraManager::endSequence` | `0x000dd8b0 CameraManager::EndSequence` | verified |  |
| `LoadLog::open` | `0x000dd910 FUN_000dd910` | verified | sets the open flag; the path is not used; answers true |
| `LoadLog::LoadLog` | `0x000dd930 FUN_000dd930` | verified | the constructor's unwinding action (clears the singleton); no exceptions in OpenMA |
| `LoadLog::close` | `0x000dd9f0 FUN_000dd9f0` | verified | records freed (std::string), not open; false when it was not open |
| `LoadLog::record` | `0x000de1e0` (unnamed; unit G17's range) | verified | ported at the wave-4 merge (unit G17 left it for the log's owner): {the type name (slot 4), the description (0x0006d9a0), the template id, the UID (+0x28)} appended to the records (+0x148); the original then reads the first three again and drops them. Checked against REA's pseudocode export and unit G17's review of the listing (REA's live session was unavailable) |
| `LoadLog::LoadLog` | `0x000ddc10 FUN_000ddc10` | verified | a StreamIO, no records, +0x158/+0x15c 20 |
| `MACameraSpiral::classInfo` | `0x000e0580 MACameraSpiral::GetClassInfo` | verified |  |
| `MACameraSpiral::~MACameraSpiral` | `0x000e0590 MACameraSpiral::~MACameraSpiral` | verified |  |
| `MACameraSpiral::activate` | `0x000e05b0 MACameraSpiral::Activate` | verified | the angle starts at +0x140, which nothing writes (0) |
| `MACameraSpiral::startSequence` | `0x000e0730 MACameraSpiral::StartSequence` | verified |  |
| `MACamera::nextInSequence` | `0x000e0780 MACameraSpiral::NextInSequence` | verified | an identical copy of MA 0x00140630 |
| `MACameraSpiral::typeName` | `0x000e0790 MACameraSpiral::GetTypeName` | verified | "Camera - Spiral" |
| `MACameraSpiral::copyFrom` | `0x000e07a0 MACameraSpiral::CopyFrom` | deviation | OpenMA copies only from an MACameraSpiral (the original asks IsKindOf and ignores the answer) |
| `MACameraSpiral::MACameraSpiral` | `0x000e0830 MACameraSpiral::MACameraSpiral` | deviation | the target position +0x15c is not set by the original (OpenMA 0) |
| `MACameraSpiral::~MACameraSpiral` | `0x000e08c0 MACameraSpiral::ScalarDeletingDtor` | verified | scalar deleting |
| `MACameraSpiral::handleMessage` | `0x000e0b50 MACameraSpiral::HandleMessage` | verified | on 0x66 with the target pending deletion: its position kept, the camera moves to the end of the target's parent |
| `MACameraSpiral::updateView` | `0x000e0bb0 MACameraSpiral::UpdateView` | verified | x87: the angle is turned to radians from the unrounded sum (FST); every other store a float; RotateY's FSINCOS ulp-level |
| `MACameraSpiral::create` | `0x000e0cf0 MACameraSpiral::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap |
| `MACameraSpiral::saveProperties` | `0x000e0da0 MACameraSpiral::SaveProperties` | verified |  |
| `MACameraSpiral::loadProperties` | `0x000e1220 MACameraSpiral::LoadProperties` | verified |  |
| `MACameraFirst::classInfo` | `0x000e1720 MACameraFirst::GetClassInfo` | verified |  |
| `MACameraFirst::~MACameraFirst` | `0x000e1730 MACameraFirst::~MACameraFirst` | verified |  |
| `MACameraFirst::activate` | `0x000e1750 MACameraFirst::Activate` | verified | MACamera's |
| `MoeEntity::handleMessage` (inherited) | `0x000e1840 FUN_000e1840` | verified | MACameraFirst's receiver slot 0: a copy of MA 0x00120500 (MoeEntity's, the type read and dropped) |
| `MACameraFirst::typeName` | `0x000e1860 MACameraFirst::GetTypeName` | verified | "Camera - First Person" |
| `MACameraFirst::copyFrom` | `0x000e1870 MACameraFirst::CopyFrom` | deviation | OpenMA copies only from an MACameraFirst |
| `MACameraFirst::MACameraFirst` | `0x000e18d0 MACameraFirst::MACameraFirst` | verified | offset (0, 10, 0) |
| `MACameraFirst::~MACameraFirst` | `0x000e1930 MACameraFirst::ScalarDeletingDtor` | verified | scalar deleting |
| `MACameraFirst::updateView` | `0x000e1ad0 MACameraFirst::UpdateView` | verified | x87: heading and pitch stored as floats before RotateToward; the position sums rounded per component; FSINCOS ulp-level |
| `MACameraFirst::onViewBegin` | `0x000e1d00 MACameraFirst::OnViewBegin` | verified | the target corporal's node hidden |
| `MACameraFirst::onViewEnd` | `0x000e1d40 MACameraFirst::OnViewEnd` | verified |  |
| `MACameraFirst::create` | `0x000e1d80 MACameraFirst::Create` | deviation | the C++ allocator |
| `MACameraFirst::saveProperties` | `0x000e1e30 MACameraFirst::SaveProperties` | verified |  |
| `MACameraFirst::loadProperties` | `0x000e2060 MACameraFirst::LoadProperties` | verified |  |
| `MACameraThird::classInfo` | `0x000e22e0 MACameraThird::GetClassInfo` | verified |  |
| `MACamera::onRemove` | `0x000e22f0 MACameraThird::Deactivate` | verified | an identical copy of MA 0x00140460 (Spiral, First and Third's slot 10) |
| `MACameraThird::validate` (and First's, Spiral's) | `0x000e2300 MACameraThird::Validate` | verified | MACamera's |
| `MACamera::isValidParent` | `0x000e2320 MACameraThird::IsValidParent` | verified | an identical copy of MA 0x0013f060 |
| `MACamera::update` | `0x000e24c0 MACameraThird::Update` | verified | an identical copy of MA 0x001408d0 |
| `MACameraThird::typeName` | `0x000e24d0 MACameraThird::GetTypeName` | verified | "Camera - Third Person" |
| `MACameraThird::setFollowTorso` | `0x000e24e0 MACameraThird::SetFollowTorso` | verified | MAMech +0x4b0 through a G05 stub |
| `MACameraThird::resetUserPitch` | `0x000e2560 MACameraThird::ResetUserPitch` | verified |  |
| `MACameraThird::undoHeadingOffset` | `0x000e2570 MACameraThird::UndoHeadingOffset` | verified |  |
| `MACameraThird::copyFrom` | `0x000e25b0 MACameraThird::CopyFrom` | deviation | OpenMA copies only from an MACameraThird |
| `MACameraThird::activate` | `0x000e2690 MACameraThird::Activate` | verified | x87 (asm read): tan of the float angle * D2R, 0 replaced by 1; the sum q*q + h*h stored as the float argument; the distance stored; FPTAN ulp-level. The debug inputs bound in the listing's order (+0x184, +0x188, +0x194, +0x198, +0x18c, +0x190, +0x19c, +0x1a0) |
| `MACameraThird::debugCameraInput` | `0x000e2ae0 MACameraThird::DebugCameraInput` | verified | LX heading, LY angle, RY/RX focus height/depth, RT/LT distance (20/60/120), B reset, RS toggle (camera.md 4.6 has RT/LT and RY/RX the other way; the listing wins) |
| `MACameraThird::onSubjectDestroyed` | `0x000e2e40 MACameraThird::OnSubjectDestroyed` | verified |  |
| `MACameraThird::handleMessage` | `0x000e2ee0 MACameraThird::HandleMessage` | verified |  |
| `CameraRayFilter::accept` | `0x000e2f20 CameraRayFilter::Accept` | verified | terrain always; corporals with 0x40000000 unless terrain only |
| `MACameraThird::addUserPitch` | `0x000e2f80 MACameraThird::AddUserPitch` | verified | the unrounded sum compared with the limits; a NaN goes to the minimum |
| `MACameraThird::addHeadingOffset` | `0x000e3000 MACameraThird::AddHeadingOffset` | verified | frame ms as unsigned |
| `MACameraThird::playerMechType` | `0x000e3060 MACameraThird::GetPlayerMechType` | verified | MAMech +0x4bc through a G05 stub |
| `MACameraThird::updateView` | `0x000e3110 MACameraThird::UpdateView` | deviation | x87 (asm read): every FSTP/FST store kept (camera.md 4.3; the pull-in compares the unrounded root, sum and step; the sign is 1 for NaN); FSIN/FCOS/FPTAN ulp-level. Deviation: the listener velocity is 0 when the target has no body (the original leaves stack data) |
| `MACameraThird::configureForSlot` | `0x000e3bb0 MACameraThird::ConfigureForMech` | verified | ConfigureForMech: the type table; ×0.5 in a 320-wide viewport; OpenMA: no viewport test without a renderer camera |
| `MACameraThird::restoreBlockers` | `0x000e3d10 MACameraThird::RestoreBlockers` | verified | MABuilding +0x244/+0x250 through G20 stubs |
| `MACameraThird::~MACameraThird` (`std::list`) | `0x000e3e00 MACameraThird::DestroyBlockerList` | verified | the blocker list freed without restoring |
| `MACameraThird::makeBlockersTransparent` (`std::list`) | `0x000e3e50 List16::Destroy` | verified | the collected (node, distance) list's destructor |
| `MACameraThird::makeBlockersTransparent` (`push_back`) | `0x000e3ea0 MACameraThird::NewBlockerRecord` | verified | NewBlockerRecord: a 0x18-byte record in a list node |
| `MACameraThird::onViewEnd` | `0x000e3ed0 MACameraThird::OnViewEnd` | verified |  |
| `MACameraThird::MACameraThird` (`std::list`) | `0x000e3ee0 FUN_000e3ee0` | verified | a copy of 0xe3e00 (the constructor's unwinding) |
| `MACameraThird::makeBlockersTransparent` (`std::list`) | `0x000e3ef0 List16::Destroy_thunk` | verified | a copy of 0xe3e50 |
| `MACameraThird::MACameraThird` | `0x000e3f00 MACameraThird::MACameraThird` | deviation | the reset values +0x1a4..+0x1b8 are not set by the original (OpenMA 0) |
| `MACameraThird::~MACameraThird` | `0x000e40a0 MACameraThird::~MACameraThird` | verified |  |
| `MACameraThird::create` | `0x000e4110 MACameraThird::Create` | deviation | the C++ allocator |
| `MACameraThird::~MACameraThird` | `0x000e41c0 MACameraThird::ScalarDeletingDtor` | verified | scalar deleting |
| `MACameraThird::makeBlockersTransparent` | `0x000e41e0 MACameraThird::MakeBlockersTransparent` | deviation | x87 (asm read): the stretch (1 - r / (cos(angle) * len)) * len with len and r stored floats; FCOS ulp-level; the state bits as the listing (alpha blend, no z write, two-sided, alpha 0.15). OpenMA: nothing without a scene manager |
| `MACameraThird::saveProperties` | `0x000e4610 MACameraThird::SaveAttributes` | verified | named SaveAttributes |
| `MACameraThird::onViewBegin` | `0x000e4b30 MACameraThird::OnViewBegin` | verified |  |
| `MACameraThird::loadProperties` | `0x000e4b40 MACameraThird::LoadProperties` | verified |  |
| `GameOptions::setBriefingText` (G03) | `0x000e50e0 GameOptions::SetBriefingText` | verified | ported elsewhere: the store of +0x9c (game/player/GameOptions.h) |
| `GameOptions::setTitleText` (G03), `BaseMaterial::setMipmapBias` (E05) | `0x000e50f0 GameOptions::SetTitleText` | verified | ported elsewhere: an /OPT:ICF store of +0xa0 shared by GameOptions and BaseMaterial; E03's mip-level debug stub now calls the material setter |
| `MACameraPan::classInfo` | `0x0013ca60 MACameraPan::GetClassInfo` | verified |  |
| `MACameraPan::onRemove` | `0x0013ca70 MACameraPan::Deactivate` | verified | named Deactivate |
| `MACameraPan::isValidParent` | `0x0013ca90 MAEntityShared_IsValidParent_13ca90` | verified | shared with MAAIGroup (/OPT:ICF) |
| `MACameraPan::typeName` | `0x0013cab0 MACameraPan::GetTypeName` | verified | "Camera - Pan" |
| `MACameraPan::copyFrom` | `0x0013cbe0 MACameraPan::CopyFrom` | deviation | OpenMA copies only from an MACameraPan |
| `MACameraPan::onSubjectDestroyed` | `0x0013cec0 MACameraPan::OnSubjectDestroyed` | verified |  |
| `MACameraPan::debugCameraInput` | `0x0013cf70 MACameraPan::DebugCameraInput` | verified | its inputs stay bound to channel 0 of the any-pad device (nothing rebinds them) |
| `MACameraPan::handleMessage` | `0x0013d2a0 MACameraPan::HandleMessage` | verified |  |
| `MACameraPan::moveToWaypoint` | `0x0013d2e0 MACameraPan::MoveToWaypoint` | verified | x87 (asm read): 1 / Timer::GetFPS(10); x rounded once with the position, y and z as products first; the test uses the normalized direction (the decompiler shows the raw one). MAWaypointGroup through G13 stubs |
| `MACameraPan::evaluate` | `0x0013d440 CatmullRom::Evaluate` | verified | CatmullRom::Evaluate: each axis rounds as the listing's registers (x: unrounded products, rounded sums; y: P0's product and the result; z: everything) |
| `MACameraPan::segmentLength` | `0x0013d580 CatmullRom::SegmentLength` | verified | the step (b - a) / (n - 1) stored, t accumulated as a float |
| `MACameraPan::arcLength` | `0x0013d660 CatmullRom::ArcLength` | verified | 5, 8, 11, ... points |
| `MACameraPan::paramAtLength` | `0x0013d6d0 CatmullRom::ParamAtLength` | verified | bisection; NaN goes low |
| `MACameraPan::splineSegment` | `0x0013d810 MACameraPan::GetSplineSegment` | verified | the first segment's P0 is point 1 |
| `MACameraPan::startSequence` | `0x0013d980 MACameraPan::StartSequence` | verified |  |
| `MACameraPan::moveAlongSpline` | `0x0013da50 MACameraPan::MoveAlongSpline` | verified |  |
| `MACameraPan::updateView` | `0x0013dba0 MACameraPan::UpdateView` | verified | x87 (asm read): the destroyed-target direction keeps the x and y sums unrounded (z rounded); FPATAN ulp-level; nothing for a 0 ms step |
| `MACameraPan::MACameraPan` | `0x0013de70 MACameraPan::MACameraPan` | deviation | LockTarget +0x158 and the control points are not set by the original (OpenMA false and 0); +0x168 set |
| `MACameraPan::~MACameraPan` | `0x0013e010 MACameraPan::~MACameraPan` | verified | the point vector freed (MA 0x000679b0, 0x00065e10) |
| `MACameraPan::create` | `0x0013e0a0 MACameraPan::Create` | deviation | the C++ allocator |
| `MACameraPan::~MACameraPan` | `0x0013e150 MACameraPan::ScalarDeletingDtor` | verified | scalar deleting |
| `MACameraPan::activate` | `0x0013e170 MACameraPan::Activate` | verified | the basis twice Catmull-Rom's |
| `MACameraPan::saveProperties` | `0x0013e2b0 MACameraPan::SaveProperties` | verified |  |
| `MACameraPan::validate` | `0x0013e6a0 MACameraPan::PostLoad` | verified | named PostLoad (slot 2) |
| `MACameraPan::loadProperties` | `0x0013e6f0 MACameraPan::LoadProperties` | verified |  |
| `MACameraFree::classInfo` | `0x0013eb30 MACameraFree::GetClassInfo` | verified |  |
| `MACameraFree::MACameraFree` | `0x0013eb40 MACameraFree::MACameraFree` | verified |  |
| `MACameraFree::~MACameraFree` | `0x0013eb60 MACameraFree::~MACameraFree` | verified |  |
| `MACameraFree::isValidParent` | `0x0013eb80 MACameraFree::IsValidParent` | verified |  |
| `MACameraFree::typeName` | `0x0013ebc0 MACameraFree::GetTypeName` | verified | "Camera - Free" |
| `MACameraFree::create` | `0x0013ebd0 MACameraFree::Create` | deviation | the C++ allocator |
| `MACameraFree::~MACameraFree` | `0x0013eca0 MACameraFree::ScalarDeletingDtor` | verified | scalar deleting |
| `MACameraFree::activate` | `0x0013ecc0 MACameraFree::Activate` | deviation | OpenMA: the node is not moved when MACamera's Activate failed (the original moves the node it did not make) |
| `MACameraFree::move` | `0x0013ed40 MACameraFree::Move` | verified | x87 (asm read): the right vector's x uses the unrounded speed, y and z the stored one; the sums round as the listing's registers |
| `MACameraFree::validate` | `0x0013efc0 MACameraFree::Validate` | verified |  |
| `MACamera::classInfo` | `0x0013f050 MACamera::GetClassInfo` | verified |  |
| `MACamera::isValidParent` | `0x0013f060 MACamera::IsValidParent` | verified | MAEntity or MAActionCamera |
| `MACamera::syncModelToBody` | `0x0013f370 MACamera::UpdateViewIfActive` | verified | UpdateViewIfActive (MAEntity slot 21) |
| `MACamera::targetPosition` | `0x0013f390 MACamera::GetTargetPosition` | verified |  |
| `MACamera::typeName` | `0x0013f3d0 MACamera::GetTypeName` | verified | "Game Camera" |
| `MACamera::copyFrom` | `0x0013f3e0 MACamera::CopyFrom` | deviation | OpenMA copies only from an MACamera |
| `MACamera::blockerAlpha` | `0x0013f4f0 MACamera::GetBlockerAlpha` | verified | 0.15 |
| `MACamera::enableView` | `0x0013fac0 MACamera::EnableView` | deviation | OpenMA: no render camera (never activated) is no node to switch on |
| `MACamera::disableView` | `0x0013fbe0 MACamera::DisableView` | deviation | OpenMA: no message without a parent (the original reads the flags of none) |
| `MACamera::followTarget` | `0x0013fc80 MACamera::GetFollowTarget` | verified |  |
| `MACamera::rotateToward` | `0x0013fcd0 MACamera::RotateToward` | verified | x87 (asm read): the wrapped target kept unrounded (FST) for the difference; the step (float)(dt * rate); NaN chases |
| `MACamera::createRenderCamera` | `0x0013fdb0 MACamera::CreateRenderCamera` | deviation | OpenMA: no scene manager or renderer camera (tests) skips adding the node and its lens |
| `MACamera::findEnvironment` | `0x0013fed0 MACamera::FindEnvironmentUID` | verified | FindEnvironmentUID |
| `MACamera::drawOwnerHUDMarkers` | `0x0013ff30 MACamera::DrawOwnerHUDMarkers` | verified |  |
| `MACamera::startSequenceDelayed` | `0x0013fff0 MACamera::StartSequenceDelayed` | verified | no Ghidra function: read with carve.py; below 0.0002 at once (a NaN delays) |
| `MACamera::startSequenceDelayed` | `0x00140000 FUN_00140000` | verified | not a function: an entry inside 0x13fff0's JP instruction |
| `MACamera::startSequenceDelayed` | `0x00140010 FUN_00140010` | verified | not a function: Ghidra's mis-decode starting inside 0x13fff0's body |
| `MACamera::startFadeIn` | `0x00140050 MACamera::StartFadeIn` | verified |  |
| `MACamera::armFadeOut` | `0x001400c0 MACamera::ArmFadeOut` | verified | armed when the time left is no more than the fade-out time (camera.md 3 says "<") |
| `MACamera::activate` | `0x00140120 MACamera::Activate` | verified | bars (0, 0, 1, 0.2) and (0, 0.8, 1, 0.2) |
| `MACamera::onRemove` | `0x00140460 MACamera::OnRemove` | verified |  |
| `MACamera::onViewBegin` | `0x00140530 MACamera::OnViewBegin` | verified | MASky/MASky2 (G19) and MAEnvironment (G18) through stubs |
| `MACamera::onViewEnd` | `0x001405b0 MACamera::OnViewEnd` | verified |  |
| `MACamera::startSequence` | `0x001405c0 MACamera::StartSequence` | verified | one view update with 0 |
| `MACamera::nextInSequence` | `0x00140630 MACamera::NextInSequence` | verified |  |
| `MACamera::updateFadeIn` | `0x001406e0 MACamera::UpdateFadeIn` | verified |  |
| `MACamera::updateFadeOut` | `0x001407f0 MACamera::UpdateFadeOut` | verified |  |
| `MACamera::update` | `0x001408d0 MACamera::Update` | verified |  |
| `MACamera::~MACamera` (`std::list`) | `0x001409a0 MACamera::DestroyList` | verified | DestroyList of the unused +0x128 list |
| `MACamera::MACamera` | `0x001409f0 MACamera::MACamera` | deviation | +0xd0 is not set by the original (OpenMA 0) |
| `MACamera::~MACamera` | `0x00140b70 MACamera::~MACamera` | deviation | OpenMA: also leaves the manager and its node (a camera destroyed without OnRemove) |
| `MACamera::create` | `0x00140be0 MACamera::Create` | deviation | the C++ allocator |
| `MACamera::~MACamera` | `0x00140c90 MACamera::ScalarDeletingDtor` | verified | scalar deleting |
| `MACamera::saveProperties` | `0x00140cb0 MACamera::SaveProperties` | verified | ftol: the colour packed as ColorF::ToPackedARGB (ftol(c * 255) each, a first) |
| `MACamera::validate` | `0x001416f0 MACamera::Validate` | verified |  |
| `MACamera::loadProperties` | `0x00141780 MACamera::LoadProperties` | verified | ftol: the default colour packed as in Save; ColorF::FromPackedRGBA |
| `MACameraActiveMsg::MACameraActiveMsg` | `0x00192610 MACameraActiveMsg::MACameraActiveMsg` | verified | type 0x68 |
| `MACameraActiveMsg::~MACameraActiveMsg` | `0x00192670 MACameraActiveMsg::~MACameraActiveMsg` | verified |  |
| `MACameraActiveMsg::~MACameraActiveMsg` | `0x00192680 FUN_00192680` | verified | scalar deleting |
| `MACameraActiveMsg::post` | `0x001926a0 MACameraActiveMsg::Post` | deviation | the C++ allocator instead of the "Moe\MoeMsg" pool |
| `MACameraNode::MACameraNode` | `0x00192790 MACameraNode::MACameraNode` | verified |  |
| `MACameraNode::~MACameraNode` | `0x001927d0 FUN_001927d0` | verified |  |
| `MACameraNode::beginView` | `0x001927f0 MACameraNode::BeginView` | verified |  |
| `MACameraNode::endView` | `0x00192810 MACameraNode::EndView` | verified | answers CameraNode's answer (the original leaves what the camera's slot left in AL) |
| `MACameraNode::~MACameraNode` | `0x00192830 FUN_00192830` | verified | the Subject's thunk |
| `MACameraNode::~MACameraNode` | `0x00192840 FUN_00192840` | verified | the camera interface's thunk |
| `MACameraNode::~MACameraNode` | `0x00192850 FUN_00192850` | verified | scalar deleting |
| `registerG15` (factory), registry slot 149 | `0x00235380 StaticInit_Register_MACameraSpiral` | verified |  |
| `registerG15` (factory), registry slot 150 | `0x002353a0 StaticInit_Register_MACameraFirst` | verified |  |
| `registerG15` (factory), registry slot 151 | `0x002353c0 StaticInit_Register_MACameraThird` | verified |  |
| `registerG15` (factory), registry slot 208 | `0x00235af0 StaticInit_Register_MACameraPan` | verified |  |
| `registerG15` (factory), registry slot 209 | `0x00235b10 StaticInit_Register_MACameraFree` | verified |  |
| `registerG15` (factory), registry slot 210 | `0x00235b30 StaticInit_Register_MACamera` | verified |  |
| `MACameraNode::beginView` (pairing) | - | openma | a view begun without its end (the preparing of an undrawn game frame) is ended before the next begins |
| `CameraManager::instance`, `CameraManager::destroy` | - | openma | the singleton when it exists; forgetting it (tests, the soft relaunch) |
| `asMACamera` | - | openma | the entity as an MACamera (a stand-in is none) |
| `MACamera::forgetRenderNode` | - | openma | a render camera destroyed before its camera (the scene torn down while the level lives) is forgotten, with the camera's references to the overlays; `~MACameraNode` calls it |
| `rotateY` (core) | `0x00037d00 Vec3::RotateY` | verified | foundation-owned (core), missing; added with its first user. Math::SinCos (both rounded), x' = c x + s z, z' = c z - s x |
| `Vec3::nearlyEqual` (core) | `0x0013d790 Vec3::NearlyEqual` | verified | foundation-owned (core): the same rule as MA 0x0004c6d0, which core ports; MACameraPan::UpdateView calls it |

## Ported elsewhere, reassigned

- MA 0x000e50e0 and 0x000e50f0 (named GameOptions::SetBriefingText and
  SetTitleText): /OPT:ICF stores of +0x9c and +0xa0 in this range. Unit
  G03 ported them as GameOptions' setters; the same +0xa0 store is
  BaseMaterial's mip bias, which unit E03's mip-level debug view now sets
  through `BaseMaterial::setMipmapBias` (the stub is gone).
- MA 0x000e22c0 (unnamed, 25 bytes): if +0x244 is set, that node's
  SetVisible(arg, 1). Its only caller is MA 0x00118710, in MABuilding;
  +0x244 is the building's node (MACameraThird reads the same field). It
  is MABuilding's, reassigned to unit G20; neither unit ported it, and the
  wave-4 merge did (`MABuilding::showInterior`, docs/parity/G20-structures.md).

## Calls into units not ported yet

`src/game/camera/G15Pending.h`: MAMech (G05: GetTorsoTwist 0x000f09f0, the
torso node +0x4b0, the mech type +0x4bc), MAWaypointGroup (G13: the
current waypoint +0xa4, 0x00177110, 0x00177200, 0x00177550), the terrain
(G17: MATerrain::GetHeightXZ 0x000de970), MAEnvironment (G18: 0x000d6280),
the skies (G19: 0x0012dd90, 0x0011ade0), MABuilding (G20: its +0x244 and
+0x250 nodes). Without them the chase camera does not follow a mech's torso
(its twist is 0), ConfigureForMech uses the default type, the pan cameras
do not move, the ground under a camera is 0, and the sky and weather are
not placed for the view.

The stubs other units had for G15 are replaced by the calls: G01 (the
default camera's debug text, InitPlayerCameras, the load log), G02 (the
manager's reset and player cameras, the default camera's position, the
near-camera tests, the blob shadows' cameras, the respawned player's
ConfigureForSlot and ResetUserPitch, the load log's close), G03 (the
player's slot and next camera, ActivateCamera, the camera message's flag,
the pitch, heading offset and free-camera input, the camera's node), G22
(the near-camera test), G29 (StartSequenceDelayed) and E03 (the +0xa0
store). Unit G17's record function MA 0x000de1e0 is `LoadLog::record` since
the wave-4 merge; the loading screen calls it directly.

## Missing

| MA | What porting it needs |
| --- | --- |
| (none) | every function of the unit is ported or reassigned |

## Summary

189 rows (covering the 181 functions, the body without a function and
LoadLog::Record, ported at the wave-4 merge): verified 156, fixed 0,
deviation 29, inferred 0, open 0, openma 4; reassigned 1 (G20); missing 0.

## Review

An independent review re-read these functions with REA against the port
(assembly where floats are stored or compared): 0x000e3110
MACameraThird::UpdateView (every store, the three rays and the listener),
0x000e2690 Activate, 0x000e41e0 MakeBlockersTransparent, 0x000e2ae0
DebugCameraInput, 0x000e2f80 AddUserPitch, 0x000e3000 AddHeadingOffset,
0x000e3bb0 ConfigureForMech (the viewport's width at +0x8), 0x000e25b0
CopyFrom, 0x000e3f00 the constructor's values; 0x0013fcd0 RotateToward,
0x001408d0 Update, 0x001400c0 ArmFadeOut, 0x001406e0 UpdateFadeIn,
0x001407f0 UpdateFadeOut, 0x0013fac0 EnableView, 0x00140120 Activate,
0x00140460 OnRemove, 0x0013ff30 DrawOwnerHUDMarkers, 0x00140cb0
SaveProperties (the packed colour), 0x00141780 LoadProperties (the key
order), the body 0x0013fff0 from its bytes; 0x0013dba0
MACameraPan::UpdateView, 0x0013d440 Evaluate, 0x0013d580 SegmentLength,
0x0013d660 ArcLength, 0x0013d6d0 ParamAtLength, 0x0013da50
MoveAlongSpline, 0x0013d2e0 MoveToWaypoint, 0x0013cf70 DebugCameraInput,
0x0013cec0 OnSubjectDestroyed, 0x0013e170 Activate (the basis);
0x000e0bb0 MACameraSpiral::UpdateView, 0x000e1ad0
MACameraFirst::UpdateView, 0x0013ed40 MACameraFree::Move; 0x000dceb0
GetSlotViewport, 0x000dd110 DisablePlayerSlots, 0x000dd5a0
GetNextPlayerCamera, 0x000dd640 SetPlayerCamera, 0x000dd7a0 RestoreSlot;
0x00037d00 Vec3::RotateY; the six primary vtables (slots 0-31) and the
constants they load. No difference from the verdicts above was found.
