# Parity record: E15 (the Moe runtime)

## Scope

Unit E15 of the port plan: the engine's entity runtime ("Moe"). The
entity base class and its tree, the entity library (UIDs, stream loading,
templates, clones, immediate and deferred destruction), the world object
MoeSystem with the callbacks of the Execute and activation passes, the
application base AppBase, the message queue, the grouping entities
(MoeEntitySet, MoeGroupSet), entity references, and the modifier bases that
the sub-object modifiers of the game derive from.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/moe/MoeInterfaces.h` | 63 | P | the property interface (vtable 0x2eda14) and the message receiver (0x2ed8d4) every entity carries at +0x20 and +0x24 |
| `src/engine/moe/MoeTreeNode.h/.cpp` | 86 / 121 | P | MoeTreeNode (vtable 0x2ed8e8): flags, tree and list links, Unlink, AttachTo, MoveChildrenToParent, Detach |
| `src/engine/moe/MoeEntity.h/.cpp` | 318 / 363 | P | MoeEntity (0x74 bytes, 21 slots), the traversals |
| `src/engine/moe/MoeEntityLibrary.h/.cpp` | 299 / 638 | M | MoeEntityLibrary (0x70 bytes, 8 slots + 4 at +0x4); the stream instantiation; OpenMA: the stand-ins for classes not ported yet, the freeing of entities outside the tree |
| `src/engine/moe/MoeEntitySet.h/.cpp` | 100 / 146 | P | MoeEntitySet (0x80 bytes), MoeGroupSet (0x74 bytes) |
| `src/engine/moe/MoeEntityReference.h/.cpp` | 65 / 80 | P | MoeEntityReference (0x7c bytes) |
| `src/engine/moe/MoeEntityModifier.h/.cpp` | 214 / 297 | P | MoeEntityModifier (0x94 bytes, 25 slots), MoeEntitySubModifier (0xc4 bytes, 29 slots), the respond helpers |
| `src/engine/moe/MoeMsg.h/.cpp` | 121 / 106 | P | MoeMsg (vtable 0x2eda08), MoeMsgQueue (the static 0x3685e0) |
| `src/engine/moe/MoeSystem.h/.cpp` | 126 / 187 | P | MoeSystem (vtable 0x2ed610, 9 slots), MoeProfiler |
| `src/engine/moe/AppBase.h/.cpp` | 36 / 39 | P | AppBase (vtable 0x2ed634, 5 slots) |
| `src/engine/moe/E15Pending.h/.cpp` | 14 / 12 | O | the stubs of E15's calls into code not ported yet |
| `src/engine/moe/RegisterE15.cpp`, `E15.regunit` | 28 / 1 | P | the six classes' factories and the message queue's static initialiser (slot 42) |
| `src/engine/core/GameTimer.h/.cpp` | 20 / 10 | O | the process's `Timer` (the globals 0x3643e0-0x364620 of `Timer::Tick`), whose `gameTimeMs` (0x364608) the runtime reads |
| `tests/engine/moe/*` | 1241 | O | unit tests; `test_retail_moe.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x11990-0x11997, 0x6b860-0x6c291,
0x6c460-0x6c63a, 0x6c6b0-0x6c76f, 0x6c790-0x6cc6b, 0x6cca0-0x6cf42,
0x6d030-0x6d051, 0x6d070-0x6d08e, 0x6d540-0x6d834, 0x6d900-0x6d99c,
0x6d9b0-0x6e1ba, 0x6e300-0x6f44f, 0x6f4e0-0x6fb63, 0x6fbf0-0x6fc4f,
0x6fce0-0x701d5, 0x70a00-0x70b2a, 0x70b40-0x70d5c, 0x70d80-0x71747,
0x71870-0x718e8, 0x121020-0x121027, 0x122570-0x122575, 0x12db10-0x12db15,
0x131af0-0x131af5, 0x213870-0x213918, 0x2139c0-0x213b5e, 0x213cb0-0x214186,
0x2142e0-0x214457, 0x214510-0x21476e, 0x2148a0-0x214f09, 0x214f70-0x2150ee,
0x215130-0x21541b, 0x234620-0x234698, 0x237d00-0x237d58; plus three
functions the plan's index classified as STL and gave no unit (0x6d360,
0x6d430, 0x6e430, below).

Classes: AppBase, Class_2ed8d4 (MoeMsgReceiver), Class_2eda14
(MoePropertyInterface), MoeEntity, MoeEntityLibrary (with Class_2ed648, its
interface at +0x4), MoeEntityModifier, MoeEntityReference, MoeEntitySet,
MoeEntitySubModifier, MoeGroupSet, MoeMsg, MoeSystem, MoeTreeNode.

How it was read: every function with REA (pseudocode for the structure,
assembly wherever the pseudocode hides ECX, a stack argument or the order of
stores: 0x6dbb0, 0x70c20, 0x6c170, 0x6c870, 0x6c950, 0x6bc90, 0x6c120,
0x6e300, 0x215270, 0x6ba80, 0x6ef00, 0x6d9b0, 0x6bae0, 0x716d0, 0x6d7d0,
0x6d6f0, 0x6c6f0, 0x6ca60, 0x6daf0, 0x215210; bytes for the short stubs
0x6d990, 0x6bd50, 0x6bd60, 0x21cca0, 0x1a9fa0, 0x6be30, 0x6bdc0, 0x6d6a0,
0x2139d0, 0x70eb0). The class infos and parents are the moe module's table.

x87: none of E15's functions is on the x87 review list; the unit has no
float arithmetic but the profiling sums of `ActivateEntityCB` (0x6d9b0:
`mgTimer::GetLapSeconds` + the double at 0x368658/0x368650/0x368648, FADD
m64 then FSTP m64, a double sum stored as a double, done in `double`).

Owner of the classes: game classes derive from them (MAEntity, MAModSubObject,
MAEntityLibrary, Game). The virtual slots are declared in slot order with
the meanings of vtables.md 5.1-5.3 and 7.10; the editor slots 16-18 are not
declared (not ported), slot 13 neither (a no-op in every class); slot 19 is
declared (two MA classes draw their helper in it).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MoeTreeNode::MoeTreeNode`, `~MoeTreeNode` | `0x00070ae0 MoeTreeNode::MoeTreeNode`, `0x00070b00` | verified | links, owner, flags 0; the destructor clears the links, not the flags or the owner |
| `MoeTreeNode::setExecuteEnabled` | `0x0006dc80 MoeEntity::SetExecuteEnabled` (MoeTreeNode slot 0, MoeEntity slot 0) | verified | flag 0x800 set or cleared |
| `MoeTreeNode::parent/setParent/sibling/setSibling/child/setChild` | `0x00071640`, `0x00071650`, `0x00071660`, `0x00071670`, `0x00071680`, `0x00071690` | verified | folded "+8/+0xc/+0x10" accessors, also used on messages (type, receiver) and libraries (root) |
| `MoeTreeNode::setOwner`, `setPrev`, `setNext`, `prev` | `0x00070b20 MoeTreeNode::SetOwner`, `0x00070b50 SetPrev`, `0x00070b40 SetNext`, `0x00070b30` (E04, an ICF getter read inline) | verified | the owner is the entity itself |
| `MoeTreeNode::unlink` | `0x00070b60 MoeTreeNode::Unlink` | verified | first child: the parent's child becomes the sibling; else the sibling before it skips it; a list that lacks the node is left alone. OpenMA: a parent without children (dereferenced by the original) is passed over |
| `MoeTreeNode::attachTo` | `0x00070bc0 MoeTreeNode::AttachTo` | verified | prepends (sibling = old first child) or appends; an appended node's sibling is not cleared, as in the original |
| `MoeTreeNode::moveChildrenToParent` | `0x00070c20` | verified | each child unlinked and appended to the parent's children (an inlined AttachTo(parent, true)) |
| `MoeTreeNode::detach` | `0x00070c90` | verified | with a parent: MoveChildrenToParent, Unlink |
| `traversePreOrder` | `0x0006d560 MoeTreeNode::TraversePreOrder`, `0x0006d920 TraversePreOrderThis` | verified | callback first (false aborts), filter (false skips the children), next sibling read before the visit; a null filter pointer is no filter |
| `traversePostOrder` | `0x0006d5d0 MoeTreeNode::TraversePostOrder`, `0x0006d900 TraversePostOrderThis` | verified | filter, children (a false aborts), callback |
| `MoeInterfaces.h` constructors | `0x00071730`, `0x00071740` (Class_2eda14), `0x0006ef90`, `0x0006efa0` (Class_2ed8d4) | verified | the sub-objects' vtables; no state |
| `MoePropertyInterface::saveProperties`, `loadProperties` | `0x00071750` (Class_2eda14 slots 0 and 1, MoeEntity's +0x20 slots) | verified | true |
| `MoeEntity::MoeEntity` | `0x0006dbb0 MoeEntity::MoeEntity` | verified | assembly read: UID, template, time 0; +0x34 and +0x35 1; +0x36 0; +0x38 0; +0x48..+0x54 0; +0x58 1; +0x5c..+0x70 0; owner = this; flags (flags & ~8) \| 0x1a0 |
| `MoeEntity::create` | `0x0006dfc0 MoeEntity::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" pool (0x0001dd10, 0x0001e220, E01): memory only. Likewise for every Create below |
| `MoeEntity::~MoeEntity` | `0x0006dcd0 MoeEntity::~MoeEntity`, `0x0006e070 MoeEntity::ScalarDeletingDtor` | verified | the memberships cleared, an owned stream reader (+0x6c/+0x70; no writer found) freed |
| `MoeEntity::validate` | `0x0006e300 MoeEntity::ResolveTemplate` (slot 2) | verified | assembly read: the error string is the second argument; the first is unused by every implementation seen (typed `void*`); the template is looked up in the template library's UID map; class names compared with `_stricmp`. OpenMA: a stand-in compares by the name of the class it stands in for (as a MoeEntity every stand-in would match every other); with that, no Mission01 template has another class than its entity |
| `MoeEntity::isValidParent` | `0x00071750` (slot 3) | verified | true |
| `MoeEntity::typeName` | `0x0006d690 MoeEntity::GetClassName` (slot 4) | verified | the class info's name |
| `MoeEntity::setCollidable`, `isCollidable`, `setVisible` | `0x0006d820`, `0x0006d830`, `0x0006dcb0` (slots 5, 6, 15) | verified | |
| `MoeEntity::update`, `execute`, `onRemove`, `preActivate`, `drawHelper` | `0x00011b30`, `0x000117e0`, `0x00011690` (slots 7, 8, 10, 11, 19; ICF bodies) | verified | no-ops and true |
| `MoeEntity::activate` | `0x0006daf0 MoeEntity::ResolveSetMembers` (slot 9) | verified | assembly read: through the own library's UID map; unresolved UIDs erased; each set adds this entity (MoeEntitySet::AddMember); true. OpenMA: a UID naming an entity that is not a set is logged and skipped (the original would write into that object as if it were a set; the retail streams never do it, checked on Mission01) |
| `MoeEntity::replaceSetMember` | `0x0006dac0 MoeEntity::ReplaceSetMember` (slot 12) | verified | the first match only |
| `MoeEntity::copyFrom` | `0x0006e430 MoeEntity::CopyFrom` (slot 14) | verified | not in any unit of the plan (classified STL); ported with its class. Without keepIdentity: template id, draw helper, creation time, memberships, description; always collidable and visible |
| `MoeEntity::classInfo` | `0x0006d430 MoeEntity::GetClassInfo` (slot 20) | verified | not in any unit (classified STL); the moe table's MoeEntity |
| `MoeEntity::handleMessage` | `0x0006d990` (+0x24 slot 0) | verified | reads the type (0x71640) and drops it |
| `MoeEntity::isExecuteEnabled` | `0x0006dcc0 MoeEntity::IsExecuteEnabled_adj` (+0x24 slot 1) | verified | flag 0x800 |
| `MoeEntity::setUid`, `setTemplateId`, `templateId`, `description` | `0x0006d550 MoeEntity::SetUID`, `0x0006d540`, `0x0006d530` and `0x0006d9a0` (E04, ICF getters read inline) | verified | |
| `MoeEntity::setDescription` | `0x0006e410` | verified | |
| `MoeEntity::isKindOf`, `isExactly` | `0x0006d630 MoeEntity::IsKindOf`, `0x0006d670 MoeEntity::IsExactly` | verified | the class info chain through the parents' ids (the original resolves the parent pointers lazily with FindById) |
| `MoeEntity::setPendingDelete` | `0x0006d6a0 MoeEntity::SetPendingDelete` | verified | bytes read: flag 0x200; the own library's QueueDelete/UnqueueDelete; nothing when the state does not change |
| `MoeEntity::findChildOfClass`, `findNextSiblingOfClass` | `0x0006d6f0`, `0x0006d760` | verified | assembly read: an inlined IsKindOf, then IsKindOf on the child, which is redundant; 0x6d760 starts at the next sibling (renamed from FindNextChildOfClass) |
| `MoeEntity::findPrevSiblingOfClass` | `0x0006d7d0` | verified | assembly read: the last earlier sibling of the class; null without a parent or for the first child |
| `MoeEntity::findChildExactly`, `findChildByClassName` | `0x0006bd70`, `0x0006bdf0` | verified | exact id; `_stricmp` of the class name |
| `MoeEntity::countDescendants`, `countTree` | `0x0006d940`, `0x0006bbe0 MoeEntity::CountTree` | verified | post-order with the counting callback 0x001aa040 (G41; a lambda here) |
| `MoeEntity::loadBaseProperties` | `0x0006e570 MoeEntity::LoadBaseProperties` | verified | key by key, defaults as the original builds them (current field, or 0, or 1 for VisibleEntity); the Description through 0x0006e490 (Variant to string; moe's `asString`); links through the file-UID map |
| `MoeEntity::addSetMembership`, `removeSetMembership` | `0x0006e090`, `0x0006db50` | verified | |
| `moeClassInfo` | | openma | the moe table's class info by name, for the GetClassInfo slots |
| `MoeEntityLibrary::MoeEntityLibrary` | `0x0006cd70 MoeEntityLibrary::MoeEntityLibrary` | verified | counters 0x100, no template library, +0x1c 0; becomes the last constructed (0x368624). The maps' 100 buckets (0x0006cb50) are std::unordered_map's own: nothing iterates them |
| `MoeEntityLibrary::~MoeEntityLibrary` | `0x0006ce40 MoeEntityLibrary::~MoeEntityLibrary`, `0x0006d070 ScalarDeletingDtor` | deviation | the root's tree destroyed post-order as in the original; OpenMA also frees the entities still in the list outside the tree (the original leaks them) |
| `MoeEntityLibrary::logMessage` | `0x0006d360` (slot 0) | verified | not in any unit (classified STL). Appends to the list 0x368634, which nothing sets in retail; false |
| `MoeEntityLibrary::slot1`, `slot2`, `slot4`, `secondary0..3` | `0x0006bd50`, `0x0006bd60`, `0x00011b30`; `0x0021cca0` (E06, ICF), `0x001a9fa0` (G41, ICF), `0x0006bd60` | verified | false / no-op; meaning not known (no caller found) |
| `MoeEntityLibrary::onEntityRemoved` | `0x0006c170 MoeEntityLibrary::OnEntityRemoved` (slot 5) | verified | assembly read: does something only in the editor's mode (0x368630, no writer among its 50 references) |
| `MoeEntityLibrary::onEntityLoaded`, `remapClassId` | `0x00011b40` (slot 6), `0x00011990` (slot 7) | verified | no-op; the id itself |
| `MoeEntityLibrary::createEntity` (and `spawn`, `appendToList`) | `0x0006c790 MoeEntityLibrary::CreateEntity` | deviation | remap, class map (0x0006c640 FindOrInsert on 0x36863c; MoeEntity's info and *unknown for a missing id), owner, creation time 0x364608, appended. OpenMA: a registered class not ported yet is made as a MoeEntity standing in for it (`standInFor`; *unknown false). Goes away as the units land |
| `MoeEntityLibrary::instantiateByUid` | `0x0006c870 MoeEntityLibrary::InstantiateByUID` | verified | assembly read: template from the template library's UID map; template id, new UID (own UID map), ApplyTemplate, optional activation. OpenMA: a stand-in template instantiates as the same stand-in |
| `MoeEntityLibrary::cloneEntity` | `0x0006c950 MoeEntityLibrary::CloneEntity` | verified | assembly read: the target library allocates the UID but THIS library's UID map gets the entry, as in the original |
| `MoeEntityLibrary::cloneTree`, `cloneTreeRec` | `0x0006cd10 MoeEntityLibrary::CloneTree`, `0x0006ca00 CloneTreeRec` | verified | the first clone made (static 0x36861c) is returned; descendants appended |
| `MoeEntityLibrary::allocateUid` | `0x0006c030 MoeEntityLibrary::AllocateUID` | verified | both modes (list walk skipping flag 0x8000, UID map); the editor's rescan from the highest UID kept |
| `MoeEntityLibrary::allocateKey`, `registerByKey`, `findByKey`, `eraseKey` | `0x0006bfd0`, `0x0006c6b0 RegisterByKey38`, `0x0006bed0 FindInMap54`, `0x0006c540` | verified | the key map +0x50 and the counter +0x18 |
| `MoeEntityLibrary::findByUid`, `findInUidMap`, `findByFileUid`, `findTemplate` | `0x0006bf50 FindByUID`, `0x0006bf10 FindInUIDMap`, `0x0006bf90 FindByFileUID`, `0x0006c280` | verified | |
| `MoeEntityLibrary::registerUid`, `eraseUid` | `0x0006c750 MoeEntityLibrary::RegisterUID` (named RegisterFileUID before; it fills the UID map), `0x0006c5a0` | verified | erasure by key, whatever entity the entry names |
| `MoeEntityLibrary::findFirstOfClass` | `0x0006bdc0 FindFirstOfClass`, callback `0x0006bd20` | verified | bytes read: (root, id); post-order, exact class, first stops the walk |
| `MoeEntityLibrary::countOfClassName` | `0x0006cca0 MoeEntityLibrary::CountOfClassName` (named FindFirstOfClassName before), callback `0x0006bc60` | verified | it counts; renamed |
| `MoeEntityLibrary::applyTemplate` | `0x0006c120 MoeEntityLibrary::ApplyTemplate` | verified | assembly read: CopyFrom(template, true) |
| `MoeEntityLibrary::load` | `0x0006bbf0 MoeEntityLibrary::Load`, `0x00070a00 LoadFile`, `0x00070ad0 LoadFile_thunk` | deviation | StreamIO flags 9 / 0x89; the file read whole, then `moe::readEntityStream` (framing of 0x00070270, F:moe) and `instantiate`. On a malformed stream nothing is created (the original creates, then destroys the entities flagged 0x2), as in the moe module. The "header only" flag 0x36876c is honoured and cleared after the first entity, and on an error. The file manager is a parameter (the original's singleton) |
| `MoeEntityLibrary::instantiate` | `0x00070270 MoeEntityStream::Read` (F:moe), the instantiation half | verified | file-UID map emptied, records created with flag 0x2, UIDs (bag UID int32 0; reallocated below 0x100 or on a list collision; later duplicate owns the file UID), LoadBaseProperties(true), root, LoadProperties + OnEntityLoaded, flag 0x2 cleared, map emptied. `moe::EntityLibrary::instantiate` ports the same steps for the moe module's stand-in entities |
| `MoeEntityLibrary::preActivateTree` | `0x0006be30`, callback `0x0006bdb0` | fixed | bytes read: pre-order, PreActivate (slot 11) stops the walk when false. Fixed with unit G29: the walk's answer is returned (0x6be30 tail-calls the traversal, so EAX is its answer; MAActionMoeEFX::PreActivate reads it); the port returned nothing |
| `MoeEntityLibrary::queueDelete`, `unqueueDelete` | `0x0006c600 QueueDelete`, `0x0006be50 UnqueueDelete` | verified | |
| `MoeEntityLibrary::flushPendingDeletes` | `0x0006ca60 FlushPendingDeletes` | verified | assembly read: the count re-read each step (UIDs queued meanwhile are flushed); descendants post-order then the entity, each through its own library; the list emptied |
| `MoeEntityLibrary::destroyEntityCB`, `destroyEntity`, `destroyEntityTree` | `0x0006c6f0 DestroyEntityCB`, `0x0006c820`, `0x0006c840 DestroyEntityTree` | verified | assembly read: OnEntityRemoved, OnRemove, flag 0x4 cleared, Detach, key and UID entries, list, delete |
| `MoeEntityLibrary::clear` | `0x0006cc30 MoeEntityLibrary::Clear` | verified | the UID counter reset only when there is a root |
| `MoeEntityLibrary::unlinkFromList` | `0x0006bc90` | verified | assembly read |
| `MoeEntityLibrary::activateEntityCB` | `0x0006d9b0 MoeEntityLibrary::ActivateEntityCB` | verified | assembly read: ApplyTemplate (own library), Activate, SetExecuteEnabled(true) only on success; the profiling stopwatch 0x368670 (a core `Stopwatch` on B01's counter, `statics::stopwatchTicks`) and sums kept |
| `MoeEntityLibrary::lastConstructed`, `editorMode`, `loadFirstEntityOnly`, `setProfileActivation`, counters | the globals 0x368624, 0x368630, 0x36876c, 0x36876d, 0x368640, 0x368644 | openma | accessors; the setters of 0x368630 and 0x36876d exist for tests (nothing in retail sets them) |
| `MoeEntitySet::MoeEntitySet`, `create`, `~MoeEntitySet` | `0x00070fb0`, `0x00071050 MoeEntitySet::Create`, `0x00070ff0`, `0x00071140` | verified | flags (flags & ~0x80) \| 0x20 |
| `MoeEntitySet::isValidParent` | `0x00070eb0` (slot 3) | verified | bytes read: a MoeGroupSet (id global 0x36877c) |
| `MoeEntitySet::typeName` | `0x00070ed0` | verified | "Entity Set" |
| `MoeEntitySet::replaceSetMember` | `0x00070ee0` | verified | |
| `MoeEntitySet::copyFrom` | `0x00070f70` | deviation | the members are copied only from a set (the original copies src's +0x74 vector whatever src is) |
| `MoeEntitySet::classInfo`, `MoeGroupSet::classInfo` | `0x00070e80`, `0x00070cb0` | verified | |
| `MoeEntitySet::saveProperties`, `loadProperties` | `0x000711d0`, `0x000713e0` | verified | MoeEntitySetCount (int32) and MoeEntitySetMember%d (uint32); zero UIDs skipped on load |
| `MoeEntitySet::addMember`, `removeMember` | `0x00071160 MoeEntitySet::AddMember` (named MoeEntity::AddSetMembership before), `0x00070f20` | verified | |
| `MoeGroupSet::MoeGroupSet`, `create`, `~MoeGroupSet` | `0x00070cc0`, `0x00070d80 MoeGroupSet::Create`, `0x00070cf0`, `0x00070e60` | verified | flags (flags & ~0xa0) \| 8 |
| `MoeGroupSet::isValidParent` | `0x00070d40` | verified | the parent has no parent |
| (no override: the base's bodies) | `0x00070e90` (slot 2 of sets, modifiers: MoeEntity::Validate), `0x00070d10` (slot 9: ResolveSetMembers), `0x00070d20` (slot 10), `0x00070d30`, `0x0012db10`, `0x00131af0` (true: slot 3, the sets' +0x20 slots), `0x00214170` (MoeEntitySubModifier slot 9: MoeEntityModifier::Reset) | verified | separate copies of the bases' bodies; the port inherits them |
| `MoeEntityReference::MoeEntityReference`, `create`, `~MoeEntityReference` | `0x00214eb0`, `0x00214fe0 Create`, `0x00214ef0`, `0x002150d0` | verified | flags (flags & ~0x80) \| 0x100 |
| `MoeEntityReference::validate` | `0x00215210 MoeEntityReference::ResolveTemplate` | verified | assembly read: the own library's UID map |
| `MoeEntityReference::typeName`, `classInfo` | `0x00214f70`, `0x00214ea0` | verified | "Entity Reference" |
| `MoeEntityReference::replaceSetMember` | `0x00214fc0` | verified | |
| `MoeEntityReference::copyFrom` | `0x00214f80` | deviation | the UID is copied only from a reference (see MoeEntitySet::copyFrom) |
| `MoeEntityReference::saveProperties`, `loadProperties` | `0x00215130`, `0x00215340` | verified | ReferenceUID (uint32) |
| `MoeEntityReference::setReferenced` | `0x00215270 MoeEntityReference::SetReferenced` | verified | assembly read: description = referenced description + "(ref)" (0x320494) |
| `MoeEntityModifier::MoeEntityModifier`, `create`, `~MoeEntityModifier` | `0x00213880`, `0x00213a90 Create`, `0x002138e0`, `0x00213b40` | verified | reschedule pending; flags (flags & ~0x80) \| 0x100 |
| `MoeEntityModifier::activate` | `0x00213900 MoeEntityModifier::Reset` (slot 9) | verified | |
| `MoeEntityModifier::replaceSetMember` | `0x00213a60 MoeEntityModifier::ReplaceSetMember` | verified | the target follows the replacement |
| `MoeEntityModifier::copyFrom` | `0x00213a10 MoeEntityModifier::CopyFrom` | deviation | the times are copied only from a modifier (see MoeEntitySet::copyFrom) |
| `MoeEntityModifier::classInfo`, `targetLabel`, `helpText`, `shouldRun` | `0x00213870`, `0x002139c0`, `0x00069c50` (E14, a shared body), `0x00011690` (slots 20-22, 24) | verified | |
| `MoeEntityModifier::isActiveNow` (`computeActiveNow`) | `0x00213cb0 MoeEntityModifier::IsActiveNow` | verified | lazy schedule from the game time, unsigned compares, both ends inclusive |
| `MoeEntityModifier::saveProperties`, `loadProperties` | `0x00213d20`, `0x00213f30` | verified | StartTime, Duration, TimingFlags (uint32) |
| `MoeEntityModifier::target`, `setTarget` | `0x002139d0 GetTarget`, `0x002139f0 SetTarget` | verified | bytes read: the own library's UID map |
| `MoeEntitySubModifier::MoeEntitySubModifier`, `create`, `~MoeEntitySubModifier` | `0x00214590`, `0x002146a0 Create`, `0x00214630`, `0x00214750` | verified | the name hash +0xa4 is not initialised by the original (0 here) |
| `MoeEntitySubModifier::typeName` | `0x00214180 GetDisplayName` | verified | "Sub-object Modifier" |
| `MoeEntitySubModifier::update` | `0x002142e0 MoeEntitySubModifier::Tick`, its copy `0x00122570` | verified | ShouldRun then slot 23 (answer dropped), then the base's no-op (0x00127c00) |
| `MoeEntitySubModifier::copyFrom` | `0x002148a0` | deviation | only from a sub-modifier (see above) |
| `MoeEntitySubModifier::classInfo`, `isActiveNow` | `0x00214160`, `0x00214310 MoeEntitySubModifier::Update` | verified | slot 23 is IsActiveNow's body again |
| `MoeEntitySubModifier::activateRespond`, `deactivateRespond`, `isDone`, `nameHash`, `isActivated` | `0x00214430 Activate`, `0x00214440 Deactivate`, `0x00011690`, `0x00121020 GetNameHash`, `0x00214450 IsActivated` | verified | slots 25-28 |
| `MoeEntitySubModifier::saveProperties`, `loadProperties` | `0x00214930`, `0x00214bb0` | verified | SubObjectName, Min/MaxDamagePercent, RespondState; the hash `Crc32::HashStrNoCase(name, 0xffffffff)` before the base's LoadProperties |
| `MoeEntitySubModifier::countRespond`, `activateRespondTree`, `countRespondDone` | `0x00214510`, `0x00214540`, `0x00214560`; callbacks `0x002143b0`, `0x00214320`, `0x00214360`; filter `0x002143f0` | verified | statics 0x525468 (root) and 0x52546c (count) |
| `MoeMsg::MoeMsg`, `~MoeMsg` | `0x000716d0 MoeMsg::MoeMsg`, `0x00071700`, `0x00071710` | verified | assembly read: (sender +0xc, receiver +0x10) in that order; the MA classes pass (receiver, sender) swapped (gameobj.md 7 has the receiver as the first argument of the MA classes' constructors, which is right for them) |
| `MoeMsg::isValid`, `isEngineType` | `0x000716c0 MoeMsg::IsValid`, `0x000716a0 MoeMsg::IsEngineType` | verified | magic 0x44ab0817; type 1..100 |
| `MoeMsgQueue::MoeMsgQueue`, `~MoeMsgQueue` | `0x0006f360`, `0x0006f3d0`, `0x0006efb0` | verified | the marker 0x7f800001 / 0x807fffff |
| `MoeMsgQueue::get`, `constructGlobal` | `0x0006b900 MoeMsgQueue::Get`, `0x00234620 StaticInit_Object_3685e0` (slot 42) | verified | constructed again on a relaunch |
| `MoeMsgQueue::post`, `popFront`, `clear` | `0x0006f230 Post`, `0x0006f1d0 PopFront`, `0x0006f270 Clear` | verified | std::deque for the STLport deque |
| `MoeMsgQueue::dispatchOne`, `dispatchAll` | `0x0006f2f0 DispatchOne`, `0x0006f420 DispatchAll` | verified | type read first; valid messages to receivers answering IsExecuteEnabled; the hook +0x30 for engine types; deleted; type 1 reported |
| `MoeProfiler::get`, `create`, `destroy`, `markPass`, `begin`, `end` | `0x0006ef70`, `0x0006eec0`, `0x0006eea0`, `0x0006ef00 MoeProfiler::MarkPass`, `0x00011b30` | verified | assembly read: the label "Moe.ExePass-%d" goes nowhere; FrameHashTable::Get (E01's) around it |
| `MoeSystem::MoeSystem`, `~MoeSystem` | `0x0006b860`, `0x0006b880`, `0x0006ba60` | verified | |
| `MoeSystem::handleMessage`, `isExecuteEnabled`, `init` | `0x00011b30`, `0x00011690` (slots 0, 1, 3) | verified | |
| `MoeSystem::shutdown`, `createLibrary`, `library` | `0x0006b8e0 Shutdown`, `0x0006b9f0 Init`, `0x0006b910 GetLibrary` | verified | |
| `MoeSystem::execute` | `0x0006ba80 MoeSystem::Execute` | verified | assembly read: (dtMs as the pass's context, unused, filter); pass, DispatchAll, FlushPendingDeletes. OpenMA: no root, no pass (the original would dereference null) |
| `MoeSystem::reset` | `0x0006b9b0` (named MoeSystem::Reset) | verified | the FrameHashTable's destruction (`0x00021e20`, E01's `FrameHashTable::destroy`) |
| `MoeSystem::loadRoot` | `0x0006b970 MoeSystem::LoadRoot` | verified | +0x1c off for the load, on after |
| `MoeSystem::executeEntityCB`, `executeEnabledFilter`, `initEntityCB` | `0x0006b920`, `0x0006b9e0`, `0x0006bae0` | verified | assembly read (0x6bae0): template, pre-hook, phase 1 PreActivate && Activate, SetExecuteEnabled(result), post-hook; depth 0x368614 |
| `MoeSystem::setFileManager` | | openma | the file manager LoadRoot uses (the original's singleton) |
| `AppBase::AppBase`, `~AppBase`, `init`, `shutdown`, `instance` | `0x0006bb90 AppBase::AppBase`, `0x0006bba0`, `0x0006bbc0`, `0x00011690`, `0x0006bbb0 AppBase::Shutdown` | verified | FileManager::Destroy through a stub (no singleton in vfs). OpenMA: the pointer 0x368618 is cleared when its object goes |
| `engine::registerE15` | `0x00234640`, `0x00234660`, `0x00234680`, `0x00237d00`, `0x00237d20`, `0x00237d40` (StaticInit_Register_*) | verified | the registrations are the registry's (B01); E15 attaches the six factories and slot 42's initialiser |
| `engine::gameTimer` | the globals 0x3643e0-0x364620 | openma | one `Timer` for the process (statically initialised data in the original) |

## Not ported, and where E15's list names other code

| MA | What | Why |
| --- | --- | --- |
| `0x0006e100 MoeEntity::AddEntityChoices`, `0x0006deb0`, `0x0006ddb0` | the editor's entity choice lists | editor only: all 29 callers are DeclareAttributes (NP:editor) |
| `0x0006bea0`, `0x0006c460`, `0x0006d030`, `0x0006efc0`, `0x0006f040`, `0x0006f0c0`, `0x0006f1a2` | STLport vector clear and push_back, string range destruction, the queue's deque allocation | replaced by std::vector / std::deque |
| `0x0006f4e0`, `0x0006f550`, `0x0006f5c0`, `0x0006f7a0`, `0x0006f820`, `0x0006f9c0`, `0x0006fa60`, `0x0006fbf0`, `0x0006fce0`, `0x0006fd30`, `0x0006fde0`, `0x0006fe90`, `0x0006ff40`, `0x000700a0`, `0x00070130`, `0x00071870`, `0x000718c0` | the stream reader object (construct with the "Moe\Chunker" heap and 3000 records, destroy) and its record vector and property bags (copy, clear, insert, reserve) | replaced by `moe::readEntityStream`'s `std::vector<EntityRecord>` and `moe::PropertyBag` (F:moe) |
| `0x0006fa3f`, `0x0006fb30`, `0x0006ff1f`, `0x0007006b` | exception unwinding fragments of the above | the port has no exceptions |
| `0x00070070` | not code (a Ghidra function inside an instruction) | |
| `0x0006ef69` | the alignment after MarkPass (nops) | |
| `0x00073fe0`, `0x00074487`, `0x000756e5` | bodies inside the Granny runtime 0x71990-0x7ab6f | the model module (listed under E15 by proximity) |
| `0x0016dee0`, `0x00124670` | MoeEntitySubModifier's slots 2 and 10 (owned by G29 and G13: an ICF forward to Validate and a no-op) | MoeEntity's bodies |

## Calls into other units

| MA | Owner | Called by |
| --- | --- | --- |
| `0x00021f40 FrameHashTable::Get` | E01 (`engine/core/FrameHashTable.h`), called directly | MoeProfiler::markPass, MoeSystem::initEntityCB (result unused) |
| `0x00021e20` (unnamed; OpenMA: FrameHashTable::Destroy) | E01 (`FrameHashTable::destroy`; the plan lists it under vfs), called directly | MoeSystem::reset |
| `0x00026840 FileManager::Destroy` | vfs foundation (no singleton); a stub in E15Pending.cpp | AppBase::shutdown |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the game classes of the retail streams | entities of classes not ported yet load as MoeEntity stand-ins | the game units (G02 onwards) |
| `0x00026840 FileManager::Destroy` | the file manager singleton | an engine-level owner of the file manager (G01's App) |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter`, which core does not have yet |

## Tests

`tests/engine/moe/`: the tree's edits and both traversals (prune, abort, a
node unlinked during its own visit); the library's creation, stand-ins, UID
allocation in both modes and the editor's, the stream load order (UID
reallocation below 0x100 and on collision, links, LoadProperties after every
base property, the hook, flag 0x2), templates, clones, the deferred delete
of a subtree (children first, the map and list updated, unqueue, a UID
destroyed before the flush), Clear; activation resolving set memberships;
the message queue (FIFO, re-posts delivered in the same DispatchAll after
the queue, inactive receivers, invalid messages, type 1, the hook) and
MoeSystem::Execute; the classes' defaults and property round trips, the
modifiers' schedule, the respond helpers, references, the sets' parents.
`MoeRetail` loads GlobalEntities.wdf, LocalEntities.wdf and Mission01.wdf
through the file manager and checks each against its own records: class (or
stand-in), description, stream UID, the reallocated UIDs, every link and the
root; that Validate fails exactly for the 18 Mission01 entities whose
template GlobalEntities.wdf lacks (computed from the streams); that the
activation pass activates all 1182 entities and the sets list their
members; and the header-only read.

## Summary

116 rows: verified 103, fixed 1, deviation 8, inferred 0, open 0, openma 4
(many rows cover several functions); not ported 8 rows (editor, STL and EH
fragments, nofunc bodies elsewhere, two ICF slots of other units); missing 3.
