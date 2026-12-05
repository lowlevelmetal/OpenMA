# Parity record: audio (sound data, volume rules, the DirectSound replacement)

Scope: `src/audio/` and `tools/matool/cmd_bank.cpp`; the original's
mgSound bank loader (`0x00032f50`..`0x000331a0`), its volume table and
3D rolloff curve, and the XDK DirectSound library linked into the
executable (section `DSOUND`, `0x00292160`..`0x002b04c0`), which OpenMA
replaces. The game's own sound code (SoundMgr `0x0002d7d0`..`0x00033570`,
ChatterBox, the music controller) is not ported yet: see "Missing". The
format is described in [`docs/formats/d1bank.md`](../formats/d1bank.md).

DSOUND is a replaced library (class O), but where its arithmetic decides
what the player hears (volume codes, distance attenuation, doppler), the
replacement follows the library's own code in the retail executable, cited
`DSOUND 0x...`; those rows are marked inferred, as the record's rules ask
for library behaviour. The x87 ran with 53-bit precision control (see the
numerics map), so x87 intermediates are computed in `double`; FYL2X results
(extended precision) come from `libm::log2`, which can differ in the last
bit and so, rarely, move a truncated millibel value by one.

## Volume.h / Volume.cpp (M)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `audio::volumeTable` | `0x0033db38` (data, 16384 × int16) | verified | `max(-10000, trunc(1000 · log2(i / 16384)))`; all 16384 entries equal the executable's (`ParityAudio.VolumeTableMatchesTheExecutable`, retail-gated) |
| `audio::volumeToMillibels` | `0x00033570 VolumeToMillibels` | verified | index `v >> 2`; above 0xffff the last entry, below 0 the first |
| `audio::attenuationCode` | DSOUND `0x00296fc9` | inferred | per mix bin: `-(volume - headroom + bin volume + 3D terms)`, `<< 6`, unsigned `/ 100`, at most 0xfff; a positive sum wraps to 0xfff (silence) as in the library |
| `audio::attenuationGain` | (MCPX hardware) | inferred | `10^(-code / 1280)`, 0xfff = silence; the hardware's curve is not documented publicly |

## Ds3d.h / Ds3d.cpp (M)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ds3d::kGameRolloffCurve` | `0x0033daf8` (data), set by `0x00030d00 SoundVoice::BindResource` | verified | 16 floats, 0.25 missing and 0.1875 in its place, reproduced; checked against the executable (`ParityAudio.RolloffCurveMatchesTheExecutable`); the game passes it with `DS3D_DEFERRED` |
| `ds3d::gainToMillibels` | DSOUND `0x00294f04` | inferred | -10000 for gain ≤ 0, 0 for gain ≥ 1 (NaN goes on), else `trunc((float)(2000 · log10 gain))` (FLDLG2/FYL2X), not clamped below |
| `ds3d::inverseDistanceMillibels` | DSOUND `0x00294e86` | inferred | 0 for x < 0 or NaN, else `trunc((float)(-2000 · log10(1 + x)))` |
| `ds3d::distanceAttenuation` | DSOUND `0x00295120` | fixed | 0 at or inside min (or NaN); with `DSBCAPS_MUTE3DATMAXDISTANCE` -10000 from max on; distance clamped to max; with a curve of N points, segment = (max − min) / N, index = the low 32 bits of `_ftol2((1/segment) · (d − min))` held below N, linear from 1.0 at min to point 0 at min + segment, then from point k−1 to point k, gain stored as a float and turned into millibels; without a curve `x = (d / min − 1) · listener rolloff · voice rolloff` → `inverseDistanceMillibels`. Review fix: a zero-width range (max = min) makes the product NaN, which `_ftol2` (`0x001d0a50`) turns into the integer indefinite (index 0); the port cast it to int64 directly (undefined behaviour) |
| `ds3d::dopplerPitch` | DSOUND `0x0029554c`, `0x00296ab3` | inferred | 0 for a zero speed, the sentinel -32767 at or above 343 m/s, +4096 at or below -343, else `round(4096 · log2((float)(1 − x / 343)))`, which falls below -4096 near 343; the speed stays on the x87 stack (double), not a float |
| `ds3d::calculate` (distance, direction) | DSOUND `0x002950cd`, `0x00296a42`, `0x00294e5f` | fixed | world-space source minus listener position (the voice's own in head-relative mode), stored as floats; length `sqrt((x² + y²) + z²)` in double, then `1/length` times each component, stored as floats; 0 for the zero vector. Review fix: when a component is exactly `FLT_MAX` the library returns `FLT_MAX` as the distance and leaves the vector unnormalised; the port normalised it |
| `ds3d::calculate` (doppler speed) | DSOUND `0x0029554c` | fixed | velocity (minus the listener's unless head-relative) · direction summed z, y, x, × listener distance factor × voice distance factor × voice doppler factor × listener doppler factor, in that order. Review fix: the velocity differences stay on the x87 stack (double); the port rounded them to float first |
| `ds3d::calculate` (pan) | DSOUND `0x00295745`, `0x0029560e`, `0x00295382`, `0x0029546e` | open | OpenMA: a constant-power pan over the four 3D bins from the direction in the listener's horizontal plane (in double, clamped; a degenerate orientation or a non-finite direction pans straight ahead, so no NaN gain reaches the bins). The library instead derives azimuth and elevation in degrees, picks an HRTF filter pair from them (`0x0029560e`, tables at `0x002aea20` / `0x0029d460`) for the crosstalk bins, splits front and rear (`0x00295382`) and, for voices whose fifth mix bin is the centre (the game's 3D voices), gives the centre `T1[az] · T1[el]` and the front pair `1 − T2[az] · T2[el]` within ±45° (`0x0029546e`, tables `0x0029d180` / `0x0029d238`); not ported, see Missing |

## D1Bank.h / D1Bank.cpp (F)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `audio::parseD1BankHeader` | `0x00033040 WaveBank::Open` | verified | reads 0x1c bytes, checks only the magic 0x64310201 |
| `audio::parseD1BankEntries` | `0x00033040 WaveBank::Open`, `0x00032f50 WaveBank::BuildIndex` | deviation | 48-byte entries; fails when `count × 48` exceeds the table (the original reads `count` entries past a short table) |
| `audio::D1Bank::open` | `0x00033040 WaveBank::Open` | deviation | the table at its offset and size, the resident block when its size is not 0, as the original; also rejects a table, block or entry outside the file (robustness: the original checks only read sizes). The unbuffered re-open for streaming is the byte source's business |
| `audio::D1Bank::find` | `0x00032f50 WaveBank::BuildIndex` | verified | hash map filled in table order, a later duplicate hash wins |
| `audio::D1Bank::findPath` | `0x0001c280 Crc32::HashStrNoCase` | verified | via `core/Crc32` |
| `audio::D1Bank::residentData`, `dataOffset`, `read`, `readAll` | `0x00032f50 WaveBank::BuildIndex` (runtime pointer) | verified | resident data at block + offset; streamed data at the absolute offset. A resident entry that does not lie in this bank's block (one from another bank, or a modified copy) reads nothing (robustness; review fix of an out-of-bounds read) |

## WaveFormat, XboxAdpcm, PcmBuffer (F)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `WaveFormat::read` / `write` | `WAVEFORMATEX` in the bank entry | verified | 18 bytes |
| `WaveFormat::pcm` | DSOUND `0x00294abe XAudioCreatePcmFormat` | inferred | library helper, checked against its code: block align = (channels × bits) / 8, bytes per second = block align × rate, cbSize 0 |
| `WaveFormat::xboxAdpcm` | DSOUND `0x00294b08 XAudioCreateAdpcmFormat` | fixed | block align 36 × channels, bytes per second (rate >> 6) × 36 whatever the channel count, 4 bits, cbSize 2, 64 samples per block (`0x00030d00 SoundVoice::BindResource` rebuilds ADPCM formats this way). Review fix: the port computed bytes per second as rate × align / 64, which is what the banks' headers hold (their tool's value) but not the library's |
| `audio::isPlayableFormat` | `0x0002fdf0` (loose WAV check) | inferred | PCM and Xbox ADPCM only, like the game; the bounds (1..8 channels, 1 Hz..192 kHz) are OpenMA's |
| `adpcm::decode`, `Decoder::step` | (MCPX hardware) | inferred | from the retail data (all 2,520,925 blocks): header sample + 63 nibbles, the 64th is padding; IMA tables; multichannel interleave in 4-byte words per the XDK layout (untested on real data) |
| `adpcm::encode` | none | openma | test and tool helper |
| `PcmBuffer::decode`, `decodeAppend` | (MCPX hardware) | inferred | 8-bit PCM unsigned around 128, 16-bit signed; only whole frames or blocks |

## The DirectSound replacement (O): every call the game makes

`audio::Mixer` has one method per DirectSound call the game makes. The list
is every call into the DSOUND section from the game's code (the call sites
in the pseudocode export, cross-checked with the audio map). Each row gives
the game's caller, so SoundMgr, its voices and the stream classes port
one-to-one onto these methods.

| DirectSound call | DSOUND | Game call sites (MA) | Mixer | Semantics kept |
| --- | --- | --- | --- | --- |
| `DirectSoundCreate` | `0x002948be` | `0x0002f4f0 SoundMgr::Init` | `Mixer()` | one mixer, 48 kHz |
| `IDirectSound_Release` | `0x00292293` | `0x0002f230 SoundMgr::Shutdown` | `~Mixer()` | |
| `IDirectSound_SetMixBinHeadroom` | `0x0029313f` | `0x0002e090 SoundMgr::SetGlobalHeadroom` (bins 4, 5, 0, 1, 2, 3 → 1) | `setMixBinHeadroom` | stored, not rendered (open, see Missing) |
| `IDirectSound_DownloadEffectsImage` | `0x00293118` | `0x0002e140 SoundMgr::DownloadEffectsImage` (`Sound\Images\DsMinFX.bin`) | none | the DSP image is not run; its effects are open (see Missing). The library's lock release after it (`0x002922c4`) is internal |
| `IDirectSound_SetPosition` | `0x00294384` | `0x0002de90 SoundMgr::SetListenerPosition` | `setListenerPosition` | deferred (`DS3D_DEFERRED`) until commit |
| `IDirectSound_SetVelocity` | `0x002943b9` | `0x0002df10 SoundMgr::SetListenerVelocity` | `setListenerVelocity` | deferred |
| `IDirectSound_SetOrientation` | `0x0029433a` | `0x0002df90 SoundMgr::SetListenerOrientation` | `setListenerOrientation` | deferred; used by OpenMA's pan only |
| `IDirectSound_SetDopplerFactor` | `0x00294316` | `0x0002e030 SoundMgr::SetDopplerFactor` (0.33f) | `setDopplerFactor` | deferred; distance and rolloff factors stay 1 (`setDistanceFactor` / `setRolloffFactor` exist, the game never calls them) |
| `IDirectSound_CommitDeferredSettings` | `0x00293b72` | `0x0002e2e0 SoundMgr::Update` | `commitDeferredSettings` | listener and every voice's deferred 3D settings at once |
| `DirectSoundDoWork` | `0x002932ff` | `0x0002e2e0 SoundMgr::Update` | `doWork` | nothing: the mixer runs on the device thread |
| `IDirectSound_CreateSoundBuffer` | `0x00294704` | `0x000309b0 SoundVoice::CreateBuffer` (flags 0, `DSBCAPS_CTRL3D`, `DSBCAPS_CTRL3D \| DSBCAPS_MIXIN`; placeholder PCM 1ch 48 kHz 16-bit) | `createBuffer` | default headroom 600 mB, 0 for 3D and mix-in buffers (DSOUND `0x00294019`); default mix bins by channel count or the 3D set (DSOUND `0x002924d3`) |
| `IDirectSound_CreateSoundStream` | `0x00294905` | `0x0002f070 SoundMgr::AcquireDSStream` (4 packets), `0x000318e0 WMAStream::LazyCreate` (8 packets) | `createStream` | `maxAttachedPackets`, format, mix bins; 2D only (the game's streams are) |
| `IDirectSoundBuffer_SetFormat` | `0x00293b8a` | `0x00030d00 SoundVoice::BindResource` | `setFormat` | |
| `IDirectSoundBuffer_SetBufferData` | `0x002943ee` | `0x00030d00 SoundVoice::BindResource` | `setBufferData` | takes the data decoded (`PcmBuffer::decode`), shared, as the hardware reads the game's memory |
| `IDirectSoundBuffer_Play` | `0x002931cf` | `0x00030130 SoundVoice::Play` (`DSBPLAY_FROMSTART`, `DSBPLAY_LOOPING`) | `play` | from-start rewinds; otherwise resumes where it stopped |
| `IDirectSoundBuffer_Stop` | `0x002931f3` | `0x000301e0 SoundVoice::Stop` | `stop` | keeps the position |
| `IDirectSoundBuffer_Pause` | `0x0029322f` | `0x00030c40 SoundVoice::Pause` | `pause` | `DSBPAUSE_PAUSE` / `DSBPAUSE_RESUME` |
| `IDirectSoundBuffer_GetStatus` | `0x0029324b` | `0x00030240 SoundVoice::IsPlaying`, `0x00030280 SoundVoice::IsPaused`, `0x00030340 SoundVoice::Release` | `getStatus` | `DSBSTATUS_PLAYING`, `PAUSED`, `LOOPING`; a one-shot that reaches its end stops (position back to 0, inferred) |
| `IDirectSoundBuffer_SetVolume` | `0x0029315f` | `0x00030610 SoundVoice::SetVolume`, `0x00030690 SoundVoice::SetMasterVolume`, `0x00030a50 SoundVoice::UpdateManualAttenuation`, `0x00030340 SoundVoice::Release` (-10000) | `setVolume` | millibels, stored unchecked (DSOUND `0x002925ee`) |
| `IDirectSoundBuffer_SetHeadroom` | `0x0029317b` | `0x000304c0 SoundVoice::SetHeadroom`, `0x00030340 SoundVoice::Release` (600 / 0) | `setHeadroom` | millibels subtracted from the volume, stored unchecked (DSOUND `0x0029260a`; the XDK documents 0..10000) |
| `IDirectSoundBuffer_SetMixBins` | `0x00293197` | `0x000304f0 SoundVoice::SetMixBinLevels` (FL FR FC LFE BL BR), `0x00030d00 SoundVoice::BindResource` (3D: 6, 8, 7, 9, 2, 10) | `setMixBins` | up to 8 bins; channel c of C feeds slots [c·N/C, (c+1)·N/C) (DSOUND `0x00296fc9`); bins 0..5 speakers, 6..9 the 3D bins (on the corner speakers, inferred), 10 I3DL2 and 11.. effect sends stored, not rendered |
| `IDirectSoundBuffer_SetMixBinVolumes` | `0x002931b3` | `0x000304f0 SoundVoice::SetMixBinLevels` | `setMixBinVolumes` | per bin id, remembered even for a bin not in the list |
| `IDirectSoundBuffer_SetMode` | `0x00293c26` | `0x000302c0 SoundVoice::Set3DMode` (game 0/1/2 → `DS3DMODE_DISABLE`/`NORMAL`/`HEADRELATIVE`) | `setMode` | Disable skips every 3D term (DSOUND `0x00296fc9`) |
| `IDirectSoundBuffer_SetPosition` | `0x00293c46` | `0x00030900 SoundVoice::SetPosition` | `setPosition` | deferred |
| `IDirectSoundBuffer_SetVelocity` | `0x00293c7b` | `0x00030860 SoundVoice::SetVelocity` | `setVelocity` | deferred |
| `IDirectSoundBuffer_SetMinDistance` | `0x00293c02` | `0x000307a0 SoundVoice::SetMinDistance`, `0x00030340 SoundVoice::Release` (1) | `setMinDistance` | deferred |
| `IDirectSoundBuffer_SetMaxDistance` | `0x00293bde` | `0x00030800 SoundVoice::SetMaxDistance`, `0x00030340 SoundVoice::Release` (1e9) | `setMaxDistance` | deferred |
| `IDirectSoundBuffer_SetRolloffCurve` | `0x00293cb0` | `0x00030d00 SoundVoice::BindResource` (`0x0033daf8`, 16 points, deferred) | `setRolloffCurve` | the curve is copied (the library keeps the pointer; the game's is constant) |
| `IDirectSoundBuffer_SetOutputBuffer` | `0x00293bc2` | `0x00030740 SoundVoice::SetOutputMixVoice` | `setOutputBuffer` | routing replaces the bins with the mix-in buffer's input; leaving drops it and leaves no bins (DSOUND `0x002934a2`, `0x002935d5`) |
| `IDirectSoundBuffer_Release` | `0x002922ae` | `0x00030bd0 SoundVoice::~SoundVoice` | `release` | |
| `IDirectSoundStream_SetFormat` | `0x00293b20` | `0x0002f070 SoundMgr::AcquireDSStream` | `setFormat` | the pooled stream is re-formatted per use; packets already queued keep the channel count they were decoded with (OpenMA decodes at `process`) |
| `IDirectSoundStream_SetVolume` | `0x00293022` | `0x00031e90 WaveBankStream::FadeTo`, `0x00032320 WaveBankStream::UpdateFade`, `0x00031fb0 WaveBankStream::SetMasterVolume`, `0x000315d0 WMAStream::UpdateFade` | `setVolume` | |
| `IDirectSoundStream_SetMixBins` | `0x00293074` | `0x00032140 WaveBankStream::ApplyMixBinVolumes`, `0x000313f0 WMAStream::ApplyMixBinVolumes` | `setMixBins` | 1ch FL FR FC BL BR, 2/4ch FL FR BL BR, 6ch all six |
| `IDirectSoundStream_SetMixBinVolumes` | `0x002930c6` | the same two | `setMixBinVolumes` | |
| `IDirectSoundStream_Pause` | `0x00292def` | `0x0002dde0 DSStreamPoolEntry::Flush` (resume), `0x00031a10 WMAStream::Update` (and the WAVEBank stream's update for its pause flag) | `pause` | `DSSTREAMPAUSE_PAUSE` / `RESUME` |
| `IDirectSoundStream_FlushEx` | `0x002932e7` | `0x00031e40 WaveBankStream::Stop`, `0x0002dde0 DSStreamPoolEntry::Flush`, `0x0002e9c0 SoundMgr::DestroyDSStreamPool` (async) | `flush` | queued packets complete as flushed (`E_ABORT`) and the stream stops at once, so the game's wait for `PLAYING` to clear ends at once (inferred: the asynchronous flush finishes within the next DSP frame on the Xbox) |
| `XMediaObject::Process` | vtable +0x10 | `0x00032550` (WAVEBank packet submit), `0x00031a10 WMAStream::Update` | `process` | the packet's status word reads `E_PENDING` until played (`S_OK`) or flushed; fails past `maxAttachedPackets` |
| `XMediaObject::GetStatus` | vtable +0x0c | `0x0002dde0 DSStreamPoolEntry::Flush`, the stream updates | `getStatus` | `DSSTREAMSTATUS_READY`, `PLAYING`, `PAUSED`, `STARVED` |
| `XMediaObject::Discontinuity` | vtable +0x14 | `0x0002dde0 DSStreamPoolEntry::Flush` | `discontinuity` | nothing to do |
| `XAudioCreatePcmFormat` / `XAudioCreateAdpcmFormat` | `0x00294abe` / `0x00294b08` | `0x000309b0`, `0x0002f070` | `WaveFormat::pcm` / `xboxAdpcm` | |
| `XFileCreateMediaObjectAsync` | `0x00293328` | `0x00032610 WaveBankStream::Open` | none | the stream port reads packets through the bank's byte source (`D1Bank::read`) |
| `WmaCreateDecoder` | `0x002b0f29` | `0x000318e0 WMAStream::LazyCreate` | none | never reached with retail data (audio map 3.5) |

The mixer's level for a voice and bin is `volume − headroom + bin volume`
(+ for 3D voices not in Disable mode: the distance attenuation on every bin,
OpenMA's pan on the four 3D bins), turned into the hardware code and gain
(`attenuationCode`, `attenuationGain`). As in DSOUND `0x00296fc9`, the 3D
terms of the centre and the four 3D bins are summed in 32 bits and kept only
when negative (else 0), while the other bins take the distance term as it
is. Not modelled from that function: the per-bin level table the library's
own pan fills (part of the open pan row) and two terms from a per-voice
I3DL2 state (one on the centre and 3D bins, one on the I3DL2 send); the game
never calls `SetI3DL2Source`, and the `DSI3DL2BUFFER` defaults the library
copies at buffer creation (`0x002af978`) have zero direct and room levels, so
the first is believed to stay 0 (inferred, not traced). 3D voices also get the doppler
shift; the total pitch is held to a signed 16-bit value in 1/4096 octave
(inferred: the MCPX pitch register). Mix-in buffers sum their routed voices
(mono, at the output rate) and are then rendered as 3D voices. The output is
48 kHz in 5.1 (FL FR FC LFE BL BR) or a stereo downmix (centre and backs at
−3 dB, LFE left out; inferred: the game itself moves LFE-only sounds to the
front pair when the console has no digital output, `0x001832a0`). Gain
changes ramp over one output block. `AudioDevice` plays the mixer through
SDL3 (OpenMA-only) on the device the settings page chose, with the page's
master volume as its gain; SDL_AUDIO_DRIVER=dummy keeps it off the speakers.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x0002d7d0`..`0x00033570` SoundMgr, SoundVoice, the voice pools (4 mix / 60 3D / 174 2D), priority stealing, ducking, master volumes, manual 2D attenuation | the game's sound manager on top of `Mixer` | port (audio map 3.1-3.3, 3.6) |
| `0x00031d60`..`0x00032830` WaveBankStream, `0x0002e630` stream thread | packet streaming from the banks, the 0.5 s fade quirk | port onto `createStream` / `process` and `D1Bank::read` |
| `0x00031000`..`0x000319c0` WMAStream | WMA fallback for loose files | not reached with retail data; replace if ever needed |
| `0x00033270`..`0x00033530` WaveFile, `0x0002fed0` Resource::LoadFile | loose WAV files (mods) | port |
| ChatterBox, EventInstance, Sample, `.cbx` classes; the dynamic music controller | sound events and music | the object-DB loader (moe) |
| DSOUND `0x00295745`, `0x0029560e`, `0x00295382`, `0x0029546e` | the library's own 3D panning: HRTF filter pairs on the crosstalk bins, front/rear split, centre/front split for the game's 3D voices (fifth bin = centre) | port the level terms; the HRTF filtering itself needs the DSP image's filters |
| `Sound\Images\DsMinFX.bin` on the DSP | the effects image: the I3DL2 reverb (never parametrised by the game) and the crosstalk processing | inspect the image; until then the I3DL2 and effect sends are stored, not rendered |
| DSOUND mix-bin headroom | `SetMixBinHeadroom(1)` on the six speaker bins | find what the DSP's output stage does with it (believed to undo the 2D voices' 600 mB) |

## Summary

25 rows: verified 8, fixed 4, deviation 2, inferred 9, open 1, openma 1. The DirectSound
mapping table (42 calls) is the O replacement's contract, not audited per function.

## Manifest

| File | Lines | Class |
| --- | --- | --- |
| `src/audio/CMakeLists.txt` | 19 | O |
| `src/audio/AudioDevice.h`, `.cpp` | 61 + 131 | O |
| `src/audio/D1Bank.h`, `.cpp` | 108 + 150 | F |
| `src/audio/Ds3d.h`, `.cpp` | 111 + 180 | M |
| `src/audio/Mixer.h`, `.cpp` | 236 + 876 | O |
| `src/audio/PcmBuffer.h`, `.cpp` | 39 + 44 | F |
| `src/audio/Volume.h`, `.cpp` | 46 + 62 | M |
| `src/audio/Wav.h`, `.cpp` | 27 + 86 | O |
| `src/audio/WaveFormat.h`, `.cpp` | 70 + 117 | F |
| `src/audio/XboxAdpcm.h`, `.cpp` | 57 + 132 | F |
| `tools/matool/cmd_bank.cpp` | 242 | O |
| `tests/audio/test_*.cpp` | 1427 | O |
