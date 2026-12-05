# Bink movies (`.bik`)

MechAssault's movies are RAD Game Tools' Bink 1, played by the Bink
library linked into the XBE (the `BINK*` sections, 0x2c9cc0-0x2df28c, and
the FFT the library keeps in `.text`, 0x208500-0x20d7c0). OpenMA replaces
the library with its own decoder, translated from FFmpeg (below), and its
own player (`src/video`). Everything here was checked against the retail
disc; what rests on FFmpeg's reading of the format rather than on RAD's
code is the decoder's behaviour, which nothing in the XBE contradicts.

## Where the movies are

| Location | Files | Content |
| --- | --- | --- |
| `Movie\{NTSC,PAL}\` | 2 x 2 | `Attract.bik` (attract mode), `MAIntro.bik` (title) |
| `Movie\{NTSC,PAL}\{English,French,German}\` | 2 x 3 x 5 | the cut-scenes `MAOpCin`, `MAendCin`, `Dropship_Crash`, `Grassland_Ambush`, `Wasteland_Tease` |
| `movies.mgf:\Movie\Backgrounds\FE_bkg.bik` | 1 | the looping menu background |
| `movies.mgf:\Movie\MechSelection\{NTSC,PAL}\*.bik` | 2 x 15 | the looping mech profiles of the mech selection |

The `.mgv` descriptors next to them in `movies.mgf` (gameobj map 13.2) name
the file and say how to play it; the path is `SrcPath` + the file's
directory + `PAL\` or `NTSC\` (`region`, by the display's refresh rate) +
the language's folder (`localized`) + the name. `movies.mgf` stores its
members uncompressed, so the movies inside it are byte ranges of the
archive. `XDemos\qrdemo\` on the disc holds three more Bink files belonging
to another game's demo (two of them with RDFT audio, below); MechAssault
never opens them.

## Container

All integers are little-endian. The header:

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | signature `BIK` + revision (`i` in every MechAssault movie; FFmpeg's demuxer takes `b`, `f`, `g`, `h`, `i`, `k`) |
| 4 | 4 | file size - 8 |
| 8 | 4 | frame count (FFmpeg refuses more than 1,000,000) |
| 12 | 4 | largest frame, in bytes (not above the file size) |
| 16 | 4 | unused by the decoder |
| 20 | 4 | width |
| 24 | 4 | height |
| 28 | 4 | frame rate numerator |
| 32 | 4 | frame rate denominator |
| 36 | 4 | video flags: 0x00100000 an alpha plane, 0x00020000 grey (no chroma; ignored) |
| 40 | 4 | audio track count (at most 256) |
| 44 | 4 | revision `k` only: an unknown field |
| | 4 x tracks | per track, the largest decoded audio packet in bytes |
| | 4 x tracks | per track, u16 sample rate and u16 flags: 0x4000 16-bit output, 0x2000 stereo, 0x1000 DCT codec (else RDFT) |
| | 4 x tracks | per track, its id (what `BinkSetSoundTrack` selects) |
| | 4 x frames | the frame index: each frame's file offset, bit 0 set for a keyframe |

The first frame is a keyframe whatever its bit says; a frame ends where the
next one starts, the last one at the file size of the header. A frame is,
per audio track, a u32 packet size and the packet (packets under 4 bytes
are no packet), then the video packet: the rest of the frame. An audio
packet starts with the number of bytes it decodes to as 16-bit samples
(samples x channels x 2).

## The retail movies

| | Size | Rate | Frames | Sound |
| --- | --- | --- | --- | --- |
| NTSC cut-scenes, intro, attract | 640x480 | 29.97 (2997/100) or 30 fps | 660 to 2880 | 4 tracks, 48 kHz DCT: 0 and 3 stereo (flags 0x7000), 1 and 2 mono (0x5000), ids 0 to 3 |
| PAL cut-scenes, intro, attract | 640x480 | 25 fps | 551 to 2400 | the same |
| `FE_bkg.bik` | 320x240 | 30 fps | 900 | none |
| mech profiles | 295x221 | NTSC 29.97 or 30, PAL 25 fps | 203 to 446 | none |

Every movie is revision `i` without alpha, and frame 0 is its only
keyframe: going back means decoding from the start. The NTSC and PAL
versions of a movie last the same to within 0.1 s. In every movie the
samples the sound packets announce add up to the pictures' duration,
rounded to the sample (the mono tracks of the 29.97 fps movies one sample
more than the stereo ones): `MAIntro.bik` (NTSC) has 1,057,057 samples
for 660 frames at 29.97 fps, 22.022 s. Every packet decodes to exactly
what it announces except the last one of the 29.97 fps movies, which
decodes its last block whole (in `MAIntro.bik` 1920 samples for 1057
announced). The last frames carry no sound (the sound is stored ahead of
the pictures: `MAIntro.bik` has 533 sound packets for 660 frames).

## Video

Bink 1 video codes the picture as planar YUV 4:2:0 (Y, then the two chroma
planes, Cr before Cb from revision `h` on; an alpha plane first when the
flag is set), each plane in 8x8 blocks, chroma at half resolution. A plane
starts with nine "bundles" (block types, 16x16 block types, colours,
patterns, motion x and y, intra and inter DC values, run lengths), each
with its Huffman tree (one of 16 fixed code tables plus a symbol order) and
refilled row by row. A block is skipped (copied from the previous picture),
motion compensated, motion compensated with a residue or an inter DCT, an
intra DCT, filled with one colour, a two-colour pattern, runs of colours
along one of 16 scan patterns, or raw; a 16x16 block is one of those at
half resolution scaled up. The DCT is an integer 8x8 transform with 16
quantiser matrices each for intra and inter blocks. Planes end on a 32-bit
boundary. Revision `k` can fill a whole plane with one value.

Samples are video range (Y 16-235) up to revision `i`, full range in `k`.
The decoder's output depends on the layout of its reference picture where
motion vectors point past the right edge: FFmpeg's (and so OpenMA's)
reference planes are 32-pixel aligned with rows padded to 64 bytes. The
640x480 movies have no padding; the 295x221 ones pass the comparison with
FFmpeg too.

## Audio

The DCT codec cuts the sound into blocks of 2048 samples per channel at
44.1 kHz and above (1024 from 22.05 kHz, 512 below) that overlap by a
sixteenth: each block adds 1920 samples at 48 kHz, its first 128 faded in
over the previous block's last 128. A packet holds whole blocks, each
starting on a 32-bit boundary; in a block, per channel: two coefficients
as floats (5-bit exponent, 23-bit mantissa, sign), one 8-bit quantiser per
band (25 bands at 48 kHz, edges from the WMA critical frequencies, values
`exp(0.15289 i)`), then the coefficients in runs of 8 (or of a 4-bit
coded length times 8), each run with a 4-bit width and its values with
sign bits; the block is the inverse DCT (DCT-III) of the coefficients. A
stereo track codes both channels in each block (FFmpeg reads up to six
channels in pairs; Bink 1 tracks are mono or stereo).

The RDFT codec (tracks without flag 0x1000) is not used by MechAssault and
OpenMA does not decode it.

## How the game plays them

From the movie glue (gameobj map 13; MA 0x00206550-0x00207a50):

- `BinkMovie::Open` (MA 0x00207630) opens the file with Bink's flags for the
  texture format, `BINKPRELOADALL` (0x2000) for `preload`, the no-skip flag
  (0x80000) for `noskipframes` and a frame rate override (0x1000) when the
  descriptor gives `FrameRate` (a frame time of 1 / fps, in float) or
  `Rate` (ms x 0.001): `BinkSetFrameRate(ftol(1000.0 / frameTime), 1000)`,
  truncated. No retail `.mgv` gives either. A 29.97 fps movie on a 50 Hz
  display decodes a frame on every update.
- `BinkMovie::SetupAudioTracks` (MA 0x00206eb0) selects the tracks and
  their speakers by `AudioType`:

  | AudioType | Tracks | Mix bins (track: speakers) |
  | --- | --- | --- |
  | `5.1` | 0, 1, 2, 3 | 0: front left, front right; 1: centre; 2: LFE; 3: back left, back right |
  | `4.1` | 0, 1, 2 | 0: front left, front right; 1: LFE; 2: back left, back right |
  | `4.0` | 0, 1 | 0: front left, front right; 1: back left, back right |
  | `2.0`, `stereo` (default) | 0 | 0: front left, front right |
  | `1.0`, `mono` | 0 | 0: centre |
  | `none` | none | |

  Without digital (AC-3) output it also sets the volumes of tracks 1 to 3
  to 0xc000 (3/4 of the scale), 0 and 0xc000 for 5.1 (0, 0xc000 for 4.1; 0xc000 for
  4.0); `SetVolume` (MA 0x00206c40) scales a track's volume by the master
  volume and halves it for `BinkSetVolume`, whose unity is 32768.
  `BinkSetSoundTrack` keeps at most 8 track ids; `BinkSetMixBins` and
  `BinkSetVolume` take a track id (the game passes 0 to 3, its ids).
- Bink's DirectSound output (library code: the volume callback at
  0x002cd030 and the voice update 0x002ccae0) clamps a volume to 32767,
  cuts it to step = volume x 127 / 32767 (an integer division) and sets
  the voice to 20 log10(step / 127) dB from a 128-entry table in
  `BINKDATA` (step 0: -100 dB). The game's 0xc000 tracks therefore play at
  95/127 (-2.52 dB), not 3/4. A track given no mix bins goes to all six
  speakers at 0 dB; the game gives every track its bins.
- `BinkMovie::Update` (MA 0x00206d90) decodes when Bink's clock says the
  next frame is due, copies the picture into the movie's texture (`YUV2`
  for the cut-scenes, `X8R8G8B8` for the background and the mech profiles),
  pauses on the last frame of a movie that does not loop and otherwise
  moves to the next frame. `GotoFrame` (MA 0x00206bd0) seeks only to frames
  1 to count - 1 (Bink's frames count from 1).

## OpenMA

`src/video` (see `docs/parity/video.md`):

- `BinkFile`: the container (FFmpeg's demuxer).
- `BinkVideoDecoder`: the video codec, translated from FFmpeg's decoder
  with its DSP functions and tables, revisions `c` to `k` (`b` is a
  different codec and is not supported; neither is Bink 2, `KB2`).
- `BinkAudioDecoder` and `detail::FloatDct3`: the DCT codec with the float
  DCT-III FFmpeg's `av_tx` computes in its C code (a DCT-III over a
  complex-to-real FFT over a split-radix FFT, with the same tables),
  `floatToS16` as FFmpeg's sample converter rounds.
- `Movie`: frames by time (or one by one), seeking from the keyframe,
  looping, the frame-rate override, the picture as YUV or RGBA.
- `MovieAudio`: the selected tracks as a stream the audio thread pulls,
  mixed to 5.1 by each track's mix bins and volume (Bink's 128 volume
  steps), timed and seekable with the video. Each packet plays only the samples it announces (inferred:
  the announced samples add up to the pictures' duration, the rest of the
  last block is padding), looping restarts the decoders, and a mono track
  routed to two speakers feeds both (inferred).
- `yuvToRgba`: OpenMA's BT.601 conversion with bilinear chroma.

FFmpeg n7.1 is the source of the translation; n9.1, which the comparison
runs, decodes the same (between them only error codes, a bit-count test
written differently and Bink Audio 2 changed).

### Verification

`test_video` (`RetailBink.*`, with `OPENMA_GAME_DATA` pointing at a folder
of the disc's files):

- All 65 movies (34 loose, 31 in `movies.mgf`, 58,911 frames) parse, and
  every frame and every sound packet of every track decodes without error.
- Against `ffmpeg` (n9.1) for every movie: the first 120 frames
  (`-f rawvideo -pix_fmt yuv420p`) are **bit-identical**, and the sound of
  track 0 (`f32le` and `s16le`) is **bit-identical** to FFmpeg's C code
  paths (`ffmpeg -cpuflags 0`). FFmpeg's default build computes the
  transform with hand-written SIMD in another order: against it the
  samples differ by at most 9.7e-6 (0.32 of a 16-bit step), at most 6e-7
  past a movie's first block, and 57,204 of 170 million 16-bit samples
  differ by one. The large ones are the first samples of a movie: the
  DCT-III's last stage multiplies a difference by 0.5 / sin(pi (2i + 1) /
  4N), 652 at the ends of a 2048-point block, and later blocks fade those
  samples out in the overlap.
- `MAIntro.bik` through `Movie`: frames follow the clock, the 5.1 sound
  keeps up and ends with the announced length, and a seek gives the same
  picture as decoding straight through.
- By hand, with `bikplay --yuv` and `--pcm` against `ffmpeg -cpuflags 0`:
  every frame of `MAendCin.bik` (2880) and `Wasteland_Tease.bik` (NTSC,
  English) and the sound of tracks 1 to 3 of `MAOpCin.bik` (PAL, German)
  are bit-identical too.

The transform's tables are computed with OpenMA's own `libm` so they are
the same on every platform; `test_video` checks they equal glibc's (the C
runtime of the FFmpeg compared against) for every size Bink audio uses.

## Open

- The exact colours of the original: Bink's own YUV to RGB conversion for
  the `X8R8G8B8` movies and the NV2A's for the `YUV2` cut-scenes.
- Bink's timing as the game saw it: when `BinkWait` lets a frame through,
  how it follows the sound and what the no-skip flag changes. OpenMA plays
  on the caller's clock (the sound's or the wall's) and never skips a
  picture.
- Whether Bink restarts the sound decoders when a movie loops (no looping
  movie has sound) and how it seeks the sound on `BinkGoto`. What is read
  of `BinkGoto` (MA 0x002cc800, library code): it clamps the target to
  frames 1 to count, and decodes forward with `BinkDoFrame` and
  `BinkNextFrame` from the keyframe at or before the target (frame 1 in
  every retail movie), or on from the current frame when that lies between
  them, as `Movie::gotoFrame` does. With sound, when the keyframe lies
  less than ceil(fps) frames (about a second) before the target, it starts
  that second early instead, with one of its flags cleared until the
  keyframe (inferred: the pictures are not decoded there, only the sound,
  which is stored ahead of them).
- The RDFT codec (only the demo files on the disc use it), revision `b`
  and Bink 2.
