# Moe entity stream (`.wdf`, `.sdf`, `.mtb`)

The engine's entity serialization: levels and the global library
(`Missions\*.wdf`, `Multiplay\*.wdf`), the template tables (`Templates\*.sdf`)
and the modifier trees attached to models (`*.MTB`). Read by
`MA 0x00070270 MoeEntityStream::Read` through `MA 0x0006bbf0
MoeEntityLibrary::Load`. OpenMA: `moe::readEntityStream` (framing and checks)
and `moe::EntityLibrary::instantiate` (entities, UIDs, links), in
`src/moe/EntityStream.cpp` and `src/moe/EntityLibrary.cpp`.

Verified on the retail data: every distinct stream of every archive (52 `.wdf`
with 30,842 entities, 5 `.sdf` with 19, 562 `.mtb` with 16,545) reads to
exactly its end with no error (`tests/moe/test_retail.cpp`).

## Layout

All fields are little-endian 32-bit words unless stated.

| Record | Fields |
| --- | --- |
| file header (20 bytes) | magic `0xFF002F00`, version, entity count, reserved, root UID |
| entity header (12 bytes), once per entity | magic `0xFF012F01`, property count, class id |
| property (16 bytes + payload), per property | magic `0xFF022F02`, variant type, key hash, payload size, then the payload |

* **version** must be at most 1 (every retail stream has 1).
* **reserved** is never read. Retail values: 1 in 42 `.wdf`, 0x100 in all
  `.sdf` and one `.wdf`, larger values elsewhere (the editor's next UID,
  probably).
* **root UID** is the file UID of the entity the load returns.
* **class id** is the engine CRC-32 (seed 0xFFFFFFFF, no final inversion) of
  a MoeClassInfo class name; **key hash** the same CRC of the property key.
  `src/moe/ClassTables.cpp` names every class and every key of the retail
  data but three (see "Keys" below).
* The entity count is trusted: the reader loops that many times and stops on
  the first short read. Bytes after the last entity are not read.

## Variant types and payload sizes

The reader demands an exact payload size per type and rejects the whole
stream otherwise.

| Type | Value | Payload | Notes |
| --- | --- | --- | --- |
| 0 | none | 0 | checked, never stored in the bag |
| 1 | int8 | 1 | every retail entity has exactly one: `OverrideTemplate` |
| 2 | int16 | 2 | not in retail data |
| 3 | int32 | 4 | |
| 4 | uint8 | 1 | |
| 5 | uint16 | 2 | not in retail data |
| 6 | uint32 | 4 | UIDs, hashes, ids |
| 7 | float | 4 | |
| 8 | double | 8 | not in retail data |
| 9 | string | any | retail strings include the terminating NUL in the size (an empty string has size 1); the value ends at the first NUL |
| 10 | vec2 | 8 | two floats; not in retail data |
| 11 | vec3 | 12 | three floats |
| 12 | colour | 4 | 0xAARRGGBB (`GroupColor`, `LightColor`, ...) |
| 13 | blob | any | whole embedded files: MGIc images (`TerrainHeight Field`, `ImpassableBitmap`) and, in the 5 Frosty multiplayer levels, a DBNode stream (see [dbnode-stream.md](dbnode-stream.md)) |
| 14 | rotation | 12 | three words, stored with tag 0x201 (`RoadRotation`, `TranslateRotation`) |
| 15, 17 and above | | | rejected (the reader has no case for them) |
| 16 | bool | 1 | retail values are 0 and 1 |

The original reads strings into a 516-byte stack buffer and writes the
terminator at `buffer[size]` without a bound check; the longest retail
string is far shorter. OpenMA accepts any length.

## The property bag

Each entity's properties go into a hash map from key hash to value
(`MA 0x0006fc50 PropertyBag::SetByHash` through `MA 0x0006fb70
PropertyBag::Insert`). Type-0 properties are skipped, and a key that is
already present keeps its first value (Insert does not replace). No retail
entity repeats a key. Classes read their fields with `Get(key, default)`
where the default holds the field's current value, so a missing key keeps
the constructor's value.

## Loading (order matters)

`MoeEntityStream::Read`, after the header:

1. For each entity record: `CreateEntity(class id)`, which first lets the
   library remap the id (the level library turns `CSubObjectNode` into
   `MoeSubObject`, `MA 0x00181970`) and creates a plain `MoeEntity` for an
   unregistered id; flag 0x2 (loading) is set; the properties are read into
   the record's bag. For an unregistered class the reader also reads the
   bag's `UID` and `Description` and discards both (no effect). When the
   global 0x36876c is set (`MA 0x000ce2c0 Game::LoadMissionHeader`), the
   reader stops after the first entity.
2. For each record: the bag's `UID` (default 0) is the entity's file UID
   (+0x5c). A UID below 0x100, or one a live entity of the library already
   has (list walk, entities pending deletion skipped), is replaced by
   `MA 0x0006c030 MoeEntityLibrary::AllocateUID`; the entity enters the UID
   map, and the file-UID map gets file UID -> entity (a later duplicate
   replaces an earlier one).
3. For each record: `MA 0x0006e570 MoeEntity::LoadBaseProperties(bag, true)`:
   `Description`, `OverrideTemplate` (flag 0x10), `TemplateID`,
   `CreationTime`, `VisibleEntity` (default 1), `IsCollidable`, `SetCount`
   and `SetMember%d` (zero UIDs skipped), then `parent`, `child`, `sibling`
   as file UIDs resolved through the file-UID map (a missing key reads 0).
4. The root is `FindByFileUID(root UID)`, possibly null.
5. For each record: the entity's `LoadProperties(bag)` (its return value is
   ignored), then the library's post-load hook (the level library copies a
   `MoeSubObject`'s `SceneNode` string into its name, `MA 0x001819b0`).
6. Flag 0x2 is cleared on every entity and the file-UID map is emptied.

Any failed read or check jumps to the error exit, which destroys every
entity of the library that still has flag 0x2 and returns null. OpenMA reads
the whole stream before creating anything, which leaves the same state.

## Classes in the data

* `.wdf`: 76 classes (MACorporal 9,524, ...). Five entities of the
  unregistered class 0x5ecd12e7 = CRC("MAVariantTable"), Description "Weapon
  Variant Table", in the Frosty multiplayer levels: they load as plain
  `MoeEntity` and nothing reads them; their blob (key 0x5cf26922, name
  unknown) is a DBNode stream of type CRC("MAVariantDB").
* `.mtb`: `CSubObjectNode` (9,715, unregistered, remapped to `MoeSubObject`
  by the level library) and 27 modifier classes.
* `.sdf`: 6 classes.

## Keys

`tools/re/gen_moe_tables.py` builds the key dictionary from the object map
(objects.md Appendix B and section 4.4) plus keys and key formats found in
the executable (`MARoot::LoadProperties`' objective and mission-flag
formats, `MATerrainInfo`'s `Impassable` layer keys, `MAMech`'s animation
keys, `MarkerInfo`'s `mname%d`/`m_pos%d`, ...; the script cites each).
Every key hash of the retail streams has a name except three: 0x5cf26922
(the MAVariantTable blob), 0x4e24e4c5 (MARoot, 2 levels) and 0x6f055678
(MASky2, MACloud, MACorporal, MABuilding).
