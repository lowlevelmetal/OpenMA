// The World's level-load helpers (local/re/maps/gameobj.md 3, 4.4, 4.5): the
// global libraries, the templates' scene nodes and weapon loadouts, the
// runtime spawner, the sub-object binding and the reshaping of the level
// tree after the player spawn (redundant entities, group flattening, the
// no-iteration list).
#include "core/Log.h"
#include "engine/core/DBNode.h"
#include "engine/core/ObjectDB.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundMgr.h"
#include "game/audio/ChatterBox.h"
#include "game/mech/MAMover.h"
#include "game/subobj/MAModSubObject.h"
#include "game/subobj/MAModSubObjectEffect.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/weapons/MAWpnGrpRef.h"
#include "game/world/EntityAccess.h"
#include "game/world/G02Pending.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"
#include "game/world/environment/MAEnvironment.h"

#include <cstdio>

namespace ma::game {

namespace pending = g02_pending;
using engine::MoeEntity;
using engine::MoeEntityLibrary;

namespace world_detail {
void setNoIterationDescend(bool on); // World.cpp (0x384975)
} // namespace world_detail

namespace {

int g_spawnDepth = 0;             // 0x3849b8
bool g_modifiersActivated = true; // 0x384974

} // namespace

int world_globals::spawnDepth() {
    return g_spawnDepth;
}

// MA 0x000c8100 World::LoadGlobalLibraries
bool World::loadGlobalLibraries() {
    m_globalLibrary = std::make_unique<MoeEntityLibrary>();
    m_globalLibrary->setRoot(m_globalLibrary->load(m_files, "\\Templates\\GlobalEntities.wdf", false));
    m_globalLibrary->setUidMapLookups(true);

    m_windowTable = std::make_unique<MoeEntityLibrary>();
    if (MoeEntity* root = m_windowTable->load(m_files, "\\Templates\\WindowTable.sdf", false)) {
        m_windowTable->setRoot(root);
        m_windowTable->setUidMapLookups(true);
    }

    // The sound events: \Sound\SFX.cbx becomes the root of the ChatterBox's
    // database and the music databases are appended under it.
    // MA 0x000d2220 ChatterBox::Get
    if (ChatterBox* chatter = ChatterBox::get()) {
        engine::DBNodeDB* db = &chatter->database(); // +0x24
        db->destroyTree(false);
        if (auto* sfx = static_cast<engine::DBNode*>(db->loadFile(m_files, "\\Sound\\SFX.cbx"))) {
            db->setRoot(sfx);
            for (const char* path : {"\\Sound\\Music.cbx", "\\Sound\\MusicB.cbx", "\\Sound\\MusicC.cbx"}) {
                if (auto* music = static_cast<engine::DBNode*>(db->loadFile(m_files, path)))
                    music->attachTo(db->root(), true);
            }
            const int language = gameLanguageCode();
            ChatterBox::get()->localizeWavPaths(language); // MA 0x000d2310
            ChatterBox::get()->buildEventMap();            // MA 0x000d2140
        }
    }

    if (m_sound != nullptr) {
        m_sound->loadWaveBank("D:\\Audio\\SFX.d1Bank"); // MA 0x0002f920
        char path[260];
        std::snprintf(path, sizeof path, "D:\\Audio\\SFX_%s.d1Bank", settings::languageName(gameLanguage()));
        m_sound->loadWaveBank(path);
        m_sound->loadWaveBank("D:\\Audio\\Music.d1Bank");
        m_sound->loadWaveBank("D:\\Audio\\MusicB.d1Bank");
        m_sound->loadWaveBank("D:\\Audio\\MusicC.d1Bank");
    }
    return true;
}

// MA 0x000c7890 World::LoadMTBCB
bool World::loadMTBCB(MoeEntity& entity) {
    if (!entity.isKindOf(class_ids::MACorporal()))
        return true;
    if (entity.parent() != nullptr && entity.parent()->isExactly(class_ids::MASpawner()))
        return true;
    entity_access::loadMtb(&entity);
    return true;
}

// MA 0x000c7f60 World::LoadAllMTBs
void World::loadAllMTBs(MoeEntityLibrary* library) {
    if (MoeEntity* root = library->root())
        engine::traversePostOrder(*root, &World::loadMTBCB);
}

// MA 0x000c7f80 World::LoadMTBsInTree
void World::loadMTBsInTree(MoeEntity& root) {
    engine::traversePostOrder(root, &World::loadMTBCB);
}

// MA 0x000cb070 World::AttachWeaponLoadoutCB. Every instantiation goes
// through the entity's own library (+0x68). The class tests of the template
// children (MAWpnGrpRef, MAWpnGrp, MABarrel) are made and ignored, as are the
// template-id reads of the failure paths (assertions in the original's
// build). OpenMA: a child that is no MAWpnGrpRef names no group, and a group
// that is no MAWpnGrp takes nothing from the reference and has no barrel
// (the original reads the fields whatever the classes are).
bool World::attachWeaponLoadoutCB(MoeEntity& entity, MoeEntityLibrary* /*context*/) {
    if (!entity.isKindOf(class_ids::MACorporal()))
        return true;
    const std::uint32_t loadoutTemplate = entity_access::weaponLoadoutUid(&entity);
    if (loadoutTemplate == 0)
        return true;
    for (MoeEntity* c = entity.child(); c != nullptr; c = c->sibling()) {
        if (c->isExactly(class_ids::MAWeaponLoadout()))
            return true;
    }
    MoeEntityLibrary* library = entity.library();
    MoeEntity* tpl = library->findTemplate(loadoutTemplate);
    if (tpl == nullptr || !tpl->isKindOf(class_ids::MAWeaponLoadout()))
        return true;
    MoeEntity* loadout = library->instantiateByUid(loadoutTemplate, false);
    if (loadout == nullptr)
        return true; // OpenMA: the original would fault (the template exists, so it never happens)
    for (MoeEntity* ref = tpl->child(); ref != nullptr; ref = ref->sibling()) {
        const MAWpnGrpRef* r = asWpnGrpRef(ref);
        MoeEntity* group = library->instantiateByUid(r != nullptr ? r->groupTemplate() : 0, false); // +0x74
        if (group == nullptr)
            continue;
        MAWpnGrp* g = asWpnGrp(group);
        if (g != nullptr) {
            g->setFireClass(r->fireClass());       // +0xa8 = ref +0x7c
            g->setUpgradeLevel(r->upgradeLevel()); // +0xb0 = ref +0x80
            g->setWeaponBay(r->weaponBay());       // +0xac = ref +0x78
        }
        group->attachTo(loadout, true);
        MoeEntity* barrel = library->instantiateByUid(g != nullptr ? g->barrelTemplate() : 0, false); // +0xa0
        if (barrel == nullptr) {
            group->unlink();
            continue;
        }
        barrel->attachTo(group, true);
    }
    World::get();
    engine::traversePostOrder(*loadout, &World::loadMTBCB);
    loadout->attachTo(&entity, true);
    return true;
}

// MA 0x000cb680 World::AttachWeaponLoadouts
void World::attachWeaponLoadouts(MoeEntityLibrary* library) {
    if (MoeEntity* root = library->root())
        engine::traversePostOrder(*root, [](MoeEntity& e) { return attachWeaponLoadoutCB(e, nullptr); });
}

// MA 0x000cb6a0 World::AttachWeaponLoadoutsTree
void World::attachWeaponLoadoutsTree(MoeEntity& root) {
    engine::traversePostOrder(root, [](MoeEntity& e) { return attachWeaponLoadoutCB(e, nullptr); });
}

// MA 0x000cb450 World::SpawnTemplate. Its profiling (a stopwatch made on
// first use, MA 0x000241c0, read when the activation-profiling flag
// 0x36876d is set, with a breakpoint when an activation takes over 2 ms and
// the class name printed) is development-only and not ported; neither is the
// reset of MoeEntityLibrary::ActivateEntityCB's timing totals (0x368648,
// 0x368650, 0x368658), which only that profiling reads.
MoeEntity* World::spawnTemplate(MoeEntityLibrary* library, std::uint32_t templateUid, bool sceneNodes,
                                bool loadouts, bool activate) {
    ++g_spawnDepth;
    MoeEntity* entity = library->instantiateByUid(templateUid, false);
    if (entity == nullptr) {
        --g_spawnDepth;
        return nullptr;
    }
    if (sceneNodes)
        engine::traversePostOrder(*entity, &World::loadMTBCB);
    if (loadouts)
        attachWeaponLoadoutCB(*entity, library);
    --g_spawnDepth;
    if (activate)
        engine::traversePreOrder(*entity, &MoeEntityLibrary::activateEntityCB);
    ++g_spawnDepth;
    if (activate)
        engine::traversePostOrder(*entity, &World::bindSubObjectCB);
    --g_spawnDepth;
    return entity;
}

// MA 0x000c7fa0 (named maybe_World::BindSubObjectCB). When the first child's
// scene node is missing or already owned, the original reads the child's
// description (or, without one, calls its slot 21) and drops the result:
// the slot is called here only on modifiers (whose slot 21 is the label
// getter); every child of a retail MoeSubObject is one.
bool World::bindSubObjectCB(MoeEntity& entity) {
    if (!entity.isExactly(class_ids::MoeSubObject()))
        return true;
    MoeEntity* first = entity.child();
    if (first == nullptr)
        return true;
    // Slot 29 (+0x74) MA 0x00122b30 MAModSubObject::GetNode. OpenMA: a
    // stand-in of a modifier class not ported yet has none.
    engine::SceneNode* node = nullptr;
    if (first->isKindOf(class_ids::MAModSubObject()))
        node = static_cast<MAModSubObject*>(first)->node();
    if (node != nullptr && node->owner() == nullptr) {
        node->setOwner(&entity);
        return true;
    }
    if (!first->description().empty())
        return true;
    if (first->isKindOf(class_ids::MoeEntityModifier()))
        static_cast<engine::MoeEntityModifier*>(first)->targetLabel();
    return true;
}

// MA 0x000c8090 World::BindSubObjects
void World::bindSubObjects(MoeEntityLibrary* library) {
    if (MoeEntity* root = library->root())
        engine::traversePostOrder(*root, &World::bindSubObjectCB);
}

// MA 0x000cbbc0 (named World::PostLoadLevel; ECX is the Game, whose level
// library it passes on; Game::postLoadLevel calls it).
void World::postLoadLevel(MoeEntityLibrary* library) {
    World::get();
    removeRedundantEntities(library);
    flattenGroups(library);
    buildNoIterationList(library);
}

// MA 0x000c7b50 World::RemoveRedundantEntityCB
bool World::removeRedundantEntityCB(MoeEntity& entity) {
    if (entity.isExactly(class_ids::MAModSubObjectEffect()) &&
        static_cast<MAModSubObjectEffect&>(entity).rainOnly()) { // +0xf1
        MoeEntityLibrary* library = entity.library();
        if (library->root() != nullptr &&
            library->findFirstOfClass(*library->root(), class_ids::MAEnvironment()) != nullptr) {
            if (!MAEnvironment::rainEffect()) // 0x387d0c RainEffect
                entity.setPendingDelete(true);
            return true;
        }
    }
    if (entity.isExactly(class_ids::MASpawner())) {
        for (MoeEntity* c = entity.child(); c != nullptr; c = c->sibling()) {
            if (!c->isKindOf(class_ids::MACorporal()))
                continue;
            for (MoeEntity* cc = c->child(); cc != nullptr; cc = cc->sibling()) {
                if (cc->isExactly(class_ids::MoeEntityReference()) ||
                    cc->isExactly(class_ids::MAWeaponLoadout()))
                    cc->setPendingDelete(true);
            }
        }
    }
    return true;
}

// MA 0x000c8030 World::RemoveRedundantEntities
void World::removeRedundantEntities(MoeEntityLibrary* library) {
    if (library == nullptr)
        return;
    if (MoeEntity* root = library->root())
        engine::traversePreOrder(*root, &World::removeRedundantEntityCB);
}

// MA 0x000c7c20 World::FlattenGroup: the group marked for deletion; each
// child flattened first (when it is a group itself), then the next sibling
// read and the child appended to the group's parent.
bool World::flattenGroup(MoeEntity* group) {
    if (group == nullptr || !group->isKindOf(class_ids::MAGroup()))
        return true;
    group->setPendingDelete(true);
    for (MoeEntity* c = group->child(); c != nullptr;) {
        flattenGroup(c);
        MoeEntity* next = c->sibling();
        c->attachTo(group->parent(), true);
        c = next;
    }
    return true;
}

// MA 0x000c7c80 World::FlattenGroupCB
bool World::flattenGroupCB(MoeEntity& entity) {
    if (!entity.isKindOf(class_ids::MAGroup()))
        return true;
    return flattenGroup(&entity);
}

// MA 0x000c8060 World::FlattenGroups
void World::flattenGroups(MoeEntityLibrary* library) {
    if (library == nullptr)
        return;
    if (MoeEntity* root = library->root())
        engine::traversePreOrder(*root, &World::flattenGroupCB);
}

// MA 0x000c6fc0 World::NoIterationCB(entity, &list)
bool World::noIterationCB(MoeEntity& entity, MoeEntity* list) {
    world_detail::setNoIterationDescend(true);
    auto moveToList = [&] {
        entity.attachTo(list, true);
        world_detail::setNoIterationDescend(false);
        return true;
    };
    if (entity.isKindOf(class_ids::MARoadGroup()) || entity.isKindOf(class_ids::MARoad()))
        return moveToList();
    if (entity.isKindOf(class_ids::MoeGroupSet()))
        return moveToList();
    if (!entity.isKindOf(class_ids::MACorporal()))
        return true;
    if (entity.isExactly(class_ids::MACloud()))
        return true;
    if (!entity.isExactly(class_ids::MACorporal())) {
        // A strict subclass stays when it is destructible, a mover, flagged
        // with bit 26, collidable or a sky.
        if (!entity_access::indestructible(&entity))
            return true;
        if (entity.isKindOf(class_ids::MAMover()))
            return true;
        if (((entity_access::flags(&entity) >> 26) & 1u) != 0)
            return true;
        if (entity.isCollidable())
            return true;
        if (entity.isKindOf(class_ids::MASky2()))
            return true;
    }
    if (entity.findChildOfClass(class_ids::MASpawner()) != nullptr)
        return true;
    if (entity.findChildOfClass(class_ids::MoeEntityReference()) != nullptr)
        return true;
    if (entity.findChildOfClass(class_ids::MAMover()) != nullptr)
        return true;
    if (!entity.isCollidable() && ((entity_access::flags(&entity) >> 30) & 1u) == 0 &&
        !entity.isKindOf(class_ids::MAPowerUp()) && !entity.isKindOf(class_ids::MABuilding())) {
        // Not collidable: the scene node stays as static geometry and the
        // entity goes.
        if (engine::SceneNode* node = entity_access::sceneNode(&entity)) {
            if (MACorporal* corporal = asCorporal(&entity))
                corporal->setFlag19(false); // MA 0x000c6c90
            node->setOwner(nullptr);
        }
        entity.setPendingDelete(true);
        world_detail::setNoIterationDescend(false);
        return true;
    }
    return moveToList();
}

namespace {
// OpenMA: until a class's port lands, its entities are MoeEntity stand-ins
// (MoeEntityLibrary::createEntity), the no-iteration list World creates among
// them. The filter must still not descend into one: the callback would move
// the list's own children to its end again and again.
bool isExactlyOrStandsIn(const MoeEntity& entity, std::uint32_t classId) {
    return entity.isExactly(classId) || entity.standInFor() == classId;
}
} // namespace

// MA 0x000c6f70 World::NoIterationFilter
bool World::noIterationFilter(MoeEntity& entity) {
    if (isExactlyOrStandsIn(entity, class_ids::MASeldomIterate()) ||
        isExactlyOrStandsIn(entity, class_ids::MAModifierHolder()) ||
        isExactlyOrStandsIn(entity, class_ids::MANoIteration()))
        return false;
    return noIterationDescend();
}

// MA 0x000c8350 World::BuildNoIterationList
void World::buildNoIterationList(MoeEntityLibrary* library) {
    if (library == nullptr)
        return;
    MoeEntity* root = library->root();
    if (root == nullptr)
        return;
    MoeEntity* list = library->findFirstOfClass(*root, class_ids::MANoIteration());
    if (list == nullptr) {
        list = library->createEntity(class_ids::MANoIteration());
        list->setUid(library->allocateUid());
        list->setDescription("No Iteration list");
        list->attachTo(root, true);
        library->registerUid(*list);
    }
    engine::traversePreOrder(
        *root, [list](MoeEntity& e) { return noIterationCB(e, list); }, &World::noIterationFilter);
}

namespace {

// MA 0x000c6ec0 World::BindModifierTargetCallback(entity, corporal)
bool bindModifierTargetCallback(MoeEntity& entity, MoeEntity* corporal) {
    if (entity.isKindOf(class_ids::MoeEntitySubModifier()))
        static_cast<engine::MoeEntityModifier&>(entity).setTarget(corporal);
    return true;
}

// MA 0x000c7190 World::ResetModifierCallback: slot 9 (Activate); a failure
// clears the result and stops the walk.
bool resetModifierCallback(MoeEntity& entity) {
    if (!entity.activate()) {
        g_modifiersActivated = false;
        return false;
    }
    return true;
}

} // namespace

// MA 0x000c7cb0 World::AttachModifierTree. The class tests of the two
// arguments are made and ignored.
bool World::attachModifierTree(MoeEntity* corporal, MoeEntity* reference, bool activate) {
    static_cast<engine::MoeEntityReference*>(reference)->setReferenced(corporal);
    entity_access::setModifierTree(corporal, reference);
    reference->attachTo(corporal, true);
    engine::traversePreOrder(*reference,
                             [corporal](MoeEntity& e) { return bindModifierTargetCallback(e, corporal); });
    g_modifiersActivated = true;
    bool result = true;
    if (activate) {
        engine::traversePreOrder(*reference, &resetModifierCallback);
        result = g_modifiersActivated;
    }
    g_modifiersActivated = result;
    return result;
}

namespace {

// MA 0x000c78d0 (unnamed): a sub-modifier bound to `node` or to a node below
// it is marked for deletion. (Its parent's MoeSubObject test is made and
// ignored.)
bool removeModifierUnderNodeCB(MoeEntity& entity, engine::SceneNode* node) {
    if (!entity.isKindOf(class_ids::MoeEntitySubModifier()))
        return true;
    engine::SceneNode* n = static_cast<engine::MoeEntitySubModifier&>(entity).boundNode(); // +0xb4
    if (n == nullptr)
        return true;
    while (n != node) {
        n = n->parent();
        if (n == nullptr)
            return true;
    }
    entity.setPendingDelete(true);
    return true;
}

} // namespace

// MA 0x000c8010 (unnamed; assembly read): the tree is the first argument
// (MechArmor::DestroyArmLocation passes the mech; ECX, the World, is not
// used), the node the second; nothing without a node.
void World::removeModifiersUnderNode(MoeEntity* tree, engine::SceneNode* node) {
    if (node == nullptr || tree == nullptr)
        return;
    engine::traversePostOrder(*tree, [node](MoeEntity& e) { return removeModifierUnderNodeCB(e, node); });
}

} // namespace ma::game
