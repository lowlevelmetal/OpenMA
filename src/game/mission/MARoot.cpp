#include "game/mission/MARoot.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/mission/MAObjectiveType.h"
#include "game/mission/MissionState.h"
#include "game/mission/PropertyHelpers.h"
#include "game/world/World.h"
#include "moe/ClassTables.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "game/player/MAPlayer.h"

#include <algorithm>
#include <format>

namespace ma::game {

using engine::MoeEntity;
using mission_detail::cString;
using moe::Variant;

namespace {

// OpenMA: the loops over the counts a root names stop at the arrays' sizes
// (the original writes past the variables, the objectives and an
// objective's variable slots when a count is larger; the shipped roots never
// name more than 30, 10 and 10).
int clampCount(std::int32_t count, int max) {
    return std::clamp(count, 0, max);
}

// File::Exists through the file manager the original's singleton is
// (MA 0x00024920). OpenMA: without one nothing exists.
bool fileExists(const std::string& path) {
    const vfs::FileManager* files = World::defaultFileManager();
    return files != nullptr && files->exists(path);
}

} // namespace

// MA 0x000fe5c0 MARoot::MARoot
MARoot::MARoot() {
    for (std::string& s : m_briefingSounds)
        s.clear();
    m_flags = (m_flags & 0xfffffb5fu) | 0x100u;
}

// MA 0x000fed20 MARoot::Create
std::unique_ptr<MoeEntity> MARoot::create() {
    return std::make_unique<MARoot>();
}

// MA 0x000fe4f0 MARoot::ScalarDeletingDtor, MA 0x000fe440
MARoot::~MARoot() = default;

// MA 0x000fe6f0 (named maybe_MARoot::PostLoad)
bool MARoot::validate(void* context, std::string& error) {
    if (!MAEntity::validate(context, error)) // MA 0x00103f50
        return false;
    const moe::ClassInfo* info = classInfo();
    if (parent() != nullptr) {
        error = "MARoot can only be the root node";
        return false;
    }
    engine::MoeEntityLibrary* lib = library();
    if (lib == nullptr)
        return true; // OpenMA: an entity outside a library (the original's always has one)
    if (lib->countOfClassName(info->name) > 1) {
        error = "Only one MARoot can exist in the database";
        return false;
    }
    if (lib->countOfClassName("MAPlayer") == 0) {
        error = "There are no players in this database!  There should be at least one.";
        return false;
    }
    if (!m_missionImage.empty() && !fileExists(m_missionImage)) {
        error = std::format("Mission image file is not found '{}'", m_missionImage);
        return false;
    }
    if (!m_mapImage.empty() && !fileExists(m_mapImage)) {
        error = std::format("Mission map image file is not found '{}'", m_mapImage);
        return false;
    }
    if (!m_briefingMovie.empty() && !fileExists(m_briefingMovie)) {
        error = std::format("Briefing movie file is not found '{}'", m_briefingMovie);
        return false;
    }
    if (engine::MoeEntityLibrary* templates = lib->templateLibrary()) {
        for (std::uint32_t mech : m_allowedMechs) {
            if (templates->findByUid(mech, true) == nullptr) {
                error = std::format("Selectable mech '{}' does not exist in the global database",
                                    static_cast<std::int32_t>(mech));
                return false;
            }
        }
    }
    return true;
}

// MA 0x0021cca0
bool MARoot::isValidParent(MoeEntity* /*parent*/) {
    return false;
}

// MA 0x000fdea0
const char* MARoot::typeName() const {
    return "Root";
}

// MA 0x000febe0 MARoot::CopyFrom. The original asks IsKindOf(MARoot) of the
// source and ignores the answer. OpenMA: the fields are copied only from an
// MARoot.
void MARoot::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MARoot")) && &src != this) {
        const auto& r = static_cast<const MARoot&>(src);
        m_missionImage = r.m_missionImage;
        m_mapImage = r.m_mapImage;
        m_briefingMovie = r.m_briefingMovie;
        m_briefingSounds = r.m_briefingSounds;
        m_allowedMechs = r.m_allowedMechs; // MA 0x000e99c0 (the vector's assignment)
        m_briefingText = r.m_briefingText;
        m_titleText = r.m_titleText;
        m_missionNumber = r.m_missionNumber;
        m_feObjectiveCount = r.m_feObjectiveCount;
        m_missionType = r.m_missionType;
        m_musicType = r.m_musicType;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x000fdcb0 MARoot::GetClassInfo
const moe::ClassInfo* MARoot::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MARoot");
    return info;
}

MARoot* MARoot::from(MoeEntity* entity) {
    if (entity == nullptr || !entity->isKindOf(engine::classId("MARoot")))
        return nullptr;
    return static_cast<MARoot*>(entity);
}

MissionHeader MARoot::headerOf(MoeEntity* root) {
    MissionHeader h;
    const MARoot* r = from(root);
    if (r == nullptr)
        return h;
    h.missionNumber = r->m_missionNumber;
    h.feObjectiveCount = r->m_feObjectiveCount;
    h.briefingText = r->m_briefingText;
    h.titleText = r->m_titleText;
    h.missionImage = r->m_missionImage;
    h.mapImage = r->m_mapImage;
    h.briefingMovie = r->m_briefingMovie;
    for (int i = 0; i < kBriefingSoundCount; ++i)
        h.briefingSounds[i] = r->m_briefingSounds[static_cast<std::size_t>(i)];
    h.allowedMechs = r->m_allowedMechs;
    return h;
}

// MA 0x000fe510 (unnamed). The original asks for the class by name (MA
// 0x0006ddb0, walking the class infos with _stricmp); the class id names the
// same class.
bool MARoot::collectObjectiveTypeCB(MoeEntity& entity) {
    if (!entity.isKindOf(engine::classId("MAObjectiveType")))
        return true;
    const std::uint32_t uid = entity.parent() != nullptr ? entity.parent()->uid() : 0;
    const std::int32_t number = static_cast<const MAObjectiveType&>(entity).objectiveNumber();
    if (number > -1 && number < MissionState::kObjectiveCount)
        MissionState::get().objective(number).objects.push_back(uid); // MA 0x0006c460
    return true;
}

// MA 0x000fedd0 MARoot::SaveProperties
bool MARoot::saveProperties(moe::PropertyBag& bag) {
    bag.set("MissionNumber", Variant::makeUInt32(m_missionNumber));
    bag.set("NumberFEMissionObjectives", Variant::makeUInt32(m_feObjectiveCount));
    bag.set("AllowableMechs", Variant::makeInt32(static_cast<std::int32_t>(m_allowedMechs.size())));
    bag.set("MissionImage", Variant::makeString(m_missionImage));
    bag.set("MissionMapImage", Variant::makeString(m_mapImage));
    bag.set("BriefingMovie", Variant::makeString(m_briefingMovie));
    bag.set("MissionType", Variant::makeInt32(m_missionType));
    bag.set("MusicType", Variant::makeInt32(m_musicType));
    for (int i = 0; i < kBriefingSoundCount; ++i)
        bag.set(std::format("BriefingSound{}", i),
                Variant::makeString(m_briefingSounds[static_cast<std::size_t>(i)]));
    bag.set("BriefingText", Variant::makeUInt32(m_briefingText));
    bag.set("TitleText", Variant::makeUInt32(m_titleText));
    for (std::size_t i = 0; i < m_allowedMechs.size(); ++i)
        bag.set(std::format("am{}", i), Variant::makeUInt32(m_allowedMechs[i]));

    MissionState& state = MissionState::get();
    bag.set("NumMissionFlags", Variant::makeInt32(MissionState::kVariableCount));
    for (int i = 0; i < MissionState::kVariableCount; ++i) {
        bag.set(std::format("mf{}", i), Variant::makeInt32(state.variable(i) != 0 ? 1 : 0));
        bag.set(std::format("mfname{}", i), Variant::makeString(state.variableName(i)));
    }

    // The objectives' object lists are rebuilt from the MAObjectiveType
    // entities of the library's tree, post-order.
    for (int i = 0; i < MissionState::kObjectiveCount; ++i)
        state.objective(i).objects.clear();
    if (MoeEntity* root = library() != nullptr ? library()->root() : nullptr)
        engine::traversePostOrder(*root, collectObjectiveTypeCB);

    bag.set("NumObjectiveItems", Variant::makeInt32(MissionState::kObjectiveCount));
    for (int i = 0; i < MissionState::kObjectiveCount; ++i) {
        const MissionObjective& o = state.objective(i);
        bag.set(std::format("ObjectiveEditorName{}", i), Variant::makeString(o.editorName));
        bag.set(std::format("ObjectiveEnabledBool{}", i), Variant::makeBool(o.enabled));
        bag.set(std::format("ObjectiveItemText{}", i), Variant::makeUInt32(o.textId));
        bag.set(std::format("ObjectiveItemDesc{}", i), Variant::makeUInt32(o.descId));
        bag.set(std::format("ObjectiveImage{}", i), Variant::makeString(o.image));
        bag.set(std::format("SoundEvent{}", i), Variant::makeString(o.soundEvent));
        bag.set(std::format("NumObjectiveVars{}", i), Variant::makeInt32(MissionObjective::kVariableCount));
        for (int j = 0; j < MissionObjective::kVariableCount; ++j)
            bag.set(std::format("ob{}var{}", i, j),
                    Variant::makeInt32(o.variables[static_cast<std::size_t>(j)]));
        bag.set(std::format("NumObjectiveObjects{}", i),
                Variant::makeInt32(static_cast<std::int32_t>(o.objects.size())));
        for (std::size_t j = 0; j < o.objects.size(); ++j)
            bag.set(std::format("ob{}obj{}", i, j), Variant::makeUInt32(o.objects[j]));
    }
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x001007c0 MARoot::LoadProperties
bool MARoot::loadProperties(const moe::PropertyBag& bag) {
    m_missionNumber = bag.get("MissionNumber", Variant::makeUInt32(m_missionNumber)).asUInt32();
    m_feObjectiveCount =
        bag.get("NumberFEMissionObjectives", Variant::makeUInt32(m_feObjectiveCount)).asUInt32();
    m_missionImage = cString(bag.get("MissionImage", Variant::makeString(m_missionImage)));
    m_mapImage = cString(bag.get("MissionMapImage", Variant::makeString(m_mapImage)));
    m_briefingMovie = cString(bag.get("BriefingMovie", Variant::makeString(m_briefingMovie)));
    m_missionType = bag.get("MissionType", Variant::makeInt32(m_missionType)).asInt32();
    m_musicType = bag.get("MusicType", Variant::makeInt32(m_musicType)).asInt32();
    // The single key of older roots goes to the first sound, which
    // BriefingSound0 then overrides.
    m_briefingSounds[0] = cString(bag.get("BriefingSound", Variant::makeString(m_briefingSounds[0])));
    for (int i = 0; i < kBriefingSoundCount; ++i) {
        std::string& sound = m_briefingSounds[static_cast<std::size_t>(i)];
        sound = cString(bag.get(std::format("BriefingSound{}", i), Variant::makeString(sound)));
    }
    m_briefingText = bag.get("BriefingText", Variant::makeUInt32(m_briefingText)).asUInt32();
    m_titleText = bag.get("TitleText", Variant::makeUInt32(m_titleText)).asUInt32();

    m_allowedMechs.clear();
    const std::int32_t mechs = bag.get("AllowableMechs", Variant::makeInt32(0)).asInt32();
    for (std::int32_t i = 0; i < mechs; ++i) {
        const std::uint32_t mech = bag.get(std::format("am{}", i), Variant::makeUInt32(0)).asUInt32();
        if (mech != 0)
            m_allowedMechs.push_back(mech);
    }

    MissionState& state = MissionState::get();
    const int flags =
        clampCount(bag.get("NumMissionFlags", Variant::makeInt32(0)).asInt32(), MissionState::kVariableCount);
    for (int i = 0; i < flags; ++i) {
        const std::uint32_t on = bag.get(std::format("mf{}", i), Variant::makeUInt32(0)).asUInt32();
        state.setVariable(i, on != 0 ? 1 : 0);
        const std::string name =
            bag.get(std::format("mfname{}", i), Variant::makeString(state.variableName(i))).asString();
        state.setVariableName(i, name);
    }

    const int objectives = clampCount(bag.get("NumObjectiveItems", Variant::makeInt32(0)).asInt32(),
                                      MissionState::kObjectiveCount);
    for (int i = 0; i < objectives; ++i) {
        MissionObjective& o = state.objective(i);
        o.editorName =
            cString(bag.get(std::format("ObjectiveEditorName{}", i), Variant::makeString(o.editorName)));
        o.enabled = bag.get(std::format("ObjectiveEnabledBool{}", i), Variant::makeUInt32(0)).asBool();
        o.textId = bag.get(std::format("ObjectiveItemText{}", i), Variant::makeUInt32(o.textId)).asUInt32();
        o.descId = bag.get(std::format("ObjectiveItemDesc{}", i), Variant::makeUInt32(o.descId)).asUInt32();
        o.image = cString(bag.get(std::format("ObjectiveImage{}", i), Variant::makeString(o.image)));
        o.soundEvent = cString(bag.get(std::format("SoundEvent{}", i), Variant::makeString(o.soundEvent)));
        const int vars =
            clampCount(bag.get(std::format("NumObjectiveVars{}", i), Variant::makeInt32(0)).asInt32(),
                       MissionObjective::kVariableCount);
        for (int j = 0; j < vars; ++j) {
            std::int32_t& slot = o.variables[static_cast<std::size_t>(j)];
            slot = bag.get(std::format("ob{}var{}", i, j), Variant::makeInt32(slot)).asInt32();
        }
        const std::int32_t objects =
            bag.get(std::format("NumObjectiveObjects{}", i), Variant::makeInt32(0)).asInt32();
        o.objects.clear();
        for (std::int32_t j = 0; j < objects; ++j) {
            const std::int32_t uid =
                bag.get(std::format("ob{}obj{}", i, j), Variant::makeInt32(-1)).asInt32();
            if (uid != -1)
                o.objects.push_back(static_cast<std::uint32_t>(uid));
        }
    }
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

} // namespace ma::game
