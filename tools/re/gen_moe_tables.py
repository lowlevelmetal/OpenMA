#!/usr/bin/env python3
"""Generate src/moe/ClassTables.cpp from the objects map.

Reads the object-model map (local/re/maps/objects.md):

  Appendix A   every registered class (RuntimeClass and MoeClassInfo families):
               name, parent, class id, object size, factory address
  Appendix B   every class's serialized property keys ("Serialized keys" tables)
  section 4.4  the base keys MoeEntity::LoadBaseProperties reads

plus the keys and key formats listed below (EXTRA_KEYS, EXTRA_PATTERNS), each
with the function that reads it, and writes the class registry and the key dictionary as C++ tables. The output
holds names, sizes, hashes and addresses only (facts the data files depend
on), no code from the executable.

Every class id in Appendix A is checked against the engine's CRC-32 of the
name (seed 0xFFFFFFFF, no final inversion); a mismatch stops the script.

Usage: gen_moe_tables.py <maps dir> <out .cpp>
       (e.g. gen_moe_tables.py local/re/maps src/moe/ClassTables.cpp)
"""

import os
import re
import sys
import zlib

# Keys Appendix B and section 4.4 do not list, with where they come from. Each
# is a string of the executable whose CRC-32 is a key the retail data stores
# on the class named (checked against every distinct entity and DBNode stream
# of the extracted archives).
EXTRA_KEYS = [
    # subobj.md 3.1 / gameobj.md 4.3: MAEntityLibrary::OnEntityLoaded 0x1819b0
    # copies a MoeSubObject's "SceneNode" string into its name.
    "SceneNode",
    # The DBNode reader's bind hook 0x2bcb0 reads every node's id from this key
    # (DBPropertyBag::Get with the literal string; CompParent/CompChild/
    # CompSibling refer to these ids).
    "SerializeObj::ID",
    # world.md 3: MATerrainInfo's zone layer keys are "<layer>" + suffix
    # (MATerrainInfo::LoadLayerBitmap 0x192180 formats "%sBitmap",
    # "%snUsedBits", "%snBitfields"; the editor-only "%sWidth", "%sHeight",
    # "%snBits" come from the save side 0x1916e0). Every retail level has
    # one layer, "Impassable".
    "ImpassableBitmap",
    "ImpassablenUsedBits",
    "ImpassablenBitfields",
    "ImpassableWidth",
    "ImpassableHeight",
    "ImpassablenBits",
    # MAMech's animation keys: MAMech::LoadProperties 0xf8f20 reads one float
    # per entry of the key table at 0x34bf2c. The same strings name its
    # editor attributes (GetAttribute 0xf1750, SetAttribute 0xf5520,
    # DeclareAttributes 0xfba20).
    "AnimBack", "AnimGetup", "AnimJump", "AnimLandForward", "AnimLandStand",
    "AnimLeftBackStand", "AnimLeftGimp", "AnimLeftGimpStand", "AnimLeftGimpTurn",
    "AnimLeftGimpWalk", "AnimLeftWalkStand", "AnimRightBackStand", "AnimRightGimp",
    "AnimRightGimpStand", "AnimRightGimpTurn", "AnimRightGimpWalk",
    "AnimRightWalkStand", "AnimRun", "AnimStand", "AnimStandBack",
    "AnimStandLeftGimp", "AnimStandRightGimp", "AnimStandWalk", "AnimTurn",
    "AnimWalk",
    # Short keys the load functions take from string globals: MABarrel
    # (0x10e500), MAWaypoint (0x176d50; also its attribute name in
    # 0x176920/0x1769c0), MAModSubObjectEffect (0x121b50), MAActionDropShip
    # (0x167b60), MAModSubObjectScale/Position/Blend (0x15f020, 0x15ae60,
    # 0x15cc40, all with the string at 0x30b3f0).
    "AMS",
    "Jump",
    "Kill",
    "Land",
    "Loop",
    # A key of the editor classes inside the MAVariantDB blob of the Frosty
    # levels; the string is MAMech's attribute name (0xf1750, 0xfba20).
    "Mech Type",
]

# Keys built with sprintf-style formats that Appendix B does not list. One
# "%d" expands to 0..4095, two to 0..63 each (ClassRegistry.cpp).
EXTRA_PATTERNS = [
    # MARoot::LoadProperties 0x1007c0 (formats at 0x2ff6b0 "am%d" and 0x2ff698
    # "mf%d", the rest literal): allowable mechs, mission flags, objectives.
    "am%d",
    "mf%d",
    "mfname%d",
    "ObjectiveEditorName%d",
    "ObjectiveEnabledBool%d",
    "ObjectiveItemText%d",
    "ObjectiveItemDesc%d",
    "ObjectiveImage%d",
    "SoundEvent%d",
    "NumObjectiveVars%d",
    "ob%dvar%d",
    "NumObjectiveObjects%d",
    "ob%dobj%d",
    # MarkerInfo::LoadProperties 0x17d1b0.
    "mname%d",
    "m_pos%d",
    # MATerrainInfo::LoadProperties 0x13c560 (world.md 3).
    "TextureName%d",
    # MATerrainInfo::LoadBitfieldDescs 0x19b300: "%sBF%dName" ... for the
    # layer "Impassable" (see EXTRA_KEYS).
    "ImpassableBF%dName",
    "ImpassableBF%dMask",
    "ImpassableBF%dShift",
    "ImpassableBF%dNBits",
    "ImpassableBF%dColor0",
    "ImpassableBF%dColor1",
    "ImpassableBF%dSpread",
]

# Ids that are not registered classes but occur in the data, with the name
# they hash from (subobj.md 3.1 and 8, census.md 4.6/4.7, _critic2.md 3.1 #34).
KNOWN_NAMES = [
    # Moe class id of the .MTB scene-node records; MAEntityLibrary::RemapClassId
    # 0x181970 turns it into MoeSubObject.
    ("CSubObjectNode", "unregistered Moe class, remapped to MoeSubObject by the level library"),
    # 5 entities in the Frosty multiplayer levels ("Weapon Variant Table").
    ("MAVariantTable", "unregistered Moe class, loads as a plain MoeEntity"),
    # DBNode stream types.
    ("ChatterBox", "DBNode stream type of the .cbx sound databases"),
    ("MAVariantDB", "DBNode stream type of the blob inside MAVariantTable"),
]


def engine_crc(s):
    """The engine's CRC-32: zlib's without the final inversion."""
    return zlib.crc32(s.encode("latin-1")) ^ 0xFFFFFFFF


def runtime_hash(s):
    """HashName (0x1d110): 0 for an empty name, else the engine CRC."""
    return 0 if not s else engine_crc(s)


def read_lines(path):
    with open(path, encoding="utf-8") as f:
        return f.read().split("\n")


def section(lines, heading_prefix):
    start = next(i for i, l in enumerate(lines) if l.startswith(heading_prefix))
    level = len(heading_prefix) - len(heading_prefix.lstrip("#"))
    end = len(lines)
    for i in range(start + 1, len(lines)):
        l = lines[i]
        if l.startswith("#"):
            lv = len(l) - len(l.lstrip("#"))
            if lv <= level:
                end = i
                break
    return lines[start:end]


def cells(line):
    return [c.strip() for c in line.strip().strip("|").split("|")]


def parse_classes(lines):
    rows = []
    for l in section(lines, "## Appendix A"):
        if not l.startswith("| RT") and not l.startswith("| MOE"):
            continue
        c = cells(l)
        fam, name, parent, cid, size, factory = c[0], c[1], c[2], c[3], c[4], c[5]
        name = name.replace("&nbsp;", "").strip()
        parent = "" if parent == "-" else parent
        cid = int(cid, 16)
        size = 0 if size == "?" else int(size, 16)
        factory = int(factory, 16)
        if engine_crc(name) != cid:
            raise SystemExit(f"class id of {name} is {cid:#010x}, CRC-32 says {engine_crc(name):#010x}")
        if fam == "RT":
            # RuntimeClass::Register 0x1d670: parent id = HashName(parent), 0 when empty.
            parent_id = runtime_hash(parent)
        else:
            # EntityType::Register 0x6cf50: MoeHash of the parent name; "" hashes to the seed.
            parent_id = engine_crc(parent)
        rows.append((fam, name, parent, cid, parent_id, size, factory))
    if len(rows) != 246:
        raise SystemExit(f"expected 246 classes in Appendix A, found {len(rows)}")
    return rows


def parse_keys(lines):
    keys, patterns = set(), set()
    in_keys = False
    for l in section(lines, "## Appendix B"):
        if l.startswith("Serialized keys"):
            in_keys = True
            continue
        if not in_keys:
            continue
        if l.startswith("| key") or l.startswith("|---") or not l.strip():
            continue
        if not l.startswith("|"):
            in_keys = False
            continue
        key = cells(l)[0]
        if key.endswith("(sprintf)"):
            patterns.add(key[: -len("(sprintf)")].strip())
        else:
            keys.add(key)
    for l in section(lines, "### 4.4"):
        for tok in re.findall(r"`([^`]+)`", l):
            if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_%]*", tok):
                continue
            (patterns if "%" in tok else keys).add(tok)
    keys.update(EXTRA_KEYS)
    patterns.update(EXTRA_PATTERNS)
    return keys, patterns


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def main():
    if len(sys.argv) != 3:
        print("usage: gen_moe_tables.py <maps dir> <out .cpp>", file=sys.stderr)
        return 2
    maps, out = sys.argv[1], sys.argv[2]
    lines = read_lines(os.path.join(maps, "objects.md"))
    classes = parse_classes(lines)
    keys, patterns = parse_keys(lines)

    key_rows = sorted(((engine_crc(k), k) for k in keys))
    for a, b in zip(key_rows, key_rows[1:]):
        if a[0] == b[0]:
            raise SystemExit(f"key hash collision: {a[1]!r} and {b[1]!r}")

    o = []
    o.append("// Generated by tools/re/gen_moe_tables.py from the object-model map (objects.md")
    o.append("// Appendix A and B, section 4.4) and the keys listed in the script. Do not edit:")
    o.append("// re-run the generator. Names, sizes, ids and factory addresses are facts the data")
    o.append("// depends on; ids are the engine's CRC-32 of the name (checked by the script).")
    o.append('#include "moe/ClassTables.h"')
    o.append("")
    o.append("namespace ma::moe {")
    o.append("namespace {")
    o.append("")
    o.append("// clang-format off")
    o.append("// Registration order of Appendix A. RuntimeClass parent ids follow")
    o.append("// RuntimeClass::Register 0x1d670 (HashName, 0 for no parent); MoeClassInfo parent ids")
    o.append("// follow EntityType::Register 0x6cf50 (MoeHash of the name, the seed for \"\").")
    o.append("// Size 0 = not known. The factory is the class's create function in the original.")
    o.append("constexpr ClassInfo kClasses[] = {")
    for fam, name, parent, cid, pid, size, factory in classes:
        f = "ClassFamily::Runtime" if fam == "RT" else "ClassFamily::Moe"
        o.append(
            f"    {{{f}, {cstr(name)}, {cstr(parent)}, 0x{cid:08x}u, 0x{pid:08x}u, 0x{size:x}u, 0x{factory:08x}u}},"
        )
    o.append("};")
    o.append("")
    o.append("// Serialized property keys with a known string, sorted by hash.")
    o.append("constexpr KeyName kKeys[] = {")
    for h, k in key_rows:
        o.append(f"    {{0x{h:08x}u, {cstr(k)}}},")
    o.append("};")
    o.append("")
    o.append("// Keys built with sprintf from one or two indices (\"%d\"; see ClassRegistry.cpp).")
    o.append("constexpr std::string_view kKeyPatterns[] = {")
    for p in sorted(patterns):
        o.append(f"    {cstr(p)},")
    o.append("};")
    o.append("")
    o.append("// Ids in the data that are not registered classes, and stream types.")
    o.append("constexpr KnownName kKnownNames[] = {")
    for n, what in KNOWN_NAMES:
        o.append(f"    {{0x{engine_crc(n):08x}u, {cstr(n)}}}, // {what}")
    o.append("};")
    o.append("")
    o.append("// clang-format on")
    o.append("")
    o.append("} // namespace")
    o.append("")
    for ret, fn, table in (
        ("std::span<const ClassInfo>", "classTable", "kClasses"),
        ("std::span<const KeyName>", "keyTable", "kKeys"),
        ("std::span<const std::string_view>", "keyPatterns", "kKeyPatterns"),
        ("std::span<const KnownName>", "knownNames", "kKnownNames"),
    ):
        o.append(f"{ret} {fn}() {{")
        o.append(f"    return {table};")
        o.append("}")
    o.append("")
    o.append("} // namespace ma::moe")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(o) + "\n")
    print(f"{out}: {len(classes)} classes, {len(key_rows)} keys, {len(patterns)} key patterns")
    return 0


if __name__ == "__main__":
    sys.exit(main())
