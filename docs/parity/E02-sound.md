# Parity record: E02 (mgSound: the sound manager, voices, resources, streams, wave banks)

## Scope

Unit E02 of the port plan: the engine's sound library (`mgSound`, the
source file names `StreamXBoxWAVEBank.cpp` and the heaps `SoundMgr`,
`SoundMgr\Resource`, `SoundMgr\Stream`, `SoundMgr\WaveBank` in the
executable). It plays the game's sounds on the audio module's `Mixer`, the
replacement of the Xbox DirectSound ([audio](audio.md)), and reads the
`.d1Bank` banks with the audio module's parsers. The ChatterBox sound events
and the music controller that call it are the game's (unit G30).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/sound/SoundMgr.h/.cpp` | 321 / 782 | P | 0x0002d7d0-0x0002f9d0: SoundMgr, its pools, the DS stream pool entry, the stream thread |
| `src/engine/sound/SoundVoice.h/.cpp` | 190 / 539 | P | 0x0002ff90-0x00030f60, vtable 0x2e9ae8 |
| `src/engine/sound/SoundResource.h/.cpp` | 107 / 145 | P | 0x0002fb80-0x0002fed0 |
| `src/engine/sound/SoundStream.h` | 70 | P | vtable 0x2e9af8, 0x00030f80, 0x00030f90 |
| `src/engine/sound/WaveBankStream.h/.cpp` | 149 / 515 | P | 0x00031b10-0x000329f0, 0x00032830 (no Ghidra function), 0x001946e0, vtable 0x2e9bf8 |
| `src/engine/sound/WMAStream.h/.cpp` | 148 / 415 | P | 0x00030fb0-0x00031af0, vtable 0x2e9b48 |
| `src/engine/sound/WaveBank.h/.cpp` | 142 / 157 | P | 0x00032a10-0x000331d0, vtables 0x2e9c44, 0x2e9c74 |
| `src/engine/sound/WaveFile.h/.cpp` | 73 / 139 | P | 0x00033270-0x00033530 |
| `src/engine/sound/MulDiv.h/.cpp` | 22 / 29 | M | XAPI's MulDiv (0x001f4570), whose rounding the volumes depend on |
| `src/engine/sound/FileMediaObject.h/.cpp` | 77 / 51 | O | replaces the XDK's asynchronous file media object (DSOUND 0x00293328) |
| `src/engine/sound/SoundMemory.h` | 50 | P | the OS-heap usage moves repeated in nine functions |
| `src/engine/sound/RegisterE02.cpp`, `E02.regunit` | 12 / 1 | O | the unit's (empty) registration |
| `tests/engine/sound/test_{muldiv,sound_mgr,sound_streams}.cpp`, `SoundTestSupport.h` | 1210 | O | unit tests on synthetic banks, WAV files and discs |
| `tests/engine/sound/test_retail_sound.cpp` | 156 | O | the seven retail banks, gated on `OPENMA_GAME_DATA` |

Original address ranges (units.json): 0x2d7d0-0x2ddb9, 0x2dde0-0x300d8,
0x30130-0x335a4, 0x1946e0-0x1946ec; 182 functions. Classes: `SoundStream`
(0x2e9af8, 19 slots, 4-18 pure; derives from Subject, which the plan's class
table did not show), `SoundVoice` (0x2e9ae8, 4 slots, 0x90 bytes),
`WMAStream` (0x2e9b48, 19 slots, 0x94 bytes), `WaveBankStream` (0x2e9bf8,
19 slots, 0x5c bytes), `WaveBankBase` (0x2e9c44, 12 slots, 1-11 pure) and
`WaveBank` (0x2e9c74, 12 slots, 0x38 bytes), plus `SoundMgr` (0xb8 bytes),
`SoundResource` (0x2c), `WaveFile` (0x24) and the DS stream pool entry
(0x14), which have no vtable.

How it was read: every function with REA's pseudocode, and the assembly of
every function whose pseudocode lost something (register arguments, status
words read back from the stack, unreachable-block removal, float compares):
SoundMgr::Update, EndFrameStats, SetListenerOrientation, SetDopplerFactor,
CreateStream, PlaySample, SetMasterVolume, RegisterBankEntry, Shutdown,
DuckAll, DestroyDSStreamPool, DSStreamPoolEntry::Flush,
SoundVoice::Release, UpdateManualAttenuation, SetLooping (to identify the
dropped call), WaveBankStream::FadeTo, UpdateFade, WaveBank::ForEachEntry,
WMAStream::UpdateFade, DecodePacket, Close, LazyCreate, and XAPI's MulDiv.
The body without a Ghidra function at 0x00032830 (WaveBankStream::Update;
Ghidra's FUN_00032860 is its middle) was carved and disassembled
(`tools/re/carve.py`, REA `inspect_with_objdump`). The other five bodies
without a function (0x0002e243, 0x0002e245, 0x0002fcc9, 0x00030738,
0x000318d7) are `nop` padding after the functions before them (read as
bytes). The vtables were read as bytes to place every slot, the constants
(0.0f 0x2e83ac, 1.0f 0x2e8dc0, 10.0f 0x2e8548, 0.001f 0x2e9b94, 2^32
0x2e98bc, 0.0 0x2e8db8) likewise. The stopwatch each function times itself
with was found from the references to 0x367510-0x3675d8. The XDK file media
object's slot 9 (DSOUND 0x0029a02d) was read to name it DoWork.

x87: the unit's x87 review list is empty. The float arithmetic it has was
checked in the assembly: UpdateManualAttenuation (the three differences
stored as floats for FastLength3, the distance less the minimum stored as a
float, the range max - min kept on the stack, `ftol` of (range - d) *
volume / range), WaveBankStream::FadeTo and UpdateFade (the game time
stored as a float, the end time `now + 0.5` stored, the interpolation
target + (start - target) * (0.5 - (now - start)) / 0.5 on the stack into
`ftol`), WMAStream::UpdateFade (the tick count times 0.001f on the stack,
the rate stored with a non-popping store and used unrounded for the base),
SetDopplerFactor (ordered compares). The compares keep the original's
polarity for NaN (`!(x >= end)` where the original's `test ah,1` takes the
unordered case as "less").

## Functions

### SoundMgr (SoundMgr.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SoundMgr::SoundMgr` | `0x0002f9d0 SoundMgr::SoundMgr` | verified | the "SoundMgr" heap (CreateHeap each time, as the original), listener at 0 facing +Z with +Y up, distance, rolloff and doppler factors 1, headroom 0, the master volumes SFX 0xc000, Speech 0xffff, Music 0x8000 (through SetMasterVolume with no DirectSound: the map only), the duck count 0 and +0x68 = 0x11 (read by nothing found) |
| `SoundMgr::~SoundMgr` | `0x0002f430 SoundMgr::~SoundMgr` | verified | Shutdown, then the members |
| `SoundMgr::lock`, `unlock` | `0x0002d7d0 SoundMgr::Lock`, `0x0002d7f0 SoundMgr::Unlock` | verified | the critical section 0x3674f4 only while there is a DirectSound object; a recursive mutex (Close locks inside Lock, as the critical section allows) |
| `SoundMgr::directSound` | `0x0002d810 SoundMgr::GetDirectSound` | verified | |
| `SoundMgr::getListenerPosition`, `getListenerVelocity` | `0x0002d820`, `0x0002d850` | verified | the position needs DirectSound, the velocity does not |
| `SoundMgr::endFrameStats` | `0x0002d880 SoundMgr::EndFrameStats` | verified | the 2D and 3D play counts to last frame's, then the stopwatches 0x367548, 0x367578, 0x3675a8, 0x3675d8, 0x367510 reset in that order (B01's `statics::soundStopwatches`) |
| `SoundMgr::createVoicePools` | `0x0002d8e0 SoundMgr::CreateVoicePools` | verified | 4 mix (type 3), 60 3D (type 2), 174 2D (type 1) voices in that order, the marks 0 |
| `SoundMgr::newResource` | `0x0002da40 SoundMgr::NewResource` | verified | |
| `SoundMgr::allocVoice`, `allocMixVoice`, `alloc3DVoice`, `alloc2DVoice` (`allocFromPool`) | `0x0002de40 SoundMgr::AllocVoice`, `0x0002dcd0`, `0x0002dab0`, `0x0002dbc0` | verified | needs DirectSound; the voice at the high mark when it is free (mark + 1); else the first free one (the mark raised to its index, not past it); else the first voice in pool order with priority ≤ the request, released (its holder told) and taken; then flags = allocated exactly, the priority set. A type outside 1-3 fails |
| `DSStreamPoolEntry::flush` | `0x0002dde0 DSStreamPoolEntry::Flush` | verified | Discontinuity, resume when paused, FlushEx asynchronous, wait while playing, free |
| `SoundMgr::setListenerPosition`, `setListenerVelocity`, `setListenerOrientation` | `0x0002de90`, `0x0002df10`, `0x0002df90` | verified | deferred; the orientation is Transform::GetPosDir (core) |
| `SoundMgr::setDopplerFactor` | `0x0002e030 SoundMgr::SetDopplerFactor` | verified | x87: only 0 < f < 10 (ordered; NaN refused), deferred, kept at +0xb0 |
| `SoundMgr::setGlobalHeadroom` | `0x0002e090 SoundMgr::SetGlobalHeadroom` | verified | -42..0 dB; steps = dB / -6 truncated, SetMixBinHeadroom on bins 4, 5, 0, 1, 2, 3 in that order, each must succeed; steps × -6 kept |
| `SoundMgr::downloadEffectsImage` | `0x0002e140 SoundMgr::DownloadEffectsImage` | deviation | the file is opened (read, whole file) through the game's file system and must exist, as the original; the DSP image itself is not run (the mixer has no DSP; [audio](audio.md) Missing) |
| `SoundMgr::releaseDSStream` | `0x0002e210 SoundMgr::ReleaseDSStream` | verified | |
| `SoundMgr::destroyWaveBanks` | `0x0002e250 SoundMgr::DestroyWaveBanks` | verified | each bank deleted (its destructor unlists it), the OS heaps' shrink given back. OpenMA: a null entry is dropped (the original would loop) |
| `SoundMgr::update` | `0x0002e2e0 SoundMgr::Update` | verified | stopwatch 0x367510; with DirectSound: each active voice (the next node read first): allocated and not playing → released when release-requested or (flag 4 and not pending start); playing → UpdateManualAttenuation; the three marks recomputed (one past the last allocated voice); CommitDeferredSettings; DoWork |
| (same) | | openma | publishes the game time the stream thread's fades read (see `streamClock` below) |
| `SoundMgr::pauseAll` | `0x0002e420 SoundMgr::PauseAll` | verified | bit 0 the streams (under the lock), bit 1 the allocated active voices; true with DirectSound |
| `SoundMgr::duckAll`, `unduckAll` | `0x0002e4b0 SoundMgr::DuckAll`, `0x0002e540 SoundMgr::UnduckAll` | verified | nesting count; on 0 → 1 every stream ducked (under the lock) and every allocated active voice; the reverse on 1 → 0. DuckAll returns false whatever happens, as the original |
| `SoundMgr::destroyAllStreams` | `0x0002e5e0 SoundMgr::DestroyAllStreams` | verified | under the lock; each stream deleted (its destructor closes it and unlists it). OpenMA: a listed stream that is not open is dropped (the original would loop) |
| `SoundMgr::streamThreadProc`, `runStreamUpdates` | `0x0002e630 SoundMgr::StreamThreadProc` | deviation | Sleep(33), every stream's Update under the lock, until the stop flag (0x3674f0). The flag is cleared by StartStreamThread before the thread starts rather than by the thread (the original's order races with Shutdown) |
| `SoundMgr::startStreamThread` | `0x0002e6a0 SoundMgr::StartStreamThread` | verified | once; `setStreamThreadEnabled(false)` (OpenMA, tests) leaves the updates to `runStreamUpdates` |
| `SoundMgr::masterVolume` | `0x0002e6e0 SoundMgr::GetMasterVolume` | verified | 0 for a type never set |
| `SoundMgr::findResource` | `0x0002e730 SoundMgr::FindResource` | verified | null for hash 0 |
| `SoundMgr::freeAllResources` | `0x0002e780 SoundMgr::FreeAllResources` | verified | the first resource of the map unloaded (which unlists it) and freed, until empty. The map is a `std::unordered_map` (STLport hash_map replaced): the order the resources are freed in differs, which nothing observes |
| `SoundMgr::destroyVoicePools` | `0x0002e7f0 SoundMgr::DestroyVoicePools` | verified | mix, 3D, 2D voices deleted in pool order, the marks 0, then FreeAllResources |
| `SoundMgr::destroyDSStreamPool` | `0x0002e9c0 SoundMgr::DestroyDSStreamPool` | verified | per entry: an asynchronous FlushEx when playing and the wait, Release, the packets freed |
| `SoundMgr::unregisterStream`, `unregisterWaveBank`, `removeActiveVoice` | `0x0002ea90`, `0x0002eb00`, `0x0002ebb0` | verified | the first matching node; the streams under the lock; the bank's with the OS-heap move |
| `SoundMgr::createStream` | `0x0002ede0 SoundMgr::CreateStream` | verified | a bank entry: a WAVEBank stream on the bank's file (WaveBank+8) with the entry's offset, size and a copy of its format, listed before SetVolumeType and SetMasterVolume(GetMasterVolume(type)); a loose file: File::Exists, MakeAbsolute, the drive file opened, a WAVEBank stream then a WMA stream tried, listed after the volume calls |
| (same) | | deviation | the WAVEBank stream gets no format for a loose file, which the original dereferences (a fault on the Xbox); the port's Open refuses it, so a loose file can only become a WMA stream. The list is pushed under the lock (the original does it without, racing with the stream thread). CreateFileA on a path without a drive is not served (inferred: XAPI resolved it to the title's drive); retail data never takes the loose path. A resource found by the hash that is a loose file PlaySample loaded (no bank) gives the stream no file and Open fails (the original reads the file handle through the null bank pointer) |
| `SoundMgr::acquireDSStream` | `0x0002f070 SoundMgr::AcquireDSStream` | verified | the format rebuilt with XAudioCreateAdpcmFormat / XAudioCreatePcmFormat (`WaveFormat::xboxAdpcm` / `pcm`); a free entry with the packet count and channel count re-formatted (result ignored) and taken; else a new stream (maxAttachedPackets, the format) listed |
| `SoundMgr::createWaveBank` | `0x0002f1a0 SoundMgr::CreateWaveBank` | verified | listed at once |
| `SoundMgr::shutdown` | `0x0002f230 SoundMgr::Shutdown` | verified | the streams destroyed (when any), the master volumes forgotten (the map cleared: GetMasterVolume gives 0 after it), the active voices dropped, the thread stopped and joined, the voices and resources, the DS stream pool and the banks destroyed, DirectSound let go (the mixer is the app's), the OS-heap shrink given back |
| `SoundMgr::removeResource` | `0x0002f330 SoundMgr::RemoveResource` | verified | the first map entry holding the resource erased |
| `SoundMgr::init` | `0x0002f4f0 SoundMgr::Init` | verified | true when already made; DirectSoundCreate (the mixer given by `setMixer`, OpenMA), headroom -6, the effects image `Sound\Images\DsMinFX.bin`, any failure → Shutdown and false; XGetAudioFlags & 0x10002 with AV pack 0, 1 or 4 sets the digital output (`setXboxAudioConfig`, OpenMA; a stereo console by default); the stream thread; the pools; the OS-heap growth charged to "SoundMgr" |
| `SoundMgr::playSample` | `0x0002f610 SoundMgr::PlaySample` | verified | no DirectSound or voice type 0: false; types 1 and 2 need a name: hash, FindResource, else a new resource loaded as a loose file (Unload and free on failure) and registered; AllocVoice, BindResource (a failure leaves the voice allocated and not listed, as the original); AddRef; SetPendingStart, SetVolumeType, SetMasterVolume(GetMasterVolume), listed (0x0002ed20, an STLport push_back) |
| `SoundMgr::setMasterVolume` | `0x0002f730 SoundMgr::SetMasterVolume` | verified | the map (also without DirectSound); with it, the streams of the type (under the lock) and the allocated active voices of the type (the voice's +0x14 through the shared getter 0x0002fba0); returns false always, as the original |
| `SoundMgr::registerBankEntry` | `0x0002f7f0 SoundMgr::RegisterBankEntry` | verified | the ForEachEntry callback (bank, entry, manager): a resource for a hash none has yet; a loose file or an earlier bank keeps its own |
| `SoundMgr::loadWaveBank` | `0x0002f920 SoundMgr::LoadWaveBank` | verified | CreateWaveBank, Open, ForEachEntry(RegisterBankEntry) or delete; the OS-heap growth charged |
| `SoundMgr::streamClock`, `publishStreamClock` | the game clock 0x364610 | deviation | the stream thread's fades read the game time `update()` last published (an atomic copy) rather than the global Timer::Tick writes, which the original reads unsynchronised; it can be one frame older than the original's reading, within the thread's own 33 ms jitter |
| `SoundMgr::setMixer`, `setFileManager`, `setXboxAudioConfig`, `setStreamThreadEnabled`, the state getters, `poolVoice` | | openma | |
| `sound::osUsageMark`, `chargeOsGrowth`, `returnOsShrink` | the `0x0001ddb0` / AddUsage / RemoveUsage sequences of Init, Shutdown, LoadWaveBank, DestroyWaveBanks, UnregisterWaveBank, the stream's Open and Cleanup, the bank's AllocContiguous and FreeContiguous | verified | the OS and OS\Slack heaps' bytes before and after, the difference moved to or from the sound heap (one instance counted each time, as the original). The port's system memory is the C++ allocator's, so the differences are those of `mem::alloc` calls in between |

### SoundVoice (SoundVoice.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SoundVoice::SoundVoice`, `~SoundVoice` | `0x00030b60 SoundVoice::SoundVoice`, `0x00030bd0 SoundVoice::~SoundVoice`, `0x00030f60` (deleting) | verified | Subject, Reset, CreateBuffer(type); Release(0), the buffer released |
| `isAllocated`, `markAllocated`, `isPendingStart`, `setPendingStart`, `testFlag4`, `isReleaseRequested` | `0x0002ff90`, `0x0002ffa0`, `0x0002ffb0`, `0x0002ffc0`, `0x0002ffd0`, `0x0002ffe0` | verified | MarkAllocated sets the flags to exactly 1. Flag 4 has no setter in the executable that was found |
| `enableManualAttenuation` | `0x0002fff0 SoundVoice::EnableManualAttenuation` | verified | allocated 2D voices |
| `setPriority`, `priority` | `0x00030010`, `0x00030020` | verified | |
| `notifyChanged` | `0x00030030` | verified | calls a getter on the resource (0x0006b910) and drops the result (a debug print compiled out); the port does nothing. The same dropped call sits in Play, Stop, Set3DMode, Release, SetLooping, ClearLooping, SetVolume, SetMasterVolume, SetVolumeType, the distance, position and velocity setters |
| `reset` | `0x00030050 SoundVoice::Reset` | verified | master 0xffff, the six bin levels and +0x60 0xffff, flags, volume, type of volume, rate, duration 0, +0x1c 0x2000, priority 1, 3D mode 1, cone angles 360, +0x74 1.0, velocity 0, distances 1 and 1e9, position 0, resource null; the voice type, owner and buffer kept |
| `play` | `0x00030130 SoundVoice::Play` | verified | allocated, not a mix voice; the manager's 3D count (types 2 and 3) or 2D count; PlayEx from the start, looping with flag 0x10; pending start cleared on success |
| `stop` | `0x000301e0 SoundVoice::Stop` | verified | a mix voice refuses; true at once once stop was issued (0x8000) |
| `isPlaying`, `isPaused` | `0x00030240`, `0x00030280` | verified | a mix voice plays and is never paused; else GetStatus bits 0 and 1 |
| `set3DMode` | `0x000302c0 SoundVoice::Set3DMode` | verified | 3D and mix voices; 0 → DISABLE, 1 → NORMAL, 2 → HEADRELATIVE, deferred |
| `release` | `0x00030340 SoundVoice::Release` | verified | stopwatch 0x367578; not allocated: flag 2 only; else the observers told (event 0), unlisted, a playing buffer stopped (StopEx, immediate) and waited for (not for a mix voice), 2D headroom 600, else max distance 1e9 and min 1 deferred and headroom 0, the resource's DecRef, Reset, volume -10000 mB (sent also without a buffer) |
| `setLooping`, `clearLooping` | `0x00030480`, `0x000304a0` | verified | |
| `setHeadroom` | `0x000304c0 SoundVoice::SetHeadroom` | verified | 0..10000 |
| `setMixBinLevels` | `0x000304f0 SoundVoice::SetMixBinLevels` | verified | allocated 2D voices; bins 0-5 in millibels; SetMixBins (result ignored), SetMixBinVolumes decides; the levels kept |
| `setVolume`, `setMasterVolume` | `0x00030610 SoundVoice::SetVolume`, `0x00030690 SoundVoice::SetMasterVolume` | verified | 0..0xffff; kept; unless manual attenuation: MulDiv(volume, master, 0xffff), `>> 1` when ducked, the table (`audio::volumeToMillibels`), SetVolume must succeed |
| `setVolumeType` | `0x00030710 SoundVoice::SetVolumeType` | verified | |
| `setOutputMixVoice` | `0x00030740 SoundVoice::SetOutputMixVoice` | verified | null: out; else only into a mix voice; flag 0x400 on success |
| `setMinDistance`, `setMaxDistance` | `0x000307a0`, `0x00030800` | verified | sent (deferred) for 3D and mix voices, kept for every allocated voice (2D voices use them for the manual attenuation) |
| `setVelocity`, `setPosition` | `0x00030860`, `0x00030900` | verified | stopwatches 0x3675d8 and 0x3675a8; the velocity only for 3D and mix voices; the position kept for 2D voices without a call |
| `createBuffer` | `0x000309b0 SoundVoice::CreateBuffer` | verified | 1 and 2: PCM mono 48 kHz 16-bit placeholder (2 with CTRL3D); 3: CTRL3D \| MIXIN without a format; other types make none |
| `updateManualAttenuation`, `attenuatedVolume` | `0x00030a50 SoundVoice::UpdateManualAttenuation` | verified | x87 (see Scope): d = (float)(FastLength3((float)(p - l)…) - min); v = MulDiv(volume, master, 0xffff); d ≥ 0 or NaN: beyond max (ordered) 0, else for range = max - min > 1, ftol((range - d) · v / range); `>> 1` when ducked; the table. `attenuatedVolume` is the arithmetic split out for tests |
| `pause` | `0x00030c40 SoundVoice::Pause` | verified | refused when already in the state asked or without a buffer |
| `duck`, `unduck` | `0x00030ca0 SoundVoice::Duck`, `0x00030cd0 SoundVoice::Unduck` | verified | Duck flags any voice but an allocated mix voice (also one not allocated) and re-applies the volume; Unduck only a ducked allocated one |
| `bindResource` | `0x00030d00 SoundVoice::BindResource` | verified | stopwatch 0x367548; types 1 and 2: the resource kept, the rate, the duration MulDiv(size, 8000, bits · channels · rate), flag 0x200 when both loop points are set, flag 0x2000 (ADPCM, cbSize 2 and 64 samples per block) or 0x1000 (PCM), SetFormat, SetBufferData, for 3D the rolloff curve (`ds3d::kGameRolloffCurve`, deferred) and bins 6, 8, 7, 9, 2, 10 at 0; ducked at once while the manager is ducked; type 3 succeeds with nothing |
| (same) | | deviation | the buffer gets the resource's data decoded (`SoundResource::decoded`, the mixer's input) rather than the game's memory; a streamed bank entry, whose data pointer is the table's tool garbage in the original, has no data and fails to bind. A missing resource or format fails (the original reads through the null pointer) |
| `lastMillibels`, `setFlags`, the getters | | openma | the last millibels sent (tests) |

### SoundResource (SoundResource.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SoundResource::SoundResource` | `0x0002fcd0 SoundResource::SoundResource` | verified | the "SoundMgr\Resource" heap made on first use |
| `decRef`, `addRef` | `0x0002fb80 SoundResource::DecRef`, `0x0002fb90 SoundResource::AddRef` | verified | not below 0; DecRef returns whether it was above |
| `size`, `loopStart`, `loopEnd`, `format`, `bank`, `data`, `offset` | `0x0002fba0`, `0x0002fbb0`, `0x0002fbc0`, `0x0002fbd0`, `0x00071640`, `0x00071680`, `0x00070b30` | verified | /OPT:ICF getters (+0x14, +0x20, +0x24, +0x1c, +0x08, +0x10, +0x18) other classes share; the format is kept by value (a pointer into the bank table or a block in the original) |
| `initFromBankEntry` | `0x0002fd30 SoundResource::InitFromBankEntry` | verified | refused for a null bank or entry or when data is set; the bank's AddRef (slot 6); data, offset, hash, format, size, loop start, loop end = start + length |
| (same) | | deviation | a streamed entry's data is none (the original copies the table's garbage pointer) |
| `unload` | `0x0002fd90 SoundResource::Unload`, `0x0002fec0` (a jump to it) | verified | unlisted from the manager, a loose file's data freed or the bank's Release (slot 7), every field 0 |
| `loadPcm`, `loadAdpcm` | `0x0002fbe0 SoundResource::LoadPCM`, `0x0002fc60 SoundResource::LoadADPCM` | verified | the data size, the format, the data (a block of at least 1 byte, as mgAlloc gives), the smpl loop for PCM only |
| `loadFromWaveFile` | `0x0002fdf0 SoundResource::LoadFromWaveFile` | verified | PCM (1) or Xbox ADPCM (0x69), else false |
| `loadFile` | `0x0002fed0 SoundResource::LoadFile` | verified | a name, StreamIO::Open(read) through the game's file system, the hash of the name on success |
| (same) | | deviation | the loose file's format and data come from the C++ allocator rather than mgAlloc on "SoundMgr\Resource" (the heap gets no charge) |
| `decoded` | | openma | the data decoded once for the mixer, shared by the voices |

### Streams (SoundStream.h, WaveBankStream.h, WMAStream.h, FileMediaObject.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SoundStream` (destructor, slots 4-18) | `0x00030f80 SoundStream::~SoundStream`, `0x00030f90` (deleting), vtable 0x2e9af8 | verified | derives from Subject (slots 1-3); slots 4-18 pure |
| `WaveBankStream::WaveBankStream`, `~WaveBankStream` | `0x00031d60`, `0x00032970`, `0x000329f0` (deleting) | verified | the "SoundMgr\Stream" heap on first use; volume 0, master = GetMasterVolume(2), type 2; the destructor closes an open stream under the lock |
| `WaveBankStream::open` | `0x00032610 WaveBankStream::Open` | verified | PCM or ADPCM; AcquireDSStream(format, 4), the entry's packet slots made once (allocZeroed 0x30) and shared by whoever reuses the DS stream; the channels; all bins at 0xffff; the file reader (4 packets); offset, size, remaining, position 0; the packet size; the buffer (4 packets); the reader at the offset; ResetPackets; flags = open; the OS growth to the stream heap; Cleanup on failure |
| (same) | | deviation | no format is refused (CreateStream's loose path; see CreateStream) |
| `WaveBankStream::close` | `0x000327a0 WaveBankStream::Close` | verified | under the lock: observers told, unlisted, Cleanup |
| `WaveBankStream::play`, `stop` | `0x00031e00`, `0x00031e40` | verified | requests under the lock (loop flag 4, playing 0x20); Stop flags 0x10 and an asynchronous FlushEx, returning whether it was playing |
| `WaveBankStream::setMixBinVolumes`, `applyMixBinVolumes` | `0x000327e0`, `0x00032140` | verified | 1 channel: FL FR FC BL BR; 2 or 4: FL FR BL BR; 6: all six; others refused; SetMixBins and SetMixBinVolumes |
| `WaveBankStream::fadeTo` | `0x00031e90 WaveBankStream::FadeTo` | verified | x87; 0..0xffff; under the lock: to the volume it has, nothing except that 0 requests the stop; with no time (≤ 0 or NaN) at once (fade flags cleared, MulDiv with the master, halved when ducked); else the fade requested to the target with the duration **0.5 s whatever is asked** (the quirk), stop-when-silent when asked |
| `WaveBankStream::getVolume` | `0x00031f80 WaveBankStream::GetVolume` | verified | the faded volume (master applied) while fading, else the volume. OpenMA: read under the lock |
| `WaveBankStream::setMasterVolume` | `0x00031fb0` | verified | 0..0xffff, under the lock, applied at once |
| `WaveBankStream::setVolumeType`, `volumeType` | `0x001946e0`, `0x00031b10` (shared setter and getter of +0x34) | verified | OpenMA: the setter under the lock |
| `WaveBankStream::duck`, `pause`, `isPaused`, `isPlaying` | `0x00032020`, `0x00032080`, `0x000320e0`, `0x00032110` | verified | Duck sets 0x200 \| 0x400 (applied at the next update), unduck clears only 0x200; Pause is a request (playing streams only); IsPaused is the DS stream's paused state (0x40), IsPlaying 0x20, both read under the lock |
| `WaveBankStream::computePacketSize` | `0x00031b20 WaveBankStream::ComputePacketSize` | verified | unit blockAlign × 512, 0x800 when blockAlign is 4 or the unit is smaller; MulDiv(avgBytesPerSec, 150, 1000) at least one unit, rounded down to units (5.1 music 86016, mono ADPCM 18432) |
| `WaveBankStream::resetPackets` | `0x00031b60` | verified | every slot: size = packet size, status 0, state 0xadeadcab |
| `WaveBankStream::findReadyPacket` | `0x00031bc0` | verified | before the end of the data the first slot not E_PENDING; after it the first read (0xdeadbeef) not E_PENDING |
| `WaveBankStream::readPacket` | `0x00031c30 WaveBankStream::ReadPacket` | verified | the last packet holds what is left (its read rounded up to 0x800); state 0xdeadbeef; Verify "Invalid packet Size!" (StreamXBoxWAVEBank.cpp line 0x44e); the read issued; position and remaining moved by the slot's size; at the end Discontinuity and end-of-data, or, looping, back to the entry's start; a failed read (not E_PENDING) frees the slot |
| (same) | | deviation | the read stays inside the stream's buffer (a format whose unit is not a multiple of 0x800 could make the original read past it) |
| `WaveBankStream::submitPacket` | `0x00032550 WaveBankStream::SubmitPacket` | verified | Verify line 0x495; the slot free again (0xadeadcab), or 0 after the end of the data; Process to the DS stream with the slot's status word; the size back to the packet size; flag 0x1000 |
| `WaveBankStream::updateFade` | `0x00032320 WaveBankStream::UpdateFade` | verified | x87; while playing and not asked to pause: now = (float)game time; a requested fade starts (start, end = (float)(now + 0.5), last update 0); when the time moved: fading before the end (NaN counts as before) ftol(target + (start - target) · (0.5 - (now - start)) / 0.5) times the master; at the end the target, the stop when silent; halved when ducked; set. Then, when nothing was set and the volume is marked, MulDiv(the faded volume — master applied a second time, as the original — or the volume, master), halved and kept marked while ducked, else unmarked |
| `WaveBankStream::cleanup` | `0x000324a0 WaveBankStream::Cleanup` | verified | the reader flushed and released, the DS stream back to the pool, the buffer freed, the OS shrink from the stream heap, flags 0 |
| `WaveBankStream::update` | `0x00032830 WaveBankStream::Update` (no Ghidra function; Ghidra's `0x00032860` is its middle) | verified | open only; UpdateFade; a pause request pauses the DS stream once (0x40), no request resumes it; paused: done; the reader's DoWork; playing and not stopping: free slots read, read slots submitted (a submit failure returns false); end of data with a packet submitted and the DS stream no longer playing: the stop requested; stop requested and not playing: flags = open |
| (same) | | deviation | a played slot of a stream that ended (state 0) found again after a new Play ends the loop; the original finds it forever and hangs the stream thread |
| `WaveBankStream::lastMillibels` and the getters | | openma | |
| `WMAStream::WMAStream`, `~WMAStream` | `0x00031120`, `0x00031880`, `0x00031af0` (deleting) | verified | volume 0xffff, master GetMasterVolume(2), type 2; the destructor is Close |
| `WMAStream::isAsfFile` | `0x00031000 WMAStream::IsAsfFile` | verified | the 16 bytes at the file's start (the position the original reads and restores) are the ASF header GUID |
| `WMAStream::open`, `cleanup` | `0x000311a0 WMAStream::Open`, `0x000310d0 WMAStream::Cleanup` | verified | an ASF file, the 64 KiB buffer, flags = open; Cleanup releases the decoder and DS stream, frees the buffer, closes the file |
| `WMAStream::close` | `0x00031200 WMAStream::Close` | deviation | Flush, then the wait: the original waits while the stream plays or is paused; the mixer keeps a paused stream paused after a flush, so the port waits while it plays (inferred: the XDK's flush ends the pause); only with a DS stream (the original calls through the null pointer when Update never made one) |
| `WMAStream::play`, `stop`, `fadeTo`, `setMasterVolume`, `getVolume`, `setVolumeType`, `volumeType`, `duck`, `pause`, `isPaused`, `isPlaying` | `0x00030fb0`, `0x00031260`, `0x00031280`, `0x000312d0`, `0x00031310`, `0x00030fe0`, `0x00030ff0`, `0x00031330`, `0x00031370`, `0x000313b0`, `0x000313d0` | verified | named by slot (the audio map's guess, confirmed by the slot meanings and bodies): Play and Stop are requests, FadeTo keeps the duration, SetMasterVolume keeps a master volume nothing uses and re-requests the current volume unless fading, Duck sets 0x400 \| 0x800, IsPaused is the pause request (bit 4) |
| `WMAStream::setMixBinVolumes`, `applyMixBinVolumes` | `0x000319c0`, `0x000313f0` | verified | as the WAVEBank stream's |
| `WMAStream::updateFade` | `0x000315d0 WMAStream::UpdateFade` | verified | x87; rate = (target - volume) / duration (stored, used unrounded), base = volume - rate · t, end = t + duration, t = GetTickCount (as unsigned) × 0.001f; v = ftol(t · rate + base) until the end; the duck halving and the mark as the WAVEBank stream's |
| (same) | GetTickCount (XAPI) | deviation | the tick count is OpenMA's steady clock in ms from its first reading |
| `WMAStream::decodePacket`, `submitPacket` | `0x00031750`, `0x00031810` | verified | as read: a packet decoded in full, or the end of a stream that does not loop, requests the stop; a looping stream Flushes the decoder and fills the rest |
| `WMAStream::lazyCreate`, `createWmaDecoder` | `0x000318e0 WMAStream::LazyCreate`, WMADEC `0x002b0f29 WmaCreateDecoder` | deviation | OpenMA has no WMA decoder: the creation fails and Update returns false, so a WMA stream never plays (the original's class is only reachable for loose WMA files, which the retail data has none of). Ported as read otherwise: the decoder-made bit (the sign) is tested but never set, so the original makes the decoder again each update |
| `WMAStream::update` | `0x00031a10 WMAStream::Update` | verified | LazyCreate, UpdateFade, the play request, the pause as the WAVEBank stream's (but packets keep being fed while paused), the first slot not E_PENDING decoded and submitted until all are, the stop resets the flags to open and +0x6c |
| `FileMediaObject` | DSOUND `0x00293328 XFileCreateMediaObjectAsync`, slots 4-7 and 9 of vtable 0x31a380 | inferred | class O: Process queues a read at the reader's position (status E_PENDING), DoWork completes the queued reads (S_OK), Flush cancels them (E_ABORT), Seek is FILE_BEGIN. Inferred: every read issued in one stream update has completed by the next (the DVD reads a packet in far less than 33 ms) |

### Wave banks and WAV files (WaveBank.h, WaveFile.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `WaveBankBase` (slots) | `0x00032a10` (constructor), `0x00032a20` (deleting destructor), vtable 0x2e9c44 | verified | slots 1-11 pure |
| `WaveBank::WaveBank`, `~WaveBank` | `0x000331d0 WaveBank::WaveBank`, `0x00032ec0 WaveBank::~WaveBank`, `0x00033020` (deleting) | verified | the "SoundMgr\WaveBank" heap on first use, alignment 0x800; the destructor as Close |
| `WaveBank::openSlot1`, `openSlot2`, `openSlot4` | `0x00032bf0`, `0x0006bd50`, `0x0021cca0` | verified | return false (six, three and one argument; shared bodies) |
| `WaveBank::open` | `0x00033040 WaveBank::Open` | verified | the drive file; 0x1c header bytes (magic 0x64310201, `audio::parseD1BankHeader`); the table at its offset and size; a resident block when its size is not 0 (AllocContiguous); on success the alignment, the entries, BuildIndex; the file closed and opened again for streaming, whose failure closes the bank |
| (same) | | deviation | the table must hold its count's entries (`audio::parseD1BankEntries`; the original walks past a short table); the unbuffered handle is not closed by the original's Close, the port lets the file go with the bank |
| `WaveBank::close` | `0x00032e20 WaveBank::Close` | verified | unlisted, the index, resident block and table freed; returns false |
| `WaveBank::addRef`, `release` | `0x00032a40`, `0x00032a50` | verified | Release not below 0, returns the count |
| `WaveBank::entryCount` | `0x0002fbd0` (shared getter of +0x1c) | verified | |
| `WaveBank::findEntry(hash)`, `findEntry(path)` | `0x00032c00`, `0x00032a60` | verified | the path through `crc32::hashStringNoCase` |
| `WaveBank::forEachEntry` | `0x00032a90 WaveBank::ForEachEntry` | verified | no callback: false; (bank, entry, context) in table order until false; true |
| `WaveBank::buildIndex` | `0x00032f50 WaveBank::BuildIndex` | verified | every entry indexed by hash in table order (a later one replaces), a resident entry's data at block + offset |
| (same) | | deviation | a resident entry outside the block has no data, one running past its end is cut at the end (the original's pointer runs past the block) |
| `WaveBank::allocContiguous`, `freeContiguous` | `0x00032ae0 WaveBank::AllocContiguous`, `0x00032b70 WaveBank::FreeContiguous` | verified | the OS-heap moves to and from the bank heap; the memory is the C++ allocator's (the original's contiguous physical memory, MA 0x002631e0, is a D3D-section allocator) |
| `WaveFile::WaveFile`, `close` | `0x00033270`, `0x000332a0 WaveFile::Close` | deviation | Close drops the reference Open took (StreamIO::AddRef, `0x000243f0`, and the count in StreamIO::Close); the vfs module keeps no count, so the port lets the stream go without closing it — its opener closes it, as in the original |
| `WaveFile::formatTag`, `getFormat` | `0x000332b0`, `0x000332c0` | verified | -1 / false when not open |
| `WaveFile::findChunk` | `0x00033300 WaveFile::FindChunk` | verified | from the first chunk; the padding byte of an odd chunk is not skipped, as the original |
| `WaveFile::open` | `0x00033360 WaveFile::Open` | verified | RIFF/WAVE at the stream's position, the fmt chunk's 18 bytes, the position put back |
| `WaveFile::readLoop` | `0x00033400 WaveFile::ReadLoop` | verified | the smpl header (0x24 bytes), when it counts a loop the first loop's start (+8), end (+0xc), play count (+0x14) |
| `WaveFile::findData`, `getDataSize`, `readData` | `0x00033480`, `0x000334d0`, `0x00033530` | verified | the data chunk once; FindData also needs a non-empty chunk; ReadData reads from the current position (where finding the chunk left the stream) and does not check the read |

### Foundations and others the unit touched

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `mulDiv` | XAPI `0x001f4570 MulDiv` | fixed | class M (a replaced library whose result matters): \|a\| · \|b\| + (\|c\| SAR 1), -1 when the high dword reaches \|c\| (also for c = 0), the sign from the operands', -1 when the unsigned quotient has bit 31 set whatever the sign. Review fix: a negative quotient of exactly 2^31 returned INT32_MIN; the library's NEG then JG refuses it (NEG of 0x80000000 sets SF and OF), so it is -1 (no volume reaches it) |
| the objects the sound code allocates on its heaps | `operator_new_heap` / `mgAlloc` in CreateVoicePools (`0x0002d8e0`: the three pool arrays and 238 voices of 0x90 bytes on "SoundMgr"), NewResource (`0x0002da40`, 0x2c), CreateWaveBank (`0x0002f1a0`, 0x38), AcquireDSStream (`0x0002f070`, 0x14), WaveBankStream::Open (`0x00032610`, the packet slots on "SoundMgr\Stream"), WaveBank::Open (`0x00033040`, the entry table on "SoundMgr\WaveBank") | deviation | the heaps are made as the original's (E01's `mem::createHeap`), but these objects come from the C++ allocator, so the heaps' byte counts lack them (as E07's `SceneNode::operator new`); the OS-heap moves around system allocations are kept (`sound::chargeOsGrowth`). Found in review |
| `audio::volumeToMillibels` | `0x00033570 VolumeToMillibels` (in this unit's list) | verified | ported by the audio module ([audio](audio.md)); used here |
| `registerE02` | | openma | the unit has no class in the registries and no static initialiser |

Library code the unit's range calls and the port replaces: the STLport
hash_map helpers `0x0002f3c0` (`maybe_ResourceMap::At`, operator[] of the
resource and volume maps), `0x00032e50` (`maybe_WaveBankMap::At`),
`0x0002ebf0`, `0x0002ed40`, `0x0002ed90`, `0x0002f840`, `0x0002f8b0`,
`0x00032c50`, `0x00032d80`, `0x00032dd0`, `0x00032fb0` and the list
push_back `0x0002ed20` (`SoundMgr::AddActiveVoice`) are `std::` containers;
`0x0002f3c0` and `0x00032e50` are in the unit's list. The XDK's DirectSound
calls are the mixer's methods ([audio](audio.md) lists them); XAPI's
CreateThread, Sleep, WaitForSingleObject and the critical section are
`std::thread`, `std::this_thread::sleep_for`, `join` and a recursive
mutex; CreateFileA, ReadFile and SetFilePointer go through the file
manager's drive files.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| WMADEC `0x002b0f29` and the decoder media object | WMA decoding for the WMA stream | a WMA decoder; never needed by the retail data |

## Tests

- `test_muldiv`: rounding of halves for every sign, the volume products,
  the -1 failures, INT32_MIN operands (a quotient of 2^31 refused with
  either sign, the arithmetic SAR of the denominator's half).
- `test_sound_mgr`: constructor defaults and the refusals before Init;
  Init's failures and the forgotten master volumes after Shutdown; the
  pools, the headroom and the digital output; doppler and headroom ranges;
  the listener; LoadWaveBank on a synthetic bank (resources, references,
  resident pointers, a second load); PlaySample from a bank and from a loose
  WAV with a smpl loop; allocation by high mark, first free voice and
  priority stealing with the holder told; the marks Update recomputes; the
  volume model (MulDiv, the table, master volumes per type, nested ducking,
  a voice bound while ducked); the manual attenuation rule worked by hand;
  Update attenuating and releasing; Release; the voice controls (mix
  routing, bins, headroom, pause, stop, PauseAll); Shutdown; WaveFile
  refusing other files.
- `test_sound_streams`: the packet sizes (5.1 music 86016, mono ADPCM 18432,
  the 0x800 rules); the file reader completing at DoWork; streams from a
  bank on pooled DS streams reused by shape; a stream played to its end
  (reads one update ahead of the submits, the short last packet, the stop
  once played); a looping stream and Stop; the 0.5 s fade worked by hand
  at three times and the fade to silence that stops; immediate volume,
  master volume and the duck applied at the next update; pause; loose
  streams (a package file not opened, a drive WAV refused, a drive WMA file
  accepted as a WMA stream that never plays); Shutdown destroying streams;
  the stream thread feeding a stream by itself.
- `test_retail_sound` (game data): the seven banks load with 148, 275, 11,
  7, 7, 275 and 275 entries and one resource per distinct hash; every
  SFX.d1Bank entry binds to a 2D and a 3D voice with its duration and
  decodes to 64 frames per block, the formats as the audio map counts them
  (128 at 22050 Hz, 2 at 11025 Hz, 18 at 2000 Hz); `\Music\Wrapper.wav`
  streams in 86016-byte packets.

## Summary

138 rows: verified 113, fixed 1, deviation 17, inferred 1, open 0, openma 6.
All 182 functions of the unit's list are ported (the five bodies without a
function that are padding have nothing to port, the sixth is
WaveBankStream::Update); the STLport helpers among them are std:: containers.
Missing: 1 row.
