# Parity: video (Bink movies)

## Scope

`src/video`, `tools/bikplay`, `tests/video`. The original's side:

- RAD's Bink library, linked into the XBE: the `BINK*` sections
  0x2c9cc0-0x2df28c with `BINKDATA` 0x532ee0-0x537094, and the FFT the
  library keeps in `.text`, 0x00208500-0x0020d7c0 (24 functions, called
  only from the `BINK` section; critic map 1.5). Replaced wholesale: the
  decoders are translated from FFmpeg, the player is OpenMA's own.
- The game's movie glue, 0x00206550-0x00207a50 (`MovieManager`,
  `MovieDesc`, `BinkMovie`; gameobj map 13), which calls the library. It is
  game code, to be ported in the game module onto `video::Movie`; only its
  5.1 speaker table is reproduced here.

The library has no symbols: the Bink entry points below carry names given
from their calls' shapes in the glue and RAD's documented API.

| Entry point | Name | Called from |
| --- | --- | --- |
| 0x002c9cc0 | BinkSetMemory | `MovieManager::MovieManager` 0x00206550 (with `BinkAlloc`/`BinkFree`) |
| 0x002c9dc0 | BinkSetSoundSystem | `MovieManager::MovieManager` (with 0x002cd5a0 and the DirectSound object) |
| 0x002cd5a0 | BinkOpenDirectSound | passed to BinkSetSoundSystem |
| 0x002ca150 | BinkSetFrameRate | `BinkMovie::Open` 0x00207630 |
| 0x002ca170 | BinkSetSoundTrack | `BinkMovie::SetupAudioTracks` 0x00206eb0 |
| 0x002cb720 | BinkOpen | `BinkMovie::Open` |
| 0x002cb4e0 | BinkSetMixBins | `BinkMovie::SetupAudioTracks` |
| 0x002cb490 | BinkSetVolume | `BinkMovie::SetVolume` 0x00206c40 |
| 0x002cb180 | BinkWait | `BinkMovie::Update` 0x00206d90 |
| 0x002caa40 | BinkDoFrame | `BinkMovie::Update` |
| 0x002ca390 | BinkCopyToBuffer | `BinkMovie::Update` |
| 0x002cc660 | BinkNextFrame | `BinkMovie::Update` |
| 0x002cb390 | BinkPause | `Play`, `Pause`, `Resume`, `Stop`, `Update`, `Open` |
| 0x002cc800 | BinkGoto | `BinkMovie::GotoFrame` 0x00206bd0 |
| 0x002cc9b0 | BinkClose | `BinkMovie::Close` 0x00206e40, `Open` |

## Functions

The decoder files are class F (they read the Bink format) and translate
FFmpeg n7.1; their original counterpart is inside the replaced library,
so their verdict is **inferred**, resting on FFmpeg's reading of the format
and on the retail data: on all 65 retail movies the video is bit-identical
to FFmpeg's (first 120 frames each) and the sound of track 0 bit-identical
to FFmpeg's C transforms (docs/formats/bink.md, Verification).

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `video::BinkFile::headerSize`, `parse`, `read` | 0x002cb720 BinkOpen (library) | inferred | FFmpeg `bink.c` read_header; all 65 retail movies parse; malformed headers rejected (unit tests) |
| `video::BinkFile::readFrame`, `splitFrame` | 0x002caa40 BinkDoFrame (library) | inferred | FFmpeg read_packet (n9.1's size check); packets under 4 bytes are none |
| `video::BinkFile::keyframeAtOrBefore` | 0x002cc800 BinkGoto (library) | inferred | the index's bit 0; the retail movies have one keyframe, frame 0 |
| `video::binkAudioPacketSamples` | (library) | inferred | the packet's decoded byte count / (2 x channels), as FFmpeg times packets |
| `video::detail::BitReader` | (library) | inferred | FFmpeg's checked little-endian `get_bits.h` reader: zeros past the end, stops 8 bits after it |
| `video::BinkVideoDecoder::init`, `decode`, `flush` | 0x002caa40 BinkDoFrame (library) | inferred | FFmpeg `bink.c`, `binkdsp.c`, `binkdata.h`; revisions `c` to `k`; bit-identical on the retail movies, including the 295x221 ones |
| `video::BinkVideoDecoder::picture`, `plane` | 0x002ca390 BinkCopyToBuffer (library) | inferred | the planes cropped to the picture (FFmpeg's yuv420p output) |
| `video::BinkAudioDecoder::init`, `decodePacket`, `flush` | Bink's sound decoding (library) | inferred | FFmpeg `binkaudio.c` (DCT codec), bands from `wma_freqs.c`; bit-identical to `ffmpeg -cpuflags 0` |
| `video::detail::FloatDct3`, `splitRadixCosTable` | 0x00208500-0x0020d7c0 Bink FFT (library) | inferred | FFmpeg `av_tx` C code: DCT-III over rdft_c2r over the split-radix FFT, same operation order; tables from OpenMA's libm, equal to glibc's (unit test) |
| `video::floatToS16` | Bink's 16-bit output (library) | inferred | libswresample's rounding (nearest, ties to even, clip); Bink's own is unknown |

The player files are class O (Movie.cpp, YuvFrame.cpp) or M (MovieAudio.cpp,
for its speaker table): a replacement of the library's playback following
RAD's documented semantics where they are known.

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `video::Movie::open` | 0x002cb720 BinkOpen, 0x002ca170 BinkSetSoundTrack, 0x002ca150 BinkSetFrameRate | openma | tracks by id, frame-rate override, `preload` reads the file into memory (BINKPRELOADALL) |
| `video::Movie::frameDue`, `advance`, `syncTo` | 0x002cb180 BinkWait | openma | the caller's clock (sound or wall); every due frame decoded, none skipped (but whole passes of a looping movie more than two passes behind) |
| `video::Movie::decodeNext` | 0x002caa40 BinkDoFrame + 0x002cc660 BinkNextFrame | openma | a frame that fails keeps the previous picture; wraps when looping |
| `video::Movie::gotoFrame` | 0x002cc800 BinkGoto | openma | decodes from the keyframe (or on from the current frame), as BinkGoto does (read; its sound pre-roll is not reproduced, docs/formats/bink.md), restarts the sound there; frames count from 0 (Bink's from 1) |
| `video::Movie::setPaused` | 0x002cb390 BinkPause | openma | also pauses the sound stream |
| `video::Movie::picture`, `pictureRgba` | 0x002ca390 BinkCopyToBuffer | openma | YUV planes, or RGBA through `yuvToRgba` |
| `video::Movie::~Movie` | 0x002cc9b0 BinkClose | openma | |
| `video::yuvToRgba` | 0x002ca390 BinkCopyToBuffer (X8R8G8B8), NV2A YUY2 textures | openma | BT.601 in the frame's range, bilinear chroma; the original's exact conversions are open |
| `video::MovieAudio::open` | 0x002ca170 BinkSetSoundTrack, 0x002c9dc0 BinkSetSoundSystem | openma | tracks of one rate; a missing or RDFT track fails (the movie plays silent) |
| `video::MovieAudio::setMixBins` | 0x002cb4e0 BinkSetMixBins | openma | DSMIXBIN numbering (Speaker); a track by its position in the opened ids (Bink: by id, equal for the game's 0 to 3). Default front left and right, where Bink's voice update (0x002ccae0) routes a track given no bins to all six at 0 dB: the game sets every track's (0x00206eb0) |
| `video::binkVolumeGain`, `video::MovieAudio::setVolume` | 0x002cb490 BinkSetVolume, 0x002cd030 (Bink's volume callback), 0x002ccae0 (Bink's DirectSound voice update) | fixed | was linear (volume / 32768, louder above it); now as the library does: clamped to 32767, step = volume * 127 / 32767 (integer), attenuation 20 log10(step / 127) dB from a 128-entry table (step 0: -100 dB), applied as the amplitude step / 127 (the table's 0.01 dB rounding is left out, under 0.005 dB) |
| `video::MovieAudio::read`, `readTracks`, `position`, `finished` | 0x002cd5a0 BinkOpenDirectSound (Bink's DirectSound voices) | openma | pulled by the audio thread; each packet trimmed to the samples it announces (inferred from the data); 5.1 by mix bins |
| `video::MovieAudio::seek`, `setLooping`, `setPaused` | 0x002cc800 BinkGoto, 0x002cb390 BinkPause | openma | seek: from the Bink frame whose announced samples reach the time, decoders reset (inferred); looping resets the decoders (inferred) |
| `video::movie51MixBins` | 0x00206eb0 BinkMovie::SetupAudioTracks | verified | the 5.1 case: tracks 0 to 3 to {front left, front right}, {centre}, {LFE}, {back left, back right}, as it passes them to BinkSetMixBins |
| `video::mixTo51`, `interleave51` | (DirectSound mix bins) | openma | a mono track feeds each of its bins, a stereo one its bins alternately (inferred) |
| `video::MovieOptions`, `MovieAudio` defaults | 0x00206a30 BinkMovie::BinkMovie | openma | track volumes start at unity as the glue's (0xffff, halved by SetVolume to 32767, Bink's step 127, 0 dB) |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| 0x00206550-0x00207a50 MovieManager, MovieDesc, BinkMovie, SpriteMovie | the movie glue: `.mgv` descriptors, playback control, the texture copy, volumes, the per-AudioType track tables | the game module, on `video::Movie`; fmt's INI reader; xgfx textures; audio's mixer and SoundMgr volumes |
| 0x002ca390 BinkCopyToBuffer, NV2A YUY2 sampling | the original's YUV to RGB conversions | a reading of Bink's converter (library code, BINK section) and the NV2A's YUY2 texture conversion |
| 0x002cb180 BinkWait and Bink's sound clock | the exact pacing and frame skipping | RAD's library behaviour, observation of the original |
| 0x002c9cc0 BinkSetMemory | Bink's allocations from the `Movie\Bink` heap | not needed: OpenMA allocates its own (the heap's accounting is the glue's) |

Not supported, unused by MechAssault: the RDFT sound codec (only the demo
files in `XDemos\` use it), revision `b`, Bink 2.

## Reverse audit

| Range | Status |
| --- | --- |
| `BINK*` sections 0x2c9cc0-0x2df28c, `BINKDATA` 0x532ee0-0x537094 | replaced (`video::BinkFile`, `BinkVideoDecoder`, `BinkAudioDecoder`, `Movie`, `MovieAudio`) |
| 0x00208500-0x0020d7c0, 24 functions | replaced (`video::detail::FloatDct3`) |
| 0x00206550-0x00207a50 | open (game module) |

## Manifest

| File | Lines | Class |
| --- | --- | --- |
| `src/video/BitReader.h` | 92 | F |
| `src/video/BinkFile.h`, `.cpp` | 140, 241 | F |
| `src/video/BinkTables.inc` | 624 | F |
| `src/video/BinkVideo.h`, `.cpp` | 64, 1240 | F |
| `src/video/BinkAudio.h`, `.cpp` | 62, 329 | F |
| `src/video/FloatDct.h`, `.cpp` | 54, 373 | F |
| `src/video/YuvFrame.h`, `.cpp` | 37, 95 | O |
| `src/video/Movie.h`, `.cpp` | 147, 178 | O |
| `src/video/MovieAudio.h`, `.cpp` | 156, 383 | M |
| `tools/bikplay/main.cpp` | 439 | O |
| `tests/video/test_video.cpp`, `test_video_retail.cpp`, `SyntheticBink.h` | 612, 587, 145 | O |

Summary: 10 inferred, 14 openma, 1 verified, 1 fixed; 4 missing.
