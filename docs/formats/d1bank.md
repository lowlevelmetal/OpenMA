# `.d1Bank` sound banks and Xbox ADPCM

The game's sounds live in seven banks in the disc's `Audio` folder, read by
`audio::D1Bank` (`src/audio/D1Bank.*`) and decoded by `audio::adpcm`
(`src/audio/XboxAdpcm.*`). Verified on all seven retail banks
(`tests/audio/test_d1bank.cpp`, retail-gated) and against the game's loader,
MA `0x00033040 WaveBank::Open` and `0x00032f50 WaveBank::BuildIndex`.

| Bank | Entries | Kind | Format |
| --- | --- | --- | --- |
| `SFX.d1Bank` | 148 | resident | Xbox ADPCM mono: 128 at 22050 Hz, 2 at 11025 Hz, 18 at 2000 Hz (the `*_LFE.wav` subwoofer layers) |
| `SFX_English.d1Bank` | 275 | streamed | Xbox ADPCM mono 22050 Hz, and one PCM16 mono 44100 Hz (`MPVO-objectdestroyed.wav`) |
| `SFX_French.d1Bank`, `SFX_German.d1Bank` | 275 each | streamed | Xbox ADPCM mono 22050 Hz |
| `Music.d1Bank`, `MusicB.d1Bank`, `MusicC.d1Bank` | 11, 7, 7 | streamed | PCM16, 6 channels (5.1: FL FR FC LFE BL BR), 48000 Hz |

The game loads `SFX.d1Bank`, `SFX_<language>.d1Bank` (English, French or
German; there is no Japanese bank) and the three music banks at start-up.

## Layout

All fields little-endian.

### Header (0x20 bytes)

| Offset | Type | Field |
| --- | --- | --- |
| 0x00 | u32 | magic `0x64310201` (bytes `01 02 31 64`) |
| 0x04 | u32 | size of the memory-resident data block; 0 when nothing is resident |
| 0x08 | u32 | entry count |
| 0x0c | u32 | size of the entry table in bytes (count × 48) |
| 0x10 | u32 | alignment, 0x800 (the disc sector) |
| 0x14 | u32 | offset of the entry table, 0x20 |
| 0x18 | u32 | offset of the resident block: the table's end rounded up to 0x800 |
| 0x1c | u32 | 0 (padding; the loader reads only the first 0x1c bytes) |

`WaveBank::Open` reads the first 0x1c bytes and accepts the bank on the
magic alone; it then seeks to the table offset and reads the table size,
and when the resident size is not 0 it allocates contiguous memory, seeks to
the resident offset and reads the block. It closes the file and opens it
again unbuffered for streaming (`FILE_FLAG_NO_BUFFERING |
FILE_FLAG_OVERLAPPED`).

### Entry (48 bytes)

| Offset | Type | Field |
| --- | --- | --- |
| 0x00 | u32 | name hash: the engine's CRC-32 (`crc32::hashStringNoCase`: reflected 0xEDB88320, seed 0xFFFFFFFF, no final inversion) of the wave path with `A`..`Z` lower-cased, e.g. `\music\wrapper.wav` gives `0x4AC85D8A` |
| 0x04 | u32 | data offset: streamed entries, absolute in the file (0x800-aligned); resident entries, into the resident block (packed, not aligned) |
| 0x08 | u32 | flags: bit 0 = streamed from disk |
| 0x0c | u32 | runtime data pointer: tool garbage on disc; `BuildIndex` stores `residentBlock + offset` here for resident entries |
| 0x10 | u32 | data size in bytes |
| 0x14 | u32 | loop start (0 in all retail data) |
| 0x18 | u32 | loop length (0 in all retail data; looping is the sound event's flag, whole sample) |
| 0x1c | 18 bytes | `WAVEFORMATEX`: format tag, channels, sample rate, average bytes per second, block alignment, bits per sample, cbSize |
| 0x2e | u16 | the word after cbSize: garbage in the retail ADPCM entries, never read (the game rebuilds the ADPCM format itself with 64 samples per block) |

Entries are in no particular order. `BuildIndex` walks the table in order
and assigns each entry to a hash map by its name hash, so a later entry with
the same hash replaces an earlier one (no retail bank has duplicates).

The banks store no names. Every retail entry's name was recovered by hashing
the wave paths in the sound event databases (`\Sound\*.cbx` in
`Common.mgf`); `matool bank list/extract --names <list>` takes such a list.

## Xbox ADPCM (format tag 0x0069)

The Xbox decodes ADPCM in its audio hardware, so the executable holds no
decoder; the layout below was measured on the 2,520,925 blocks of the four
ADPCM banks.

* A block holds 64 samples per channel in 36 bytes per channel (block
  alignment 36 × channels; average bytes per second = rate × alignment / 64
  in the retail headers, while the library's `XAudioCreateAdpcmFormat`, DSOUND
  `0x00294b08`, gives (rate >> 6) × 36 for any channel count; nothing reads
  the field for playback). Bits per sample: 4.
* The block starts with one 4-byte header per channel: the first sample
  (int16), the step index (u8, 0..88) and a reserved byte (0).
* Then 32 data bytes per channel. With more than one channel they are
  interleaved in 4-byte words (8 nibbles) channel by channel after all the
  headers. (All retail ADPCM is mono, so the interleave is untested on real
  data.)
* Each byte gives its low nibble first, then its high nibble; the standard
  IMA ADPCM step table (89 entries) and index table (-1, -1, -1, -1, 2, 4, 6,
  8) apply, the predictor is clamped to int16 and the index to 0..88.
* **The block decodes to the header sample followed by 63 nibbles.** The
  64th nibble (the high nibble of the last data byte) is padding: it is 0 in
  every retail block, and the next block's header sample continues the
  waveform after nibble 63, not after nibble 64.
* Every block restarts from its own header, so blocks decode independently.

A step index above 88 never occurs in the retail data; OpenMA takes it as 88
(inferred).

## Loose WAV files

A wave path that no bank holds is loaded by the game as a loose RIFF/WAVE
file (`fmt `, an optional `smpl` loop, `data`; PCM and Xbox ADPCM only, MA
`0x00033270`..`0x00033530 WaveFile`). Retail data never takes this path; it
is ported with the SoundMgr. `matool bank extract` writes WAV files (16-bit
PCM, or the raw data with `--raw`; 5.1 music as `WAVE_FORMAT_EXTENSIBLE`
with the channel mask FL FR FC LFE BL BR).
