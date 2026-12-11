#include "game/gui/MAComponentCycleMechs.h"

#include "core/StringUtil.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/movie/Movie.h"
#include "engine/text/TextManager.h"
#include "fmt/EnginePath.h"
#include "fmt/MissionTables.h"
#include "game/gui/G35Pending.h"
#include "game/mech/MAMech.h"
#include "game/mission/MARoot.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/Game.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"
#include "vfs/StreamIO.h"

namespace ma::game {

namespace pending = pendingG35;

namespace {

// The template library (the World's +0x04).
engine::MoeEntityLibrary* templateLibrary() {
    return World::get().globalLibrary();
}

bool isMech(const engine::MoeEntity* entity) {
    return entity != nullptr && entity->isKindOf(class_ids::MAMech()); // 0x00387e8c
}

} // namespace

// --- MAComponentCycleMechs ----------------------------------------------------------------------

// MA 0x000b76c0 MAComponentCycleMechs::ctor
MAComponentCycleMechs::MAComponentCycleMechs() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b75d0 MAComponentCycleMechs::dtor, MA 0x000b76f0 MAComponentCycleMechs::ScalarDeletingDtor
MAComponentCycleMechs::~MAComponentCycleMechs() = default;

// MA 0x000b7710 MAComponentCycleMechs::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCycleMechs::create() {
    return std::make_unique<MAComponentCycleMechs>();
}

std::uint32_t MAComponentCycleMechs::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCycleMechs");
    return id;
}

// MA 0x000b75c0 MAComponentCycleMechs::GetRuntimeClass
const moe::ClassInfo& MAComponentCycleMechs::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCycleMechs");
    return info;
}

std::vector<std::uint32_t>& MAComponentCycleMechs::collectedMechTemplates() {
    static std::vector<std::uint32_t> list; // 0x003845e0
    return list;
}

// MA 0x000b77c0
bool MAComponentCycleMechs::collectMechTemplateCB(engine::MoeEntity& entity) {
    if (isMech(&entity))
        collectedMechTemplates().push_back(entity.templateId()); // MA 0x0006d530
    return true;
}

// MA 0x000b7780
std::uint32_t MAComponentCycleMechs::mechNameText(std::uint32_t templateUid) {
    engine::MoeEntityLibrary* templates = templateLibrary();
    engine::MoeEntity* mech =
        templates != nullptr ? templates->findByUid(templateUid, true) : nullptr; // MA 0x0006bf50
    // OpenMA: without the template (the original reads through null) the
    // name of type 0.
    if (mech == nullptr)
        return kMechNameText;
    return static_cast<std::uint32_t>(static_cast<MAMech&>(*mech).mechType()) + kMechNameText;
}

// MA 0x000b7830 MAComponentCycleMechs::Initialize
bool MAComponentCycleMechs::initialize() {
    if (!MAComponentCycle::initialize())
        return false;
    GameOptions& options = GameOptions::get(); // MA 0x000e5620
    clear();
    engine::MoeEntityLibrary* templates = templateLibrary(); // MA 0x000cb000, +0x04
    engine::MoeEntityLibrary* library = nullptr;
    if (engine::MoeEntityLibrary::editorMode()) { // 0x00368630
        if (templates != nullptr) {
            // Every 'Mech template under the root (post-order) into the
            // root's allowed list (MARoot +0x98).
            if (engine::MoeEntity* root = templates->root()) {           // MA 0x00071640 (+0x08)
                collectedMechTemplates().clear();                        // MA 0x0006bea0
                engine::traversePostOrder(*root, collectMechTemplateCB); // MA 0x0006d900
                if (MARoot* mission = MARoot::from(root))
                    mission->setAllowedMechs(collectedMechTemplates()); // MA 0x000e99c0
            }
            library = templates;
        }
    } else if (Game* game = options.game()) { // +0x124
        library = game->library();            // MA 0x0006b910
    }
    if (library != nullptr && templates != nullptr) {
        std::vector<std::uint32_t> mechs = options.allowedMechs(); // +0x128
        if (mechs.empty() && !formFlag3c()) {
            // None allowed: player 0's vehicle's template.
            if (engine::MoeEntity* player = PlayerList::getPlayer(0, library)) { // MA 0x000d2770
                const MAPlayer* p = asMAPlayer(player);
                const std::uint32_t uid = p != nullptr ? p->vehicleUid() : 0; // MA 0x000d2840
                engine::MoeEntity* vehicle = library->findInUidMap(uid);      // MA 0x0006bf10
                if (isMech(vehicle))
                    mechs.push_back(vehicle->templateId()); // MA 0x0006c460
            }
        }
        const engine::TextManager* text = World::get().textManager(); // +0x50
        for (const std::uint32_t uid : mechs) {
            engine::MoeEntity* mech = templates->findByUid(uid, true); // MA 0x0006bf50
            if (!isMech(mech))
                continue;
            const std::int32_t type = static_cast<MAMech&>(*mech).mechType(); // +0x4bc
            // MA 0x0021c700 TextManager::GetString. OpenMA: an empty name
            // without a text manager.
            const char16_t* name =
                text != nullptr ? text->getString(static_cast<std::uint32_t>(type) + kMechNameText) : u"";
            addItem(name != nullptr ? name : u"", mech->uid(), type, true); // +0x28
        }
    }
    for (int i = 0; i < kTypes; ++i) {
        setFramesPerItem(i, 1);
        if (engine::Movie* s = sprite(i)) {
            const std::int32_t frames = s->frameCount() / kMechTypes; // slot 17
            setFramesPerItem(i, frames < 1 ? 1 : frames);
        }
    }
    return true;
}

// --- MAComponentCycleMission --------------------------------------------------------------------

namespace {

// MA 0x001ff510 IniFile::Load (the fmt module's reader has no file layer):
// the file's bytes through the process's file manager; false when it does
// not open.
bool loadFile(std::string_view path, std::vector<std::byte>* bytes) {
    vfs::StreamIO stream;
    if (!stream.open(World::defaultFileManager(), path, vfs::StreamIO::kRead | vfs::StreamIO::kWholeFile))
        return false;
    bytes->resize(stream.size());
    if (!bytes->empty())
        stream.read(*bytes);
    stream.close();
    return true;
}

} // namespace

// MA 0x000b7af0 MAComponentCycleMission::ctor
MAComponentCycleMission::MAComponentCycleMission() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b7a90 MAComponentCycleMission::dtor, MA 0x000b7b20 MAComponentCycleMission::ScalarDeletingDtor
MAComponentCycleMission::~MAComponentCycleMission() = default;

// MA 0x000b7db0 MAComponentCycleMission::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCycleMission::create() {
    return std::make_unique<MAComponentCycleMission>();
}

std::uint32_t MAComponentCycleMission::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCycleMission");
    return id;
}

// MA 0x000b7a80 MAComponentCycleMission::GetRuntimeClass
const moe::ClassInfo& MAComponentCycleMission::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCycleMission");
    return info;
}

// MA 0x000b7b40 MAComponentCycleMission::Initialize, with its parts MA
// 0x000b7bd6 and MA 0x000b7be0
bool MAComponentCycleMission::initialize() {
    if (!MAComponentCycle::initialize())
        return false;
    clear();
    std::vector<std::byte> bytes;
    if (loadFile("Missions\\MissionList.ini", &bytes)) {
        // The ini part (fmt::readMissionList, which cites MA 0x000b7b40): no
        // [Missions] section ends Initialize with false.
        const std::optional<std::vector<std::string>> missions = fmt::readMissionList(bytes);
        if (!missions)
            return false;
        for (const std::string& name : *missions)
            addItemA(name, 0, -1, true); // MA 0x0007ae00
    }
    // (The original then reads a World field it does not use: MA 0x0002fbc0.)
    for (const pending::DriveEntry& entry : pending::Drive_FindFiles("D:\\Missions\\*.wdf")) {
        // A folder other than "." and ".." is taken as a file (the original
        // tests the attribute 0x10 only to skip those two).
        if (entry.directory && (entry.name == "." || entry.name == ".."))
            continue;
        const fmt::SplitPath parts = fmt::cSplitPath(entry.name); // _splitpath
        if (!str::iequals(parts.ext, ".wdf"))                     // _stricmp
            continue;
        // Listed already? The original steps the selection back from the
        // first item once per item, comparing each selected name.
        const std::int32_t count = itemCount();
        bool add = true;
        selectFirst(); // MA 0x000b8340
        for (std::int32_t i = 0; i < count; ++i) {
            const std::string listed = selectedTextA(); // MA 0x000b8630
            selectPrevious();                           // MA 0x000b8c40
            if (str::iequals(listed, parts.name)) {
                add = false;
                break;
            }
        }
        selectFirst();
        if (add)
            addItemA(parts.name, 0, -1, true);
    }
    return true;
}

} // namespace ma::game
