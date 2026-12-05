# Effect sequences (.cfx)

Binary files describing a particle effect's objects and its timeline: 223
distinct files on the disc. Loader: `mgFX::Sequencer::Load` (MA `0x5fd70`)
with `mgFX::Sequencer::LoadChunk` (`0x5f820`). Reader:
`src/fmt/EffectFile.h`. Parity: [../parity/fmt.md](../parity/fmt.md). What
the records mean (emitter parameters, controllers, events) is in the effects
map (`local/re/maps/fx.md` sections 2-7).

`mgFX::Manager::LoadSequencer` (`0x5cd70`) pushes the file's folder (the
names in the string table are relative to it) and opens the file;
`Sequencer::Load` resets the clock and reads `u32 version`. **Anything but
0x101 loads nothing** (quietly). Then, until the end of the stream, chunks
`{u32 type, u32 size, payload}`; a type it does not know ends the load.

| Type | Payload | Stored |
| --- | --- | --- |
| 1 | `size/4` x `{u16 module, u16 type}`: controllers to create (module 0 StdCtrl: 0 Sine, 1 LinearFade, 2 ExpFade) | the objects and their types |
| 2 | `size/4` x `{u16 module, u16 type}`: emitters (module 1 ParticleFX: 0 Particle Emitter, 1 node per particle, 2 oriented mesh) | the objects and their types |
| 3 | `size/8` x `{u32 timeMs, u32 eventId}`: timed events | twice (one copy with a fired flag) |
| 4 | `size/8` x `{u16 param, u8 kind, u8 index, f32 value}`: one parameter list (kind 0 constant, 1 controller, 2 input slot) | one list per chunk, numbered in file order |
| 5 | `u32 eventId`, then `(size-4)/8` x `{u8 action, u8 targetIsController, u16 paramList, u32 index}`: one track (action 0 applies a list to an object, 1 fires an event) | one track per chunk |
| 0x45 | the string table: names separated by NULs | a string starts at byte 0 and after every NUL but the last byte |

Records are read `size / recordSize` at a time; a size that is not a whole
number of records leaves the remaining bytes to be read as the next chunk's
header (no retail file has one). The number of input slots is one more than
the largest index of a kind-2 parameter. After the chunks the sequencer
fires event 0.

Retail: every file reads to its exact end in the order 2, 1, 3, 0x45, then
the parameter lists (2,224 in all) and the tracks (701). Emitters (1,0) x317,
(1,1) x89, (1,2) x2; controllers LinearFade x683, ExpFade x590, Sine x56;
the string tables name 309 `.node` and 89 `.mat` files. Seven apply actions
name list 0xffff, which `Sequencer::ApplyParamList` (`0x5e060`) ignores as out
of range.
