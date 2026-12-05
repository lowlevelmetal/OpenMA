# Road definitions and path graphs (.road, .map)

Both are [engine INI](engine-ini.md) files: 45 distinct `.road` and 39
distinct `.map` files on the disc. Readers: `src/fmt/RoadFile.h`,
`src/fmt/PathGraph.h`. Parity: [../parity/fmt.md](../parity/fmt.md). The
world map (`local/re/maps/world.md` section 9) and the AI map (`ai.md` 2.7)
have the runtime side.

## .road: `RoadDef::Load` (MA `0x11ff30`)

The sections are read in this order; neither `[attachments]` nor
`[boundary]` is checked, so without one its keys are looked for in the first
section:

1. `[params]` (optional): `fLength`, `fWidth` (`" %f"`).
2. `[attachments]`: `nPoints` (`" %d"`), then for each point `NextKey("point")`
   and `NextKey("vector")`, each scanned (`" %f, %f, %f"`) only when the
   cursor line has that key; neither result is checked (a line that does not
   scan keeps the previous values). Each pair becomes a ray, `nPoints` of
   them whatever the file holds. OpenMA refuses an `nPoints` above the
   file's line count, which no file can fill.
3. `[model]` (`RoadDef::ReadModelPath` `0x11e890`): `model`, blanks skipped
   (`strspn(" \t")`); the original reads through a null pointer when the key
   is missing. The model path is `["Rainy_"] + the .road's folder + model`:
   `Rainy_` when the road's environment rains (world.md 6.4); an empty value
   gives an empty path. `RWmodel` is not read.
4. `[boundary]`: `point1`, `point2` (`"%f, %f, %f"`): the local box.
5. `[Roads]` (`RoadDef::ParseRoadsSection` `0x11faa0`): `nPoints` (`"%d"`),
   then per point, **line after line**: `NextKey("point")` (scanned
   `"%f, %f, %f"`, three needed), `NextKey("type")`, `NextKey("flags")`,
   then `NextKey` of any line, which must be `nConnects` (`"%d"`), and
   `nConnects` lines each `connect` (`"%d"`, below nPoints). A blank or comment
   line between them breaks the chain. **Any error empties the road's path
   points** (the definition itself still loads).

`type` (`RoadNode::ParseType` `0x11d590`, `strstr` in this order):
`PATHNODE_ROAD` 1, `PATHNODE_SIDEWALK` 2, `PATHNODE_CENTERLINE` 3, else 0.
`flags` (`0x11d1e0`): `PATHNODE_ENTRANCE` bit 0, `PATHNODE_EXIT` bit 1.
`[Comments About File]` is not read; its `TimeAndDate` value holds a
`ctime()` line feed that the CR-only line splitting keeps inside the line.

Every distinct retail road reads without a `[Roads]` error.

## .map: `MoePathGraph::Load` (MA `0x21ae50`)

The AI's mech and road graphs (`\Pathfinding\<Level>_Mech.map`,
`_Traffic.map`). The node lines have an empty key (` = 88 4 0 ...`), so they
are walked with `NextKey` of any line, and a blank line inside a list ends it.

1. `ReadQuadrants` (`0x21a990`): `[Params]` `Quadrants:` (`"%d"`) and a
   `[Quadrants]` section are required, even for none. Each quadrant (vtable
   slot 1, `0x21c5b0`) is a node record (below), then a line
   `"%f %f %f %f %f %f %d"` (bounds and entry count, all 7 needed) and the
   entry node ids. Every retail graph has 0 quadrants.
2. `ReadNodes` (`0x21aca0`): `[Params]` `Nodes:` (`"%d"`), `[Nodes]`
   required, then `Nodes:` node records (`MoePathNode::Read` `0x21b820`):
   * a line `"%d %d %d %f %f %f %d %d"` = id, type, flags, x, y, z,
     connection count, group; at least 7 fields (the group is optional, 0);
   * one line per connection, `"%d"`, refused only when nothing matches: an
     empty line scans as -1 and repeats the previous id.

   The fields go to MoePathNode +8 (id), +4 (type), +0x30 (flags), +0xc
   (position) and +0x2c (group), as the writer (`0x21b3d0`) orders them. The
   ids are linked to nodes afterwards.

Retail: 65,701 nodes and 244,348 links in the 39 distinct graphs; type 1-4
(4 is the mech grid), flags 0-3, group 0 or a large id (census.md 4.10).
