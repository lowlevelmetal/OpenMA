# DBNode stream (`.ggf`, `.cbx`, the MAVariantDB blob)

mgCore's object database: the GoGui forms (`Menus\**\*.ggf`), the Chatter
sound databases (`*.cbx`) and the blob inside the `MAVariantTable` entities
of the Frosty levels. Read by `MA 0x0002c1f0 DBNodeStream::Read`, called by
`MA 0x0002c5b0 ObjectDB::LoadFile`. OpenMA: `moe::readDBNodeStream`
(`src/moe/DBNodeStream.cpp`) reads the framing into records; creating the
GoGui and Chatter objects is left to their ports.

Verified on the retail data: 107 `.ggf` (2,003 objects), 4 `.cbx` (1,277
objects) and the 5 embedded MAVariantDB streams (3,130 objects) read to
exactly their end (`tests/moe/test_retail.cpp`).

## Layout

All fields are little-endian 32-bit words.

| Record | Fields |
| --- | --- |
| header (16 bytes) | magic `0xF8002E00`, object count, stream type, reserved |
| object header (12 bytes), per object | magic `0xF8012E01`, property count, class id |
| property (16 bytes + payload), per property | magic `0xF8022E02`, key hash, payload size, variant type, then the payload |

Note the property header order (hash, size, type), unlike the Moe entity
stream's (type, hash, size).

* **stream type** must equal the type the loading object expects (its
  +0x14), compared before the magic: 0 for GoGui forms (all 107 `.ggf`),
  0x45d754be = CRC("ChatterBox") for the sound databases (all 4 `.cbx`),
  0x914dc5d0 = CRC("MAVariantDB") for the blob in the Frosty `.wdf`.
* **class id**: the CRC-32 of a RuntimeClass name. One retail object has an
  unregistered id, 0x94204817 (`Menus\TacticalMap\TacticalMap.ggf`, object 1,
  Description "RADAR_camera"); the objects of the MAVariantDB streams use 5
  ids no retail class has (an editor's classes).
* **key hash**: the engine CRC-32 of the key. Every key of the `.ggf` and
  `.cbx` files has a name in `src/moe/ClassTables.cpp`; six keys of the
  MAVariantDB editor classes do not.

## Property types

The scratch value is reset before each property (`MA 0x00022d00`), then:

* **type 9 (string)**: a zeroed buffer of size + 1 is filled with the
  payload and the value ends at its first NUL. Retail strings carry no NUL
  in the size.
* **type 14 (rotation)**: the size must be 12; three words are read into the
  scratch value with tag 0x201, and the property is **not** stored: the
  reader goes on to the next property without `SetByHash`.
* **any other type**: the size must equal `MA 0x0002a160
  Variant::SizeOfType` of the scratch value with that type: 0:0, 1:1, 2:2,
  3:4, 4:1, 5:2, 6:4, 7:4, 8:8, 10:8, 11:12, 12:4, 15:16 (a 16-byte rect,
  `Source Rect`), 16:1, and for 13 (blob) the scratch's blob size, which this
  reader never sets: blobs must be empty. Codes above 16 index past the
  original's table (OpenMA rejects them).

Retail types: `.ggf` 3, 4, 6, 7, 9, 11, 12, 15; `.cbx` 3, 6, 7, 9, 16.

## The property bag

`MA 0x0002d5f0 DBPropertyBag::SetByHash` inserts a new key or assigns over
an existing one (`MA 0x00023b70 Variant::Assign`, which has no case for a
none value, so a type-0 property does not replace an earlier one). The last
of two equal keys wins. No retail object repeats a key or has a rotation.
`MA 0x0002d3d0 DBPropertyBag::Get` hashes its key with `MA 0x0001d110
HashName`, which gives 0 for an empty name.

## After reading

Each object is created when its header is read (the loading object's +0x10
hook, given the class id). After the last property the reader makes four
passes over the records, in stream order: the loading object's bind hook
(+0x14, with the record and its node) for all, then its +0x04 hook for all,
then every node's `LoadProperties(record)` (DBNode vtable +0x10; a false
return aborts the whole load through the object's +0x0c cleanup), then its
finalise hook (+0x08) for all. It returns the first record's node. The GoGui component tree is
linked by `SerializeObj::ID` and the `CompParent`, `CompChild` and
`CompSibling` keys (ids of other nodes; 0 for none).

Open: how the reader's create hook (+0x10) treats the unregistered class
0x94204817; OpenMA's reader only records the id.
