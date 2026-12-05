# Parity record: moe (object model and its streams)

## Scope

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/moe/Variant.h/.cpp` | 171 / 864 | P | `Variant` (0x22d00, 0x2a160, 0x2a9c0, the accessors), the C runtime pieces it calls |
| `src/moe/PropertyBag.h/.cpp` | 84 / 71 | P | the Moe bag (0x6f450, 0x6fb70, 0x6fc50, 0x71760, 0x717c0, 0x718f0), the DBNode bag (0x2d3d0, 0x2d5f0, 0x2d6b0) |
| `src/moe/EntityStream.h/.cpp`, `ByteReader.h` | 71 / 165, 54 | F | `MoeEntityStream::Read` 0x70270, reading half |
| `src/moe/DBNodeStream.h/.cpp` | 55 / 157 | F | `DBNodeStream::Read` 0x2c1f0, reading half |
| `src/moe/ClassTables.h/.cpp` (generated) | 57 / 1207 | F | the RuntimeClass and MoeClassInfo registrations (0x1d670, 0x6cf50) as data, the key dictionary |
| `src/moe/ClassRegistry.h/.cpp` | 45 / 112 | M | FindById 0x6c770, IsKindOf 0x6d630 / 0x1d060; name lookups (O) |
| `src/moe/Entity.h/.cpp` | 111 / 63 | P | the `MoeEntity` fields the loader fills (0x6dbb0, 0x6e570, 0x71650..0x71690) |
| `src/moe/EntityLibrary.h/.cpp` | 128 / 180 | M | `MoeEntityLibrary` creation, UIDs, lookups and the loading half of 0x70270 |
| `src/moe/Dump.h/.cpp`, `tools/matool/cmd_moe.cpp` | 37 / 269, 92 | O | `matool moe` / `matool db` |
| `tools/re/gen_moe_tables.py` | 294 | O | generates `ClassTables.cpp` from `local/re/maps/objects.md` |
| `tests/moe/*` | 1198 | O | unit tests; `test_retail.cpp` is gated on `OPENMA_GAME_DATA` |

Formats: [moe-stream.md](../formats/moe-stream.md),
[dbnode-stream.md](../formats/dbnode-stream.md).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `moe::Variant::sizeOfType` | `0x0002a160 Variant::SizeOfType` | verified | jump table 0x2a1a4: 0:0 1:1 2:2 3:4 4:1 5:2 6:4 7:4 8:8 9:length 10:8 11:12 12:4 13:blob size 14:12 15:16 16:1 |
| `moe::Variant::reset` | `0x00022d00` (unnamed) | verified | frees the blob, empties the string, type none; scalar, vector, colour, rect and rotation slots keep their bits. The original keeps the blob size word; nothing the port has can see it |
| `moe::Variant::convertFrom` | `0x0002a9c0 Variant::ConvertFrom` | verified | read from the assembly (the pseudocode loses the vec3 `sscanf` and the `sprintf` arguments). None source: no change; same type: Assign; otherwise reset, set the type, then one table per destination: integer widths copy, sign- or zero-extend; float and double through `_ftol2`; uint32 to float/double adds 2^32 when the sign bit is set (exact at PC=53, one rounding at the store); string to number through `atoi`; numbers to string `%d` / `%u` / `%f` (floats and doubles both read the slot as a float); vec2/vec3 to string `"%d, %d"` / `"%d, %d, %d"` of the components passed as doubles (prints their 32-bit halves); colour to string `#RRGGBB` from bytes +0x8e, +0x8d, +0x8c; string to vectors `sscanf("%f, %f[, %f]")`; colour to int32/uint32 copies the scalar slot; vector sources zero the destination's own vector slot, a rotation source sets its own rotation to euler(0,0,0); bool from float/double compares with 0.0 so NaN is true; colour, blob, rotation, rect destinations reset to none; source types a table lacks leave the slot as it was. y of vec2 <-> vec3 passes through the x87 stack (signalling NaN quietened, `throughX87`). One unobservable difference: the string-to-vec3 branch also copies an uninitialised stack buffer into the destination's string slot; the port leaves it empty |
| `moe::Variant::makeString`, `fromPayload` | `0x0002bb70 Variant::Variant_string`, `0x0002a0e0 Variant::RawData`, `0x001f5580 Transform::SetEuler` | verified | strings end at the first NUL; type 14 stores tag 0x201 and the three words in read order |
| `moe::Variant::asInt32` / `asUInt32` / `asUInt8` / `asFloat` / `asBool` / `asString` / `asVec3` / `asColour` | `0x0006a240`, `0x0002bbe0`, `0x0008c1a0`, `0x0006a2f0`, `0x000ace10`, `0x0002c9c0`, `0x0006a3b0`, `0x00088460` (named MAComponentMovie::Helper_88460; it is the colour accessor) | verified | slot when the type matches, else ConvertFrom into a temporary (a static one for AsString, AsVec3 and the colour accessor). AsFloat returns through the x87 stack. AsBool returns the raw byte; the port returns `!= 0` (retail bools are 0 or 1) |
| accessor fallbacks (no conversion rule) | same | deviation | the original returns the temporary's uninitialised slot (a stale static value for AsVec3), recurses without end for a none source and for the colour accessor on anything but a colour; the port returns zeros. No retail value reaches these paths |
| `moe::crtAtoi` | `0x001d1483 atoi` (C runtime) | inferred | VC7 runtime semantics: white space, one sign, decimal digits, wrap on overflow |
| `ma::ftol` (core/X87.h, shared with the other modules) | `0x001d0a50 _ftol2` (C runtime) | inferred | truncation to 64 bits, 0x8000000000000000 for NaN and out of range |
| `formatFixed6` (Variant.cpp) | `0x001d09f5 sprintf "%f"` (C runtime) | inferred | 17 significant digits then zeros, `1.#INF00`-style specials, from the VC7 runtime's behaviour |
| `scanFloats` (Variant.cpp) | `0x001d221a sscanf "%f, %f[, %f]"` (C runtime) | inferred | a field that does not parse ends the scan; value read as a double and stored as a float; beyond the double range HUGE_VAL, below it 0 with the sign (fixed: underflow gave HUGE_VAL) |
| `moe::PropertyBag::hashKey` | `0x0006f450 MoeHash::HashName` | verified | CRC-32 of the key's bytes; "" hashes to 0xFFFFFFFF |
| `moe::PropertyBag::get` / `getByHash` / `find` | `0x00071760 PropertyBag::Get`, `0x000717c0 PropertyBag::GetByHash` | verified | the stored value or the default |
| `moe::PropertyBag::set` / `setByHash` | `0x000718f0 PropertyBag::Set`, `0x0006fc50 PropertyBag::SetByHash`, `0x0006fb70 PropertyBag::Insert` | verified | an existing key is kept, not replaced |
| `moe::DBPropertyBag::hashKey` / `get` | `0x0001d110 HashName`, `0x0002d3d0 DBPropertyBag::Get` | verified | "" hashes to 0 |
| `moe::DBPropertyBag::set` / `setByHash` | `0x0002d6b0 DBPropertyBag::Set`, `0x0002d5f0 DBPropertyBag::SetByHash`, `0x00023b70 Variant::Assign` | verified | replaces an existing key; a none value does not (Assign has no case for it) |
| `moe::readEntityStream` | `0x00070270 MoeEntityStream::Read` (header, records, size checks, bag rules, `0x36876c` first-entity stop) | verified | strings: the original's 516-byte stack buffer is unchecked; the port accepts any length (deviation without effect on retail data) |
| `moe::EntityRecord::makeBag` | `0x0006fc50` per property | verified | type 0 skipped, first of equal keys kept |
| `moe::readDBNodeStream` | `0x0002c1f0 DBNodeStream::Read` (header, records, size checks) | verified | stream type compared before the magic; strings size + 1 zeroed buffer; rotations read, not stored; blobs must be empty; codes above 16 rejected (the original indexes past its table) |
| `moe::DBNodeRecord::makeBag` | `0x0002d5f0` per property | verified | last of equal keys wins, none does not replace. A none value under a new key: the original inserts a copy made by `0x00023cd0 Variant::Variant_copy`, which leaves the type word unset when Assign has no case (none), so the stored type is whatever the memory held; the port stores none. No retail DBNode stream has a type-0 property (checked over every .ggf and .cbx) |
| `moe::classTable` (generated) | `0x0001d670 RuntimeClass::Register`, `0x0006cf50 MoeClassInfo::Register`, every factory | verified | 101 RT + 145 MOE classes; ids and parent ids recomputed and checked by the generator and `test_registry` (RT parent id 0 for "", MOE parent id CRC("") = 0xFFFFFFFF) |
| `moe::findClass` | `0x0006c770 MoeClassInfo::FindById`, the RuntimeClass map (`0x0001d570 RuntimeClass::CreateRegistry`) | verified | |
| `moe::isKindOf` | `0x0006d630 MoeEntity::IsKindOf`, `0x0001d060 RuntimeObj::IsKindOf` | verified | RuntimeObj::IsKindOf answers false for id 0 |
| `moe::keyName`, `className`, `knownName`, `findClassByName` | | openma | name lookups for tools; two-index key formats expand to 0..63 each |
| `moe::Entity::Entity` | `0x0006dbb0 MoeEntity::MoeEntity` | verified | UID, template, creation time 0; visible; +0x35 = 1; not collidable; DrawHelper 1; flags 0x1a0 |
| `moe::Entity::loadProperties` | `0x00071750` (MoeEntity's, returns true) | verified | |
| `moe::Entity::loadBaseProperties` | `0x0006e570 MoeEntity::LoadBaseProperties` | verified | key order and defaults as the original (VisibleEntity defaults to 1 whatever the field holds); Description goes through `0x0006e490`, a copying twin of AsString with the same rules. A corrupt `SetCount` near 2^31 makes both loop that many times (minutes): kept, as the original |
| `moe::Entity::isKindOf` | `0x0006d630 MoeEntity::IsKindOf` | verified | |
| `moe::Entity::setParent` / `setSibling` / `setChild` | `0x00071650`, `0x00071670`, `0x00071690` MoeTreeNode | verified | plain stores |
| `moe::EntityLibrary::createEntity` | `0x0006c790 MoeEntityLibrary::CreateEntity` | verified | remap (vtable +0x1c), MoeEntity for an unknown id with `*unknown`, owner and creation time stamped, appended to the list. The class comes from the factory callback (OpenMA: the entity classes are not ported yet) |
| `moe::EntityLibrary::allocateUid` | `0x0006c030 MoeEntityLibrary::AllocateUID` | verified | retail path (the editor flag 0x368630 is never set); list walk or UID map by the +0x1c flag |
| `moe::EntityLibrary::findByUid` | `0x0006bf50 MoeEntityLibrary::FindByUID` | verified | list walk skips PendingDelete; map mode returns the last registered entity |
| `moe::EntityLibrary::findByFileUid` | `0x0006bf90 MoeEntityLibrary::FindByFileUID` | verified | |
| `moe::EntityLibrary::setUid` | `0x0006d550 MoeEntity::SetUID` + `0x0006c750` (enters the UID map) | verified | |
| `moe::EntityLibrary::instantiate` / `load` | `0x00070270` (loading half), `0x0006bbf0 MoeEntityLibrary::Load` | verified | the six passes of moe-stream.md; a malformed stream creates nothing (the original creates and destroys, same end state) |
| `moe::EntityLibrary::remapClassId` / `onEntityLoaded` | library vtable +0x1c / +0x18 | openma | identity / nothing; the level library's `0x00181970` and `0x001819b0` come with the game port |
| `moe::EntityLibrary::destroy` / `clear` | | openma | port glue (see Missing for the original's Clear and deletion) |
| `moe::createPlainEntity` | | openma | the default factory: a plain `Entity` for every registered MOE id |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x0006cc30 MoeEntityLibrary::Clear`, `0x0006ca60 FlushPendingDeletes`, `0x0006bc90` (list unlink) | tree-walking clear and deferred deletion | the library root and the frame pass (game port) |
| `0x0006c950 CloneEntity`, `0x0006c870 InstantiateByUID`, `0x0006e430 MoeEntity::CopyFrom`, `0x0006c120 ApplyTemplate` | cloning and templates | the entity classes' CopyFrom (game port) |
| `0x0006b970 MoeSystem::LoadRoot`, `0x00070a00 MoeEntityLibrary::LoadFile`, `0x00070130` (reader setup) | file opening and the +0x1c flag around a load | the vfs file layer; the flag is exposed as `setUidMapLookups` |
| `0x00181970`, `0x001819b0`, `0x00181960` MAEntityLibrary | CSubObjectNode remap, SceneNode name, set cleanup | `MoeSubObject` (game port); the hooks exist as virtuals |
| SaveProperties of every class; stream writing | the save side | not needed by the retail game as far as known |
| `0x0002c5b0 ObjectDB::LoadFile` and the reader hooks (+0x10 create, +0x14 bind, +0x04, +0x08, node LoadProperties) | DBNode object creation | ported by unit E01 (`engine::ObjectDB`, `DBNodeDB`; [E01](E01-mgcore.md)); the unregistered id 0x94204817 makes no object, and DBNodeDB's create (0x00022900) faults on it in the original |
| DeclareAttributes / SetAttribute / GetAttribute (all classes) | editor schema by display name | optional (debug inspector) |

## Summary

37 rows: verified 28, deviation 1, inferred 4, openma 4, open 0. Missing: 7 rows.
