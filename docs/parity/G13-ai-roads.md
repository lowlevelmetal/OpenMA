# Parity record: G13 (AI behaviour entities, waypoints and roads)

## Scope

Unit G13 of the port plan: the entities that give the AI its orders and
routes, and the road pieces. An MAAIGroup ("AI Orders") holds MAEvent
children, one of them active; the active event's first MABehavior child
(MAFollow, MADefend, MAAttack or MAPatrol) is what the unit's brain (unit
G11) follows, and a triggered event of at least the active one's priority
takes over. MAWaypointGroup routes (Normal, Loop, Reverse, PingPong) through
their MAWaypoint children, each with a pause, a speed and a jump flag and a
path node for the brains. MARoad pieces read a .road definition once per
path into a cache, instantiate its model at their position and rotation,
place their attachment rays and AI points in the world, and LinkRoads joins
the attachments of neighbouring pieces after the activation pass; MARoadGroup
is the folder they must sit in. The AI drives on the level's compiled road
graph (*_Traffic.map, unit E17/G11), not on the pieces (world.md 9.3, 9.4).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/ai/MABehavior.h/.cpp` | 57 / 58 | P | MABehavior (0x98 bytes, 24 slots), the shared Activate of the targeted behaviours |
| `src/game/ai/MAFollow.h/.cpp` | 59 / 69 | P | MAFollow (0xa0 bytes) |
| `src/game/ai/MADefend.h/.cpp` | 61 / 88 | P | MADefend (0xa0 bytes), its helper sphere |
| `src/game/ai/MAAttack.h/.cpp` | 63 / 75 | P | MAAttack (0xa8 bytes) |
| `src/game/ai/MAPatrol.h/.cpp` | 38 / 38 | P | MAPatrol (0x98 bytes) |
| `src/game/ai/MAEvent.h/.cpp` | 79 / 106 | P | MAEvent (0xa4 bytes) |
| `src/game/ai/MAAIGroup.h/.cpp` | 79 / 117 | P | MAAIGroup (0xa4 bytes): the orders' switching |
| `src/game/ai/MAWaypoint.h/.cpp` | 76 / 85 | P | MAWaypoint (0xe4 bytes, 26 slots) |
| `src/game/ai/MAWaypointGroup.h/.cpp` | 97 / 149 | P | MAWaypointGroup (0xac bytes): the routes |
| `src/game/ai/RegisterG13.cpp`, `G13.regunit` | 40 / 1 | P | the eleven classes' factories |
| `src/game/ai/G13Pending.h/.cpp` | 42 / 27 | O | the stubs of G13's calls into code not ported yet |
| `src/game/world/roads/RoadDef.h/.cpp` | 113 / 153 | P | the road definition, its rays and nodes, ParseRoadsSection's game part, LinkRoads |
| `src/game/world/roads/MARoad.h/.cpp` | 154 / 277 | P | MARoad (0x170 bytes, 25 slots), the definition cache 0x00388c20 |
| `src/game/world/roads/MARoadGroup.h/.cpp` | 43 / 44 | P | MARoadGroup (0x98 bytes) |
| `src/game/world/roads/TransformVariant.h/.cpp` | 32 / 36 | M | the type-14 Variant as a rotation |
| `tests/game/ai/*` | 1137 | O | unit tests; `test_retail_roads.cpp` and `test_retail_ai.cpp` are gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x11d0f0-0x1206ff (roads), 0x1245f0-0x126bcf (AI
orders), 0x1766d0-0x1779d5 (waypoints) and the static initialisers
0x2356d0-0x236388 (191 functions).

Classes (vtables primary, receiver at +0x24, property interface at +0x20):
MARoad (0x3032b8, 0x3032a8, 0x3032b0), MARoadGroup (0x303400, 0x3033ec,
0x3033f4), MAFollow (0x303e18, 0x303e08, 0x303e10), MADefend (0x303f48,
0x303f38, 0x303f40), MAAttack (0x304058, 0x304048, 0x304050), MAPatrol
(0x304280, 0x304270, 0x304278), MAEvent (0x304310, 0x304300, 0x304308),
MABehavior (0x304410, 0x3043fc, 0x304404), MAAIGroup (0x304498, 0x304488,
0x304490), MAWaypoint (0x30f508, 0x30f4f4, 0x30f4fc), MAWaypointGroup
(0x30f6a0, 0x30f68c, 0x30f694). Each slot was read from the vtable (REA
read_bytes and local/re/index/vtables.tsv): MARoad's slot 3 is the ICF
"return false" 0x0021cca0 and its new slot 24 the no-op 0x00011b30 (the
damage message's handler, which MATerrain overrides); the slots whose body
is a forward to, a copy of or a jump to what the class inherits
(0x00124720, 0x00124670, 0x00122280, 0x00133f70, 0x00126800/0x00126810,
0x00126890, 0x00131b00, 0x00131b10, 0x001321c0, 0x0017b690, 0x001433e0) are
inherited and cited in the headers. The editor slots 16-18 are not ported.

## Functions

Every function was read with REA (`batch_decompile`/`procedure_pseudo_code`);
the assembly was read where the pseudocode lost the `this` of a call or a
float comparison (0x0011d360, 0x0011d4a0, 0x0011d7a0, 0x0011d7d0, 0x0011ea60,
0x0011eff0, 0x0011ff30, 0x00120330, 0x00120480, 0x00124620, 0x00124ef0,
0x00126100, 0x00126910, 0x001269e0, 0x00126a40, 0x00176770, 0x00177110,
0x001772b0). The unit has no x87 review list; the one float computation,
LinkRoads' comparison, is noted on its row.

### Roads

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MARoad::MARoad` | `0x0011ee30 MARoad::MARoad` | verified | an empty definition and path, no model, position 0, rotation SetEuler(0, 0, 0) (0x201); flag 0x80 cleared; length and width 0; +0x80 = 1; ShadowReceiverType 1. The boundary corners (+0xc4) are not set by the original (zero in the port) |
| `MARoad::create` | `0x0011f110 MARoad::Create` | verified | 0x170 bytes |
| `MARoad::~MARoad` | `0x0011f920 MARoad::ScalarDeletingDtor`, `0x0011f1c0` | verified | Deactivate's body (called directly), then the members and MAEntity's |
| `MARoad::validate` | `0x0011ea60` (named maybe_MARoad::PostLoad) | verified | assembly read: MAEntity's Validate (0x00103f50), then a parent kind of MARoadGroup; otherwise the error becomes "MARoad requires a 'MARoadGroup' parent" (assigned, not appended) |
| `MARoad::isValidParent` | `0x0021cca0` (ICF, unit E06's) | verified | false |
| `MARoad::typeName` | `0x0011d1d0` | verified | "Road Piece" |
| `MARoad::activate` | `0x001203f0` (named maybe_MARoad::Activate) | verified | MAEntity's Activate (0x00103500, called directly); outside the editor's mode the environment's UID (0x0011d320); CreateModel; outside the editor the model made not collidable (SetCollidable(0, 1)); a failed model runs slot 10 and answers false |
| `MARoad::onRemove` | `0x0011ef10` (named maybe_MARoad::Deactivate) | verified | 0x00070d20 (nothing), the attachments emptied, each node's links then the nodes emptied, the model's slot 4 (DestroyTree) and +0xdc cleared |
| `MARoad::copyFrom` | `0x0011eb30 MARoad::CopyFrom` | deviation | the path, position and rotation always (the rotation by the 0x0011d5f0 copy); length and width without keepIdentity; MAEntity's. OpenMA: the fields are read only from another MARoad (the original's IsKindOf answer is dropped) |
| `MARoad::classInfo` | `0x0011d0f0 MARoad::GetClassInfo` | verified | 0x0034c7cc |
| `MARoad::onDamageMessage` | slot 24, `0x00011b30` | verified | no-op |
| `MARoad::saveProperties` | `0x0011f240 MARoad::SaveProperties` | verified | RoadDefinition (string), RoadPosition (vec3), RoadRotation (type 14), MAEntity's |
| `MARoad::loadProperties` | `0x0011f400 MARoad::LoadProperties` | verified | RoadDefinition ("" by default, up to the first NUL); RoadOrientation (a Double Variant of -1000000 by default; assembly read: AsFloat stored as a float, reloaded and compared with the double -1000000 at 0x00303350, equal ordered): present, the rotation is SetEuler(o, 0, 0) (0x001f5580); absent, RoadRotation with the current rotation as default; RoadPosition (current by default); MAEntity's |
| `MARoad::handleMessage` | `0x0011d190` (unnamed; MATerrain's receiver too) | verified | MoeEntity's, then type 0x65 (the damage message) to slot 24 |
| `MARoad::createModel` | `0x00120330 MARoad::CreateModel` | verified | assembly read: an empty path answers true; GetCached into +0x98; +0x160 = the first attachment; the model through World::Get's ResourceCache (0x000fc7e0); the World's scene's AddToScene(node, 1, 1), SetOwner, the node's slots 12 (position) and 13 (rotation), SetCastShadow(0), then the rays placed (0x0011d360). OpenMA: a World without a scene manager adds nothing |
| `MARoad::getCachedDefinition` | `0x00120270 RoadDef::GetCached` | verified | the CRC-32 without case of the path; a hit copies the cached definition (0x0011e810) and makes its attachments this piece's with no link (the world rays stay the cached piece's until placed); a miss loads (0x0011ff30) into the piece's definition and stores a copy (0x0011fdb0). The cache lives for the run (its only clear is the exit's destructor), so a path keeps the model path (rainy or not) of the first level that loaded it |
| `MARoad::loadDefinition` | `0x0011ff30 RoadDef::Load` (game part; the format part is fmt's) | deviation | IniFile::Load through the game's file manager (false when the file does not open); fLength/fWidth into the definition when present; each attachment Ray::Set twice (point, vector normalized), owner this piece, unlinked, placed (0x0011d6a0), appended; ReadModelPath; the boundary; ParseRoadsSection with owner 0. OpenMA: a file the format refuses (no model key, where the original reads through a null pointer; an attachment count beyond the file's lines) does not load; a missing boundary key gives 0 where the original keeps the definition's previous value |
| `MARoad::rainy` | `0x0011e890 RoadDef::ReadModelPath` (game part; the path rule is fmt's `RoadFile::modelPath`) | verified | "Rainy_" when the piece's environment UID (+0x164) names an entity of its library whose PrecipEffectID (0x000d4cb0, G18) is non-zero and g_rainEffect (0x00387d0c) is set; both are pending stubs (no rain), so Mission02 and Mission04, whose archives hold only the Rainy_ models, get no road models until G18 lands |
| `MARoad::placeRays` | `0x0011d360` (unnamed) | verified | assembly read: every attachment's ray, then every node's (+0xc), by the piece's position (+0xec) and rotation (+0x100) |
| `MARoad::modelNode` | `0x0011d1c0` (unnamed) | verified | +0xdc; G02's BlobShadow::SetShadowTypeCB reads it |
| `RoadRay::transform` | `0x0011d280` (named RoadNode::Transform) | verified | UpdateMatrix when dirty; the 16 floats of the rotation's matrix with row 3 replaced by the position; the local ray copied to the world one; the point by Matrix4::TransformPoint, the direction by Vec3::RotateByMatrix3 |
| `RoadRay::placeByOwner` | `0x0011d6a0` (unnamed) | verified | the owner's model node's world matrix (+0x110), or without a model the owner's rotation matrix with its position as row 3; then as Transform |
| `makeRoadNode`, `parseRoadNodes` | `0x0011faa0 RoadDef::ParseRoadsSection` (game part over `fmt::readRoadsSection`) | verified | the nodes resized to nPoints and each assigned: type, flags, owner (the argument: 0 for a piece, the corporal's UID for MACorporal::LoadRoadNodes), Ray::Set(point, (0, 0, 1)), the links; a failure drops every node and answers false |
| `RoadDef` (struct), `RoadRay`, `RoadNode` | `0x0011d230`, `0x0011d800`, `0x0011d830`, `0x0011d860`, `0x0011d8a0`, `0x0011d930`, `0x0011d9c0`, `0x0011da4c`, `0x0011db00`, `0x0011db90`, `0x0011dc20`, `0x0011dd50`, `0x0011de10`, `0x0011dfa8`, `0x0011dfd0`, `0x0011e020`, `0x0011e080`, `0x0011e100`, `0x0011e180`, `0x0011e270`, `0x0011e2e0`, `0x0011e36c`, `0x0011e390`, `0x0011e410`, `0x0011e490`, `0x0011e520`, `0x0011e650`, `0x0011e777`, `0x0011e7b0`, `0x0011e810`, `0x0011ebf0`, `0x0011ec00`, `0x0011eca0`, `0x0011f740`, `0x0011f7b6`, `0x0011f940`, `0x0011f9f0`, `0x0011fa50`, `0x0011fdb0`, `0x0011fee0` | verified | STLport's vector, string and hash map code for the 0x38-byte attachment records, the int links, the 0x54-byte nodes, the 0x44-byte definition and the cache's 0x4c-byte buckets (and their exception unwind blocks): replaced by std::vector, std::string and std::unordered_map; the cache is only looked up, never iterated |
| `loadIniFile` | `0x001ff510 IniFile::Load` (the road code's call) | openma | the fmt reader has no file layer; the file read whole through World::defaultFileManager |
| `linkRoads` | `0x0011d7d0` (unnamed) | verified | assembly read: post-order from the root, 0x0011d450 (every piece's attachment links cleared), then post-order 0x0011d7a0 with the root as context. OpenMA: a null root does nothing |
| `clearLinksCB` | `0x0011d450` (unnamed) | verified | |
| `linkRoadCB` | `0x0011d7a0` (unnamed) | verified | assembly read: for a piece, the whole tree from the root walked post-order with 0x0011d4a0 and the piece as context |
| `linkAttachmentsCB` | `0x0011d4a0` (unnamed) | verified | assembly read: another piece; for each attachment of the context piece, the first attachment of the visited one whose world point differs by less than 0.1f (0x0030319c) in x, then z, then y: each difference subtracted on the x87 from the two floats and rounded to a float argument for Math::Abs (FSTP), compared ordered (NaN never joins); the two link each other's owner |
| `variantFromTransform` | `0x0011d640` (unnamed) | deviation | the original's type-14 Variant holds the whole Transform; the port's keeps the form flags and three words: an Euler-form rotation (the only kind the data and MARoad hold) keeps its flags and angles. OpenMA: another form is stored as the Euler angles of its matrix, tag 0x201 |
| `variantAsTransform` | `0x0011eff0` (unnamed) | deviation | assembly read: type 14 gives its transform (the identity form when its tag says so, the Euler angles otherwise: the same matrix as the original's copy). Another type is converted to 14 through a static scratch Variant (0x00388c40), which yields None, and the original recurses without end; OpenMA answers the identity Euler form |
| `MARoadGroup::MARoadGroup` | `0x00120530` (unnamed) | verified | flag 0x80 cleared |
| `MARoadGroup::create` | `0x00120580 MARoadGroup::Create` | verified | 0x98 bytes |
| `MARoadGroup::~MARoadGroup` | `0x00120560 MARoadGroup::ScalarDeletingDtor`, `0x00120460` | verified | |
| `MARoadGroup::isValidParent` | `0x00120480 MARoadGroup::IsValidParent` | verified | assembly read: kind of MATerrain, MARoadGroup or MAGroup, then 0x00070d30 (true) |
| `MARoadGroup::typeName` | `0x00120520` | verified | "Road Group" |
| `MARoadGroup::classInfo` | `0x00120450 MARoadGroup::GetClassInfo` | verified | 0x0034c7f4 |

### AI orders

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MABehavior::MABehavior` | `0x00126620` (unnamed) | verified | MAEntity's (no flag change) |
| `MABehavior::create` | `0x001266e0 MABehavior::Create` | verified | 0x98 bytes |
| `MABehavior::~MABehavior` | `0x001267b0`, `0x00126640` | verified | |
| `MABehavior::isValidParent` | `0x00126660` (named MAEntityShared_IsValidParent_126660) | verified | kind of MAEvent, then 0x00070d30 (true); slot 3 of all five behaviour classes |
| `MABehavior::typeName` | `0x001266a0` | verified | "AI Behavior" |
| `MABehavior::copyFrom` | `0x001266b0 MABehavior::CopyFrom` | verified | MAEntity's |
| `MABehavior::classInfo` | `0x00126610 MABehavior::GetClassInfo` | verified | 0x0034c9b0 |
| `MABehavior::activateWithTarget` (MAFollow, MADefend, MAAttack `activate`) | `0x00124620` (named MAEntityShared_Activate_124620) | deviation | assembly read: MAEntity's Activate (0x00103500); the target UID (+0x98) looked up in the entity's library (+0x68, FindByUID(uid, 1)); none, or one not kind of MACorporal, sets it to 0; true. OpenMA: an entity without a library finds nothing |
| `MAFollow::MAFollow`, `create`, `~MAFollow` | `0x00124780`, `0x001248b0`, `0x001247c0`, `0x00124600` | verified | flag 0x8; FollowUID 0, FollowRadius 50 (0x42480000) |
| `MAFollow::typeName` | `0x00124680` | verified | "AI Behavior - Follow" |
| `MAFollow::copyFrom` | `0x00124730 MAFollow::CopyFrom` | deviation | without keepIdentity the UID and radius; MAEntity's. OpenMA: read only from an MAFollow |
| `MAFollow::classInfo` | `0x001245f0` | verified | 0x0034c8e8 |
| `MAFollow::saveProperties`, `loadProperties` | `0x00124990`, `0x00124b10` | verified | FollowUID (uint32), FollowRadius (float, AsFloat stored as a float); current values as defaults |
| `MADefend::MADefend`, `create`, `~MADefend` | `0x00124dc0`, `0x00124f60`, `0x00124e00`, `0x00124cb0` | verified | flag 0x8; DefendUID 0, Radius 100 (0x42c80000) |
| `MADefend::typeName` | `0x00124cd0` | verified | "AI Behavior - Defend" |
| `MADefend::copyFrom` | `0x00124d70 MADefend::CopyFrom` | deviation | the radius, then the UID, whatever keepIdentity says; MAEntity's. OpenMA: read only from an MADefend |
| `MADefend::drawHelper` | `0x00124ef0` (unnamed, slot 19) | deviation | assembly read: RenderHelper::Get first; with a UID that the library finds, DrawSphere at MACorporal::GetPosition (0x000e7700) of it, the radius, 20 segments, the colour bytes ff 00 00 40. OpenMA: a target that is not a corporal draws nothing |
| `MADefend::classInfo` | `0x00124ca0` | verified | 0x0034c910 |
| `MADefend::saveProperties`, `loadProperties` | `0x00125040`, `0x001251c0` | verified | DefendUID (uint32), Radius (float) |
| `MAAttack::MAAttack`, `create`, `~MAAttack` | `0x001254f0`, `0x001256c0`, `0x00125540`, `0x00125360` | verified | UID, set and player 0; flag 0x8; timeout 3 (0x40400000) |
| `MAAttack::typeName` | `0x00125380` | verified | "AI Behavior - Attack" |
| `MAAttack::copyFrom` | `0x00125490 MAAttack::CopyFrom` | deviation | without keepIdentity the UID, set, player, timeout (that order); MAEntity's. OpenMA: read only from an MAAttack |
| `MAAttack::classInfo` | `0x00125350` | verified | 0x0034c938 |
| `MAAttack::saveProperties`, `loadProperties` | `0x001257b0`, `0x00125a50` | verified | AttackUID, AttackSet (uint32), AttackTimeout (float), AttackPlayer (uint32) |
| `MAPatrol::MAPatrol`, `create`, `~MAPatrol` | `0x00125d90`, `0x00125de0`, `0x00125dc0`, `0x00125d30` | verified | flag 0x8 |
| `MAPatrol::typeName`, `copyFrom`, `classInfo` | `0x00125d50`, `0x00125d60`, `0x00125d20` | verified | "AI Behavior - Patrol"; MAEntity's CopyFrom; 0x0034c960 |
| `MAEvent::MAEvent`, `create`, `~MAEvent` | `0x001260a0`, `0x00126220`, `0x001260e0`, `0x00125ec0` | verified | not triggered, TriggerID and Priority 0; flag 0x8 |
| `MAEvent::isValidParent` | `0x00125ee0 MAEvent::IsValidParent` | verified | kind of MAAIGroup, then true |
| `MAEvent::typeName` | `0x00125f20` | verified | "AI Event" |
| `MAEvent::activate` | `0x00126100` (named maybe_MAEvent::Activate) | deviation | assembly read: MAEntity's; a TriggerID the library finds and that is kind of MATrigger gets this event as a target (0x00175f90, G28). Answers ai.md's open question of where the event is flagged: the trigger's targets receive its MATriggerMsg. OpenMA: an entity without a library finds nothing |
| `MAEvent::replaceSetMember` | `0x00126070 MAEvent::RemapEntityUID` | verified | the TriggerID follows; then MoeEntity's (0x0006dac0) |
| `MAEvent::copyFrom` | `0x00126020 MAEvent::CopyFrom` | deviation | without keepIdentity the trigger and priority; MAEntity's. OpenMA: read only from an MAEvent |
| `MAEvent::classInfo` | `0x00125eb0` | verified | 0x0034c988 |
| `MAEvent::saveProperties`, `loadProperties` | `0x00126300`, `0x00126480` | verified | TriggerID, Priority (both uint32) |
| `MAEvent::handleMessage` | `0x00125ff0` (unnamed) | verified | MoeEntity's, then type 0x6a (MATriggerMsg) sets +0x98 |
| `MAAIGroup::MAAIGroup`, `create`, `~MAAIGroup` | `0x00126980`, `0x00126af0`, `0x001269c0`, `0x001267e0` | verified | no event or behaviour, not changed; flag 0x8 |
| `MAAIGroup::isValidParent` | `0x0013ca90` (shared, unit G15's body) | verified | any parent (then 0x00070d30, true); written here as the class's slot |
| `MAAIGroup::typeName` | `0x00126820` | verified | "AI Orders" |
| `MAAIGroup::update` | `0x00126a40 MAAIGroup::Update` | verified | assembly read: the first MAEvent child whose flag is set (none: MAEntity's Update only); its flag cleared; with no active event it becomes active, changed set, its first MABehavior child (when there is one) the behaviour; otherwise SetActiveEvent when the active one's priority is not greater (signed JG); then MAEntity's Update (0x00103310) |
| `MAAIGroup::activate` | `0x001269e0` (named maybe_MAAIGroup::Activate) | verified | assembly read: MAEntity's; SelectInitialEvent; a parent kind of MAMover whose brain (slot 42) exists gets the parent's first MAAIGroup child at brain +0x174 (pending stub, G11) |
| `MAAIGroup::copyFrom` | `0x001268e0 MAAIGroup::CopyFrom` | verified | MAEntity's |
| `MAAIGroup::classInfo` | `0x001267d0` | verified | 0x0034c9d8 |
| `MAAIGroup::setActiveEvent` | `0x001268a0` (unnamed) | verified | a different event becomes active, changed set, its first behaviour (when it has one) the behaviour |
| `MAAIGroup::selectInitialEvent` | `0x00126910` (unnamed) | verified | assembly read: the first event child with TriggerID 0; its flag cleared; when not already active, as SetActiveEvent |

### Waypoints

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAWaypoint::MAWaypoint` | `0x00176880 MAWaypoint::MAWaypoint` | verified | MADummyObj's, the path node's (zero); flags & ~0x400 \| 0x108; pause, speed, jump 0 |
| `MAWaypoint::create`, `~MAWaypoint` | `0x00176a80`, `0x00176900`, `0x001766e0` | verified | 0xe4 bytes; the path node's destructor, then MADummyObj's |
| `MAWaypoint::validate` | `0x00176750` (named maybe_MAWaypoint::PostLoad) | verified | MAEntity's Validate |
| `MAWaypoint::isValidParent` | `0x00176770 MAWaypoint::IsValidParent` | verified | assembly read: a parent kind of MAWaypointGroup (0x00389224; ai.md swapped the two waypoint ids) |
| `MAWaypoint::typeName` | `0x00176760` | verified | "Waypoint" |
| `MAWaypoint::copyFrom` | `0x00176820 MAWaypoint::CopyFrom` | deviation | the pause always; without keepIdentity the path node (MoePathNode's copy 0x0021b5f0, which appends the links) and the speed; never the jump flag; MADummyObj's. OpenMA: read only from an MAWaypoint |
| `MAWaypoint::classInfo` | `0x001766d0` | verified | 0x0034d7dc |
| `MAWaypoint::setPosition` | `0x00176a40` (slot 25) | verified | the position (+0x98) and the path node's (+0xb0) |
| `MAWaypoint::saveProperties`, `loadProperties` | `0x00176b30`, `0x00176d50` | verified | WptPauseTime, WptSpeed (float, current by default), Jump (int32; the load's default is 0, not the current value; non-zero is true); MADummyObj's |
| `MAWaypointGroup::MAWaypointGroup` | `0x00177230` | verified | TraverseType 1; colour bytes ff ff 00 ff; StayOnPath 0; no current waypoint; flag 0x8; forward |
| `MAWaypointGroup::create`, `~MAWaypointGroup` | `0x001774a0`, `0x00177290`, `0x00176fa0` | verified | 0xac bytes |
| `MAWaypointGroup::isValidParent` | `0x00176fd0` | verified | kind of MAMover, MAEvent or MACameraPan, then true |
| `MAWaypointGroup::typeName` | `0x00176fc0` | verified | "Waypoint Group" |
| `MAWaypointGroup::activate` | `0x001772b0` (named maybe_MAWaypointGroup::Activate) | verified | assembly read: MAEntity's; the first waypoint current, forward; true |
| `MAWaypointGroup::copyFrom` | `0x00177420` | deviation | without keepIdentity the colour bytes and StayOnPath; the traverse type always; MAEntity's. OpenMA: read only from an MAWaypointGroup |
| `MAWaypointGroup::classInfo` | `0x00176f90` | verified | 0x0034d804 |
| `MAWaypointGroup::saveProperties`, `loadProperties` | `0x001775d0`, `0x001777c0` | verified | TraverseType (int32), GroupColor (a Variant colour of the four bytes, 0x00087fd0/0x00088460), StayOnPath (int32, non-zero true) |
| `MAWaypointGroup::nextWaypoint` | `0x00177110` (unnamed) | verified | assembly read: the current waypoint taken (none: false); its next (forward) or previous waypoint sibling; at an end Loop restarts at the group's first; Reverse ends when going back and the current is the first, else turns back; PingPong turns around; others end. The route's end leaves no current waypoint |
| `MAWaypointGroup::startRoute` | `0x00177200` (unnamed) | verified | the first waypoint, forward; whether there is one |
| `MAWaypointGroup::collectPositions` | `0x00177550` (unnamed) | verified | each waypoint child's slot 24 appended; false without one |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG13` | `0x002356d0`, `0x00235710`, `0x002357d0`, `0x002357f0`, `0x00235810`, `0x00235830`, `0x00235850`, `0x00235870`, `0x00235890`, `0x00236350`, `0x00236370` StaticInit_Register_* | verified | the factories; the registrations are the registry's slots 175, 177, 183-189, 275, 276 |
| `dumpState` (port plan 4.5) | field dumps in offset order | open | deferred by the plan; members are in offset order with offset comments |

## Ported elsewhere

| MA | Where |
| --- | --- |
| `0x0011d1e0 RoadNode::ParseFlags`, `0x0011d590 RoadNode::ParseType` | `src/fmt/RoadFile.cpp` (the format; this unit made `fmt::readRoadsSection` public for ParseRoadsSection's game part) |
| `0x0011d5f0` (the Transform copy) | inline: C++ copies of `Transform` (MechController, MARoad, the Variant conversions) |
| `0x00120500` | MoeEntity::handleMessage (E15), inherited by MARoadGroup |
| `0x001206c0 GameRandom::~GameRandom` | `src/game/world/GameRandom.cpp` (G02) |
| `0x00124670`, `0x00124720`, `0x00126810`, `0x00126890` | the shared no-op OnRemove, MAEntity::update, MAEntity::loadProperties, MoeEntity::handleMessage (inherited) |

## Not ported

| MA | Reason |
| --- | --- |
| `0x001246e0` | the tail of MAFollow's editor DeclareAttributes (the MACorporal choice list and "Follow Radius") |
| `0x00120650` | an exception unwind block (referenced only from the handler tables at 0x0022b213 and 0x0022b233) that clears the game RNG's singleton pointer 0x00384980; the port has no exceptions |
| slots 16-18 of the eleven classes | the editor's DeclareAttributes, SetAttribute, GetAttribute |

## Calls into units not landed

The stubs of `G13Pending.h` (one per target, `MA_PENDING` with the target's
address):

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| `0x000d4cb0 MAEnvironment::GetPrecipEffectID` | G18 | `MARoad::rainy` | 0 (no rain) |
| g_rainEffect `0x00387d0c` (`0x000da690 MAEnvironment::LoadProperties`) | G18 | `MARoad::rainy` | false |
| MAAIBrain +0x174 (`0x0018a230 MAAIBrain::MAAIBrain`) | G11 | `MAAIGroup::activate` | not stored |

Calls into G02 (the World, its ResourceCache and scene), G04 (MAEntity,
MADummyObj, MACorporal), G07 (MAMover's brain slot), G28 (MATrigger's
target list, MATriggerMsg), G34's colour Variant helpers, E06 (the render
helper), E07 (SceneMgr, SceneNode), E15 (the library, the tree, the
traversals) and E17 (MoePathNode) are direct.

This unit replaced the stubs other units had for its functions: G02's
`Roads_Setup` (0x0011d7d0, now `linkRoads` in Game::InitLevel) and
`MARoad_11d1c0` (BlobShadow's road model), G04's `RoadDef_parseRoadsSection`
(MACorporal::LoadRoadNodes, whose node vector is now `std::vector<RoadNode>`;
the branch runs only in the tools build), and G22's `Variant_fromTransform`
and `Variant_asTransform` (MASubObjRespondRotate's TranslateRotation now
reads its angles).

## Name corrections

| MA | Was | Is |
| --- | --- | --- |
| `0x0011d280` | RoadNode::Transform | RoadRay::Transform (it places one 0x38-byte ray record: an attachment's or a node's at +0xc) |
| `0x00124620` | MAEntityShared_Activate_124620 | MABehavior::ActivateTarget (MAFollow, MADefend and MAAttack's Activate) |
| `0x00126660` | MAEntityShared_IsValidParent_126660 | MABehavior::IsValidParent |
| `0x0011ea60` | maybe_MARoad::PostLoad | MARoad::Validate (slot 2) |
| `0x00176750` | maybe_MAWaypoint::PostLoad | MAWaypoint::Validate (slot 2) |
| `0x0011ef10` | maybe_MARoad::Deactivate | MARoad::OnRemove (slot 10; also run by the destructor) |
| `0x0011fa50` | MARoad::Load (as a callee name) | the definition cache's insert (STLport hash map) |
| `0x00120650` | FUN_00120650 | an exception unwind block (GameRandom singleton) |
| ai.md 1.1 | 0x389224 MAWaypoint, 0x389218 MAWaypointGroup | 0x389218 MAWaypoint, 0x389224 MAWaypointGroup |

## Tests

`tests/game/ai/test_ai_entities.cpp`: the constructors' values, flags and
type names; the behaviours' and events' keys (load, save, current values as
defaults); CopyFrom and keepIdentity (MADefend copies regardless); the valid
parents of every class; the targeted behaviours dropping a target that is
not a corporal; an event registering with its trigger, flagged by an
MATriggerMsg, its trigger UID remapped; an AI group's initial event, a
fired event of equal priority taking over, one of lower priority consumed
and ignored, an event without a behaviour keeping the previous one, the
priorities compared signed (0xffffffff does not take over from 0); the
waypoint's two positions, its Jump default and CopyFrom; the waypoint
group's keys and colour bytes; the routes of every traverse type and the
collected positions. `test_roads.cpp`: the rotation Variants (Euler, as a
stream stores it, identity, another type); a road ray placed by a rotation
and a position against world.md's formula; road pieces joined within 0.1
and not at 0.1, and not when a difference just below 0.1f rounds to 0.1f
(on each axis); MARoad's constructor, Validate's message, its keys with and
without RoadOrientation, CopyFrom; activation without a definition and
with a missing one; a [Roads] section's nodes and a broken one; the road
classes' parents.

`tests/game/ai/test_retail_roads.cpp` (gated): every .road file of every
archive (306 loads; 270 road pieces, each with its model, the Rainy_ one in
Mission02 and Mission04; 265 with AI points; 72 attachment vectors of zero
length in the bridges' files stay zero) loads through GetCached as the
format reader reads it, a second piece getting the cached copy as its own;
Mission01's 111 pieces with their rays placed: all 2453 AI points lie on
Mission01_Traffic.map's nodes (distance 0) and 224 attachments are joined
symmetrically. `test_retail_ai.cpp` (gated): every AI and waypoint record
of the campaign (114 MAAIGroup,
140 MAEvent, 104 MAAttack, 22 MAPatrol, 2 MADefend, 2 MAFollow, 423
MAWaypointGroup, 2844 MAWaypoint) loads its values; every campaign level
loaded and activated with a dump of its waypoint groups by traverse type,
its waypoints, and its AI groups with their initial orders (each Normal
route visiting its waypoints in order, each active group's first waypoint
current, each AI group's first untriggered event active with its first
behaviour). The tests have no renderer, so no scene loads road models and
MARoad's activation fails there; the placement is checked by GetCached and
PlaceRays as CreateModel runs them.

`tests/game/world/test_retail_world.cpp` (G02's) now expects the road
groups and pieces among the entities PostLoadLevel moves to the
no-iteration list, compared as a set (their order follows the tree after
FlattenGroups).

## Summary

103 rows (covering 180 of the unit's 191 functions; 7 ported elsewhere, 2
format parts in fmt, 2 not ported): verified 88, fixed 0, deviation 13,
inferred 0, open 1, openma 1; not ported 2 (and the editor slots).
