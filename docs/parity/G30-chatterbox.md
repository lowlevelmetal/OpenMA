# Parity record: G30 (the ChatterBox sound events and the dynamic music)

## Scope

Unit G30 of the port plan: the game's sound events. The ChatterBox
singleton plays events by name for gameplay and the menus; its database
holds the objects of the `\Sound\*.cbx` DBNode streams (waves, events of
four kinds); each event played is an EventInstance whose samples play the
waves on the sound manager's pooled voices or streams (unit E02). The dynamic
music controller picks the music by the threat around the player. The unit
also holds the scene renderer's blob-shadow handler, whose code sits among
the Chatter classes'.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/audio/ChatterObj.h/.cpp` | 64 / 37 | P | ChatterObj (0x48 bytes), the "ChatterBox\ChatterObj" heap |
| `src/game/audio/ChatterObjWav.h/.cpp` | 84 / 68 | P | ChatterObjWav (0x64 bytes) |
| `src/game/audio/ChatterObjEvent.h/.cpp` | 288 / 290 | P | ChatterObjEvent (0x64), ChatterObject2DEvent (0x7c), ChatterObject3DEvent (0x78), ChatterObject3DMixEvent (0x78), ChatterObjectMusicEvent (0x6c) |
| `src/game/audio/ChatterBox.h/.cpp` | 186 / 429 | P | ChatterBox (0x68 bytes), ChatterBoxDB, Path::StripLastDirectory; OpenMA: the editor's choice sink, `_splitpath` |
| `src/game/audio/EventInstance.h/.cpp` | 96 / 434 | P | EventInstance (0x34 bytes) |
| `src/game/audio/ChatterSample.h/.cpp` | 90 / 94 | P | ChatterSample (0x24 bytes) |
| `src/game/audio/MusicController.h/.cpp` | 92 / 167 | P | MusicController (0x40 bytes, embedded in the Game at +0x88) |
| `src/game/audio/BlobShadowHandler.h/.cpp` | 67 / 103 | P | the scene renderer's shadow handler (vtable 0x3025ac, 0xc bytes) |
| `src/game/audio/RegisterG30.cpp`, `G30.regunit` | 26 / 1 | P | the seven classes' factories |
| `src/game/audio/G30Pending.h/.cpp` | 85 / 92 | O | the stubs of G30's calls into code not ported yet |
| `tests/game/audio/*` | 1078 | O | unit tests; `test_retail_chatter.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0xd11a0-0xd234a, 0x1167b0-0x116c2f,
0x17d650-0x17d666, 0x17d7d0-0x17d9de, 0x17dd90-0x17e5a5,
0x17e690-0x17ebb6, 0x17eed0-0x17f5f9, 0x17f6c0-0x17f80c,
0x17f8f0-0x17fb4a, 0x17fda0-0x1800a8, 0x180160-0x180293,
0x180310-0x18042a, 0x1804a0-0x180634, 0x180790-0x180919,
0x180a80-0x180e14, 0x181090-0x1818c3, 0x182c40-0x183d4d,
0x2355d0-0x2355e3, 0x236530-0x2365e3 (149 functions).

Classes: ChatterBox (vtable 0x2fa3c0), ChatterBoxDB (0x2fa390),
ChatterObj (0x30255c, 0x30254c at +0xc, 0x302548 at +0x10), ChatterObjWav
(0x3106e4..), ChatterObjEvent (0x310ca8..), ChatterObject2DEvent
(0x310a10..), ChatterObject3DEvent (0x3109a4..), ChatterObject3DMixEvent
(0x310780..), ChatterObjectMusicEvent (0x310bc0..), ChatterSample
(0x311080, a SceneObserver), EventInstance (0x311088), the shadow handler
(0x3025ac; its base 0x3025a4 is E08's `engine::SceneShadowHandler`). The
Chatter classes are RuntimeClass classes (DBNode, unit E01; slots 167,
290-295 of the class table): every slot was read from its vtable
(local/re/index/vtables.tsv). Slot 6 (Initialize) of the event classes is
an /OPT:ICF chain to MA 0x00011690 (true), slot 7 (Release) a no-op, and
slot 12 (+0x30, introduced by ChatterObjEvent and asked by
EventInstance::Update for each live sample) the shared "return true"
MA 0x00203230: all three are inherited or declared with their stub bodies.
The editor's attribute interface at +0xc (Declare/Set/GetAttribute) is not
ported; the tree interface at +0x10 has only the destructor thunks, cited
with each destructor.

How it was read: every function with REA, pseudocode for the structure and
the assembly for every function that stores a float, converts with
`_ftol2` or where the pseudocode hides an argument (0xd13a0, 0xd1cc0,
0xd1da0, 0xd2140, 0x116990, 0x116a20, 0x116a90, 0x116af0, 0x17f570,
0x180620, 0x180790, 0x181580, 0x181670, 0x1814e0, 0x1817c0, 0x182ca0,
0x182d30, 0x182fc0, 0x1832a0, 0x183750, 0x183880); bytes for the
constants 65535.0f (0x2e97f8), 0.01f (0x2f5c84), -100.0f (0x2fca24),
0.8f (0x2fcba8), 1.25f (0x2eba24), 0.0f (0x2e83ac), the music table
0x34da34 {5000, 7000, 30000} and "%cLevel%d" (0x310ff8), and the empty
string 0x2e8393.

Corrections to the maps (audio map 4-5): the music controller's off switch
in Update is GameOptions +0x84, the multiplayer flag (not a game-over
flag), and GatherNearbyObjects also needs GameOptions +0x124 (the game);
the "local player" test of PlayWav is "the owner's parent is exactly an
MAPlayer" (any player's vehicle); SetVolumeScale scales the voice's
current volume (calls compound) and leaves a stream at the sample's own
volume; a streamed wave ignores its Start Time and PlayWav answers false
for it; EventInstance::Update positions only voices (a stream sample is
never positioned nor stopped for a lost owner).

x87: the unit has no `x87_review` entries; the stores were checked in the
assembly all the same (notes on the rows): GetVolume and GetMixLevels
multiply the float by 65535.0f then 0.01f before `_ftol2` (100 % is 65534);
the headroom is `ftol(headroom * -100.0f)`; SetVolumeScale multiplies the
integer volume (FILD) by the float scale; EventInstance::Update compares
`(float)now - start` unrounded with the start delay and the double game
time minus the float start with the maximum duration; MusicController::Update
compares the double game time with the unrounded sum of two floats and
stores the time as a float; the shadow origin keeps the height and the
raised y unrounded and rounds the y and z offsets to floats first.

Random numbers (PLAN 4.3): EventInstance::StartChildren is a consumer of
the process's one CRT rand() stream (`ma::crtRand()`), one call per random
pick, in the order events are played.

Frame rate (PLAN 4.11): the ChatterBox and the music controller run in game
frames (ChatterBox::Update from the App's loops, the music controller from
Game::Update); voices are positioned from the game state of the frame
(the owner's node world position, its body's velocity), never from blended
values. The blob-shadow handler runs in drawn frames from the scene
renderer and places the decal at the node's game-frame position (not the
blended one: see Missing).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ChatterBoxDB::ChatterBoxDB` | `0x000d11a0 ChatterBoxDB::ChatterBoxDB` | verified | DBNodeDB's, then the stream type HashName("ChatterBox") = 0x45d754be |
| `ChatterBoxDB::~ChatterBoxDB` | `0x000d11f0 ChatterBoxDB::~ChatterBoxDB`, `0x000d1270` (deleting) | verified | DBNodeDB's (the tree destroyed) |
| `ChatterBox::get` | `0x000d2220 ChatterBox::Get` | verified | made on first use |
| `ChatterBox::createInstance` | `0x000d21a0 ChatterBox::CreateInstance` | verified | the old singleton deleted first |
| `ChatterBox::destroyInstance` | `0x000d1200 ChatterBox::DestroyInstance` | verified | |
| `ChatterBox::ChatterBox` | `0x000d1fe0 ChatterBox::ChatterBox` | verified | the map's 100 buckets (MA 0x000d1d10) as a reserve; next handle 1 |
| `ChatterBox::~ChatterBox` | `0x000d1a50 ChatterBox::~ChatterBox`, `0x000d1d80` (deleting) | verified | StopAll, then the database, the map, the list |
| `ChatterBox::playEvent` | `0x000d2060 ChatterBox::PlayEvent` | verified | HashName(name, no case); 0 for an unknown name, the counter unchanged |
| `ChatterBox::playEventAt` | `0x000d20d0 ChatterBox::PlayEventAt` | verified | |
| `ChatterBox::playEventObject` | `0x000d1da0 ChatterBox::PlayEventObject` | verified | the walk variant: each root child's subtree post-order, then the event; one handle for all; the counter skips 0 |
| `ChatterBox::playEventObjectAt` | `0x000d1e90 ChatterBox::PlayEventObjectAt` | verified | as above, at a position (the walk's owner 0) |
| `ChatterBox::newInstanceCB` | `0x000d1cc0` (unnamed) | verified | an instance for every event node the walk meets |
| `ChatterBox::newInstanceForOwner`, `newInstanceAtPosition` | `0x000d1ae0 ChatterBox::NewInstanceForOwner`, `0x000d1bd0 ChatterBox::NewInstanceAtPosition` | verified | the "ChatterBox\Event" heap made (pools), the instance from the C++ allocator (memory only), the handle set after its constructor started the waves; push_back (MA 0x000d1d10's InsertN is STLport's) |
| `ChatterBox::stopEvent` | `0x000d1290 ChatterBox::StopEvent` | verified | the first instance with the handle |
| `ChatterBox::setEventVolumeScale` | `0x000d12c0 ChatterBox::SetEventVolumeScale` | verified | the first instance with the handle |
| `ChatterBox::isEventPlaying` | `0x000d12f0 ChatterBox::IsEventPlaying` | verified | |
| `ChatterBox::update` | `0x000d13a0 ChatterBox::Update` | verified | FrameHashTable::Get before and after (its users compiled out); an instance over deleted and erased in place |
| `ChatterBox::stopAll` | `0x000d15d0 ChatterBox::StopAll` | verified | every instance deleted at once |
| `ChatterBox::eventName` | `0x000d1620 ChatterBox::GetEventName` | verified | "" (0x2e8393) when unknown |
| `ChatterBox::hasEvent` | `0x000d1670 ChatterBox::HasEvent` | verified | |
| `ChatterBox::enumEventNamesA`, `enumEventNamesB`, `addEventChoiceCB` | `0x000d1410` (EnumEventNamesA), `0x000d14c0` (EnumEventNamesB), visitors `0x000d1320`, `0x000d1360` | verified | the editor's sound-event choices; OpenMA: `EventChoiceSink` stands for the editor's choice list (its slots 1 and 2); no caller is ported (the DeclareAttributes functions) |
| `ChatterBox::registerEvent` | `0x000d1f90 ChatterBox::RegisterEvent`, `0x000d1850` (EventMap::Insert), `0x000d18d0` (resize) | verified | std::unordered_map: the map is only looked up; insert keeps the first event of a name (STLport's insert_unique) |
| `ChatterBox::buildEventMap` | `0x000d2140 ChatterBox::BuildEventMap` | verified | cleared (MA 0x002159e0); each root child's subtree post-order (stops when a walk fails), then the root |
| `stripLastDirectory` | `0x000d1220 Path::StripLastDirectory` | verified | on a std::string; "" becomes "\" |
| `ChatterBox::localizeWavCallback` | `0x000d2240 ChatterBox::LocalizeWavCallback` | verified | `_splitpath` (C runtime, replaced by a local split: drive, directory to the last slash, name, extension from the last dot), the directory without its last folder, "%s%s%s\%s%s"; the original's 260-byte buffers never fill with the retail paths |
| `ChatterBox::localizeWavPaths` | `0x000d2310 ChatterBox::LocalizeWavPaths` | verified | pre-order from the root (MA 0x000229c0); the name of MA 0x00201200 GetLanguageName (foundation-owned; core has only its enum names) reproduced from the table 0x350060 (Undefined, English, Japanese, German, French; 0 asks World::gameLanguageCode) |
| `ChatterBox::voiceTypeForEvent` | `0x00182de0 ChatterBox::GetVoiceTypeForEvent` | verified | by the exact class id (slot 2): 3D Mix 3, 3D 2, else 1 |
| `ChatterObj::ChatterObj`, `~ChatterObj` | `0x001167c0`, `0x001167e0`, `0x001168f0` (deleting), thunks `0x00116810`, `0x00116820` | verified | DBNode's |
| `ChatterObj::create`, `chatterObjHeap` | `0x00116830 ChatterObj::Create` | verified | the "ChatterBox\ChatterObj" heap made with the pools (flags 0x1000), the object from the C++ allocator; likewise every Create below |
| `ChatterObj::runtimeClass`, `typeDescription` | `0x001167b0`, `0x00116800` | verified | "Generic Chatter Object" |
| `ChatterObjWav::ChatterObjWav`, `~ChatterObjWav` | `0x0017d820`, `0x0017d8c0`, `0x0017d9c0` (deleting), thunks `0x0017d8a0`, `0x0017d8b0` | verified | flags \| 0x11; resident, SFX, not looping, no LFE, not localized, start 0 |
| `ChatterObjWav::create`, `runtimeClass`, `typeDescription` | `0x0017d920`, `0x0017d650`, `0x0017d660` | verified | "WAVE Audio File" |
| `ChatterObjWav::loadProperties` | `0x0017dd90 ChatterObjWav::LoadProperties` | verified | WavFile (to the first NUL), SoundSource, VolumeType, SoundLooping (int32 != 0), Start Time, LFE Effect and Localized (bool); then DBNode's |
| `ChatterObjWav::saveProperties` | `0x0017e100 ChatterObjWav::SaveProperties` | verified | same keys, the looping byte as int32 |
| `ChatterObjWav::isValidChild` | `0x0017d7d0 ChatterObjWav::IsValidChild` | verified | an event or a wave |
| `ChatterObjEvent::ChatterObjEvent`, `~` | `0x00180800`, `0x001805f0`, `0x00180860` (deleting), thunks `0x001807e0`, `0x001807f0` | verified | flags &~1 \| 0x10; Medium, 1e9 (0x4e6e6b28), 1, 100, -6 dB, no random, no auto mute, no maximum |
| `ChatterObjEvent::create`, `runtimeClass`, `typeDescription` | `0x00180880`, `0x001805e0`, `0x00180610` | verified | "Generic Sound Event" |
| `ChatterObjEvent::loadProperties` | `0x00181090 ChatterObjEvent::LoadProperties` | verified | MaxDuration, RandomSelect and Auto Mute (int32 != 0), Priority, the two distances, Max Volume, Headroom |
| `ChatterObjEvent::saveProperties` | `0x00180a80 ChatterObjEvent::SaveProperties` | verified | the distances, volume, headroom, duration, the two bytes as int32, priority |
| `ChatterObjEvent::isValidChild` | `0x00180790 ChatterObjEvent::IsValidChild` | verified | an event or exactly a ChatterObj (MA 0x0001cfd0 RuntimeObj::IsClass); a wave is not (editor only) |
| (inherited `initialize`, `release`) | `0x0008b690`, `0x00180060` (slot 6), `0x00070d20`, `0x00124670` (slot 7) | verified | ICF chains to `return true` and no-ops |
| `ChatterObjEvent::onSampleUpdate` | `0x00203230` (slot 12, ICF "return true") | verified | asked with (instance, 0, 1) |
| `ChatterObjEvent::volume` | `0x00180620 ChatterObjEvent::GetVolume` | verified | x87: ftol(v * 65535.0f * 0.01f), the products unrounded; 100 gives 65534 |
| `ChatterObject2DEvent::ChatterObject2DEvent`, `~` | `0x0017f6e0`, `0x0017f540`, `0x0017f720`, thunks `0x0017f6c0`, `0x0017f6d0` | verified | levels 100; flags \| 0x11; +0x78 not set (not kept) |
| `ChatterObject2DEvent::create`, `runtimeClass`, `typeDescription` | `0x0017f740`, `0x0017f530`, `0x0017f560` | verified | "2D Sound" |
| `ChatterObject2DEvent::loadProperties`, `saveProperties` | `0x0017fda0`, `0x0017f8f0` | verified | the five levels, then the event's |
| `ChatterObject2DEvent::mixLevels` | `0x0017f570 ChatterObject2DEvent::GetMixLevels` | verified | x87 as GetVolume, five outputs |
| `ChatterObject3DEvent::ChatterObject3DEvent`, `~`, `create`, `runtimeClass`, `typeDescription` | `0x0017eef0`, `0x0017eb90`, `0x0017ef40`, thunks `0x0017eed0`, `0x0017eee0`, `0x0017ef60`, `0x0017eb80`, `0x0017ebb0` | verified | cones 360, outside volume 100, factors 1; "3D Sound" |
| `ChatterObject3DEvent::loadProperties`, `saveProperties` | `0x0017f2a0`, `0x0017f040` | verified | Inside/Outside Cone, Outside Volume, Distance Factor, Dopler Factor (read by nothing) |
| `ChatterObject3DMixEvent::ChatterObject3DMixEvent`, `~`, `create`, `runtimeClass`, `typeDescription` | `0x0017e460`, `0x0017e410`, `0x0017e4b0`, thunks `0x0017e440`, `0x0017e450`, `0x0017e4d0`, `0x0017e400`, `0x0017e430` | verified | as the 3D event; "3D Mix Buffer"; no retail event is one |
| `ChatterObject3DMixEvent::loadProperties`, `saveProperties` | `0x0017e8f0`, `0x0017e690` | verified | as the 3D event's (own copies) |
| `ChatterObjectMusicEvent::ChatterObjectMusicEvent`, `~`, `create`, `runtimeClass`, `typeDescription` | `0x00180180`, `0x00180040`, `0x001801b0`, thunks `0x00180160`, `0x00180170`, `0x001801d0`, `0x00180030`, `0x00180070` | verified | fade None, not interruptible; "Music Event" |
| `ChatterObjectMusicEvent::loadProperties`, `saveProperties` | `0x001804a0`, `0x00180310` | verified | Fade Rate (int32); Interruptible loaded as int32, saved as bool |
| `ChatterObjectMusicEvent::fadeSeconds` | `0x00180080 ChatterObjectMusicEvent::GetFadeSeconds` | verified | Slow 5, Medium 3, Fast 1, else 0 |
| `ChatterSample::create`, `ChatterSample::ChatterSample` | `0x00182c40 ChatterSample::operator new`, `0x00182e20 ChatterSample::ChatterSample` | verified | the "ChatterBox\Sample" heap made with the pools |
| `ChatterSample::~ChatterSample` | `0x00182f00`, `0x00182ee0` (deleting) | verified | voice Stop and Release(0); stream Close (slot 5) |
| (same) | | deviation | the closed stream is deleted (the original leaks it: nothing frees a stream after Close); memory only |
| `ChatterSample::notify` | `0x00182fc0` (slot 1) | verified | detach, off the instance's list (MA 0x00182f70), delete itself; true |
| (same) | | openma | a stream that notifies is being closed by its owner (SoundMgr::DestroyAllStreams): the sample does not close and delete it again (the original's nested Close has no effect) |
| `ChatterSample::start` | `0x00182ca0 ChatterSample::Start` | verified | voice: loop flag, Play; stream: with a fade > 0 FadeTo(0, 0, 0), Play(loop), FadeTo(volume, fade, 0); the last Play's result |
| `ChatterSample::setVolumeScale` | `0x00182d30 ChatterSample::SetVolumeScale` | verified | x87: ftol(FILD volume * scale) clamped 0..0xffff on the voice's current volume (calls compound); a readable stream is set back to the sample's volume at once (the scaled value dropped) |
| `EventInstance::EventInstance(event, owner)` | `0x00183cc0 EventInstance::EventInstance(owner)` | verified | the owner's UID; start time (float)gameTime; maximum duration; StartChildren(event, its Random Select) |
| `EventInstance::EventInstance(event, position)` | `0x00183c20 EventInstance::EventInstance(pos)` | verified | the handle field cleared there only (set by the ChatterBox after) |
| `EventInstance::~EventInstance`, `clearSamples` | `0x001831f0`, `0x00183280` (deleting), `0x00182ff0` (unnamed) | verified | each sample detached from its voice and stream, deleted |
| `EventInstance::setVolumeScale` | `0x00182e50 EventInstance::SetVolumeScale` | verified | |
| `EventInstance::stop` | `0x00182e80 EventInstance::Stop` | fixed | voices stopped; streams stopped, or with a fade > 0 FadeTo(0, fade, stop). Review: the test is `fade > 0` (FCOMP, `test ah,0x41`), so a NaN fade stops at once; the port tested `fade <= 0` and faded on a NaN |
| `EventInstance::removeSample` | `0x00182f70` (unnamed) | verified | the first entry |
| `EventInstance::addSample` | `0x00183240 EventInstance::AddSample` | verified | push_back |
| `EventInstance::playWav` | `0x001832a0 EventInstance::PlayWav` | verified | the wave's event (its parent, else the instance's); a player's vehicle owner (parent exactly MAPlayer); streams: CreateStream, a music event's fade, the event volume, the loop byte, FadeTo(volume, 0, 0), observed, listed, **false returned** and no start delay; memory: the nearest 3D Mix event up from the instance's event and the owner's mix voice (+0xc4, made with priority 3, its distances and volume, 3D off for a player's vehicle); a 3D sound of a player's vehicle without a mix voice and every LFE wave as 2D; PlaySample with the event's priority (a failure deletes the sample, releasing a voice it got); observed; the volume; headroom ftol(dB * -100.0f) (x87); routed into a mix voice (volume, master, output) or the 2D levels (head-locked 0xffff,0xffff,0x1999,0,0x1999,0x1999; LFE 0,0,0,0xffff,0,0 with digital output else 0xcccc,0xcccc,0,0,0,0, manual attenuation on; else the event's GetMixLevels), then master, volume, max and min distance; the loop flag and start delay |
| (same) | | deviation | OpenMA: a sample whose CreateStream fails or whose wave's Source is neither 0 nor 1 is deleted (the original leaks it); an owner that is no corporal has no mix voice (the original reads +0xc4 of any entity; no retail event is a 3D Mix event); a generic or music event whose wave plays on a 2D voice gets the 2D defaults (the original reads past the smaller object; the retail test finds no such wave) |
| (same) | | fixed | Review: GetMixLevels is called on the wave's own event whatever its kind; a 3D or 3D Mix event (same size as a 2D event) gives its cones, outside volume and factors (+0x64..+0x74) as the levels, as the original. The port gave it the 2D defaults. Reached when a 2D event nests a 3D event (none in the retail data) |
| `EventInstance::startChildren` | `0x00183750 EventInstance::StartChildren` | verified | all children (waves played, events recursed with their Random Select); random: count of wave-or-event children, `crtRand() % count`, the picked wave played or the picked event looped on with its own flag |
| `EventInstance::update` | `0x00183880 EventInstance::Update` | verified | per sample: start when `(float)now - start >= delay`; playing/paused polled (the stream's answer over the voice's); ended (started, not this frame): Auto Mute undone, detached, deleted, erased in place, the wave's children started when its first child is a wave; alive with a voice: listener, fixed position, or the owner's (node world position, else MACorporal::GetPosition; the body's velocity) also on its mix voice; the start frame: Auto Mute ducks all but itself, Start; slot 12; over when empty, or after the maximum duration (double time, strictly greater) |
| (same) | | deviation | OpenMA: the original visits a sample stopped for a lost owner again at once; a sample that has not started yet then loops forever (the console would hang). The port moves on after the second visit (identical whenever the original ends the sample). Without a level library the original leaves the position unset; the port's is zero |
| `MusicController::MusicController` | `0x00181480 MusicController::MusicController` | verified | 400, {0.5, 1, 10}, {0, 49, INT_MAX}, dynamic, enabled, levels and themes as listed in the header |
| `MusicController::gatherNearbyObjects` | `0x001814e0 MusicController::GatherNearbyObjects` | verified | GameOptions +0x124 and +0x84 (G03 pending), the World's SDS (+0x18) sphere query around the first local player's vehicle |
| `MusicController::setEnabled` | `0x00181570 MusicController::SetEnabled` | verified | |
| `MusicController::threatWeight` | `0x00181580 MusicController::ThreatWeight` | verified | the node's owner; MAMover, nation, brain (slot 42, G07/G11 pending) alerted (+0x84); MATank 3, MAFlyer 2, MAMech 50, else loadout != 0 |
| `MusicController::switchTo` | `0x00181670 MusicController::SwitchTo` | verified | same level and theme, or `msNow - lastSwitch < minimum` (unsigned): false; "%cLevel%d"; the table 0x34da34 |
| (same) | | openma | a level past the table's three entries gets 0 (the original reads past it; ComputeThreatLevel never gives one) |
| `MusicController::computeThreatLevel` | `0x00181730 MusicController::ComputeThreatLevel` | verified | the sum against the thresholds, first `sum <= threshold` |
| `MusicController::update` | `0x001817c0 MusicController::Update` | verified | multiplayer turns it off; off: the event stopped; the theme from the level root's MusicType (+0x118, G27 pending); not dynamic: SwitchTo(fixed); x87: `now < hold[level] + lastEval` (double vs the unrounded float sum) waits; the time stored as a float; the static vector 0x389318 (atexit MA 0x00238270) cleared and filled |
| `engine::SceneShadowHandler::SceneShadowHandler`, `~SceneShadowHandler` (unit E08's header) | `0x00116910`, `0x00116920` (deleting) | verified | the base of vtable 0x3025a4 |
| `BlobShadowHandler::BlobShadowHandler` | `0x00116990` (unnamed) | verified | alpha 0.3f; Renderer::Get, FindMaterial("tmpdev/blob/blob.mat") |
| `BlobShadowHandler::~BlobShadowHandler` | `0x00116940`, `0x00116a00` (deleting) | verified | the material released (slot 14); OpenMA: only when there is one |
| `BlobShadowHandler::shadowOrigin` | `0x00116a20` (unnamed) | verified | x87: h = top * 0.8f unrounded; y = (pos.y + h) + (float)(h dy); x = h dx + pos.x; z = (float)(h dz) + pos.z |
| `BlobShadowHandler::stampDecal` | `0x00116a90` (unnamed) | verified | Ray::Set down; DecalMgr::StampConforming (G09 pending) with the terrain (0x387d34, G17 pending), the material, the size, 0 |
| `BlobShadowHandler::handleShadow` | `0x00116af0` (unnamed) | verified | no owner: false; not projected: the corporal's decal hidden, false; projected: the origin from the node's own position (MA 0x0004c200) and the model top; the MAEnvironment alpha (+0x1ec, G18 pending) into the material's render state when it changed; the decal stamped once with radius * 1.25f and kept at +0x184; shown, placed, drawn, hidden (G09/G11 pending); true |
| (same) | | deviation | OpenMA: an owner that is no corporal gets no decal and the shadow counts as drawn (the original reads the corporal fields of any owner) |
| `registerG30` | `0x002355d0`, `0x00236530`, `0x00236550`, `0x00236570`, `0x00236590`, `0x002365b0`, `0x002365d0` (StaticInit_Register_*) | verified | the registrations are the registry's slots 167, 290-295; G30 attaches the factories |

Callers in other units updated (PLAN 4.7): the World's LoadGlobalLibraries
(the database, LocalizeWavPaths, BuildEventMap), Game::RestartLevel's
StopAll, PlayYouAreIt's IsEventPlaying/PlayEvent and
InstallSceneRendererHelper (unit G02), the Game's embedded music
controller (constructed with the Game, Update at the start of
Game::Update), and MACorporal's PlayEvent calls (unit G04) call G30
directly. MACorporal got accessors for its mix voice (+0xc4) and its
blob-shadow decal (+0x184, formerly an unknown field).

Foundation and other units' code used: E01's DBNode, DBNodeDB, ObjectDB
and heaps; E02's SoundMgr, SoundVoice, SoundStream; E03's renderer and
material render state; E07's SceneNode and Subject/SceneObserver; E08's
SceneShadowHandler; E15's MoeEntityLibrary; E16's physics body state; G02's
World; G04's MACorporal and MAEntity; core's CRC-32, timer, CrtRand,
Ray and ftol.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x000e5620`, `0x000d2e70`, `0x000d2880` | the music's player, vehicle and multiplayer flag: until they land the music stays at level 1 of the mission's theme | unit G03 |
| `0x000fe5c0` (+0x118) | the mission's MusicType: until MARoot lands every mission plays the "G" theme | unit G27 |
| slot 42, `0x0018a230` (+0x84) | the units' AI brains and their alert flag (threat weights) | units G07, G11 |
| `0x000cc060`, `0x00182c10`, `0x00196610`, `0x0018d870`, `0x0018d890` | the blob-shadow decals: the handler claims projected shadows but draws nothing until the decal manager lands; the decal should then follow the blended node position in drawn frames (PLAN 4.11) | units G09, G11, G17 |
| `0x000d4ee0` (+0x1ec) | the weather's shadow alpha | unit G18 |
| the editor's attribute interface (+0xc) | Declare/Set/GetAttribute of every Chatter class (editor only) | not ported |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/audio/test_chatter_objects.cpp`: every class's constructor
defaults and flags, Load/SaveProperties keys, types and defaults (the path
up to its NUL, Interruptible saved as a bool), GetVolume and GetMixLevels
(100 % gives 65534, 50 % 32767), the fade table, IsValidChild, the
factories. `test_chatter_box.cpp` (a fresh World with a sound manager over a
synthetic bank): the event map (first of a name wins, no case), the editor
choices' order and slots, StripLastDirectory and the localization (French,
German, Undefined), the voice kinds, a 2D event played (2D voices, priority,
volume, master volume, speaker levels, pending until the next update, the
instance ended by StopEvent), handles, the walk variant, Random Select
against a reference CrtRand stream, Start Time and sequencing, Auto Mute's
ducking, the maximum duration (exactly 1 s is not over), SetVolumeScale
(compounding and clamping), a 3D event at a position, an owner followed and
lost, a sound routed into its owner's 3D mix voice (made once with the mix
event's distances and volume, positioned with the owner), the music's
SwitchTo (names, minimum times, disable), the threat level without a player,
the shadow origin, the speaker levels of a 3D event nested in a 2D event
(its cones and factors) and of a generic one (the defaults).
`test_retail_chatter.cpp` (gated): the four .cbx databases loaded as
LoadGlobalLibraries does, localized to English, the event map; the counts
per class (no 3D Mix event), every event the executable names found, the
music events streamed with volume type 2, every wave's path resolved in SFX,
SFX_English, Music, MusicB or MusicC, and, following what every event played
on 2D voices can start, no memory wave whose speaker levels would come from
an event other than a 2D or 3D event. On the maintainer's disc: 4
ChatterObj, 720 waves (281 localized, 69 with a Start Time, all resolved),
326 2D, 211 3D and 16 music events, no generic or 3D Mix event.

## Summary

90 rows (covering the 149 functions): verified 82, fixed 2, deviation 4,
inferred 0, open 0, openma 2; missing 7. The two fixed rows came from the
review: EventInstance::Stop's NaN polarity and the speaker levels of a wave
whose own event is a 3D event.
