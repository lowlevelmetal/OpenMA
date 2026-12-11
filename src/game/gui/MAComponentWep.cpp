#include "game/gui/MAComponentWep.h"

#include "engine/bootstrap/Registry.h"
#include "game/entity/MACorporal.h"
#include "game/gui/G37Pending.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

namespace pending = pendingG37;

// MA 0x000b4050 MAComponentWep::ctor
MAComponentWep::MAComponentWep() {
    m_textFromId = false;
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b3f90 MAComponentWep::dtor, MA 0x000b4090 MAComponentWep::ScalarDeletingDtor
MAComponentWep::~MAComponentWep() = default;

// MA 0x000b41d0 MAComponentWep::Create
std::unique_ptr<engine::RuntimeObj> MAComponentWep::create() {
    return std::make_unique<MAComponentWep>();
}

std::uint32_t MAComponentWep::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentWep");
    return id;
}

// MA 0x000b3f80 MAComponentWep::GetRuntimeClass
const moe::ClassInfo& MAComponentWep::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentWep");
    return info;
}

// MA 0x000b4410 MAComponentWep::LoadProperties
bool MAComponentWep::loadProperties(const moe::DBPropertyBag& bag) {
    m_playerId = bag.get("PlayerID", moe::Variant::makeUInt32(m_playerId)).asUInt32();
    return MAComponentDebugText::loadProperties(bag);
}

// MA 0x000b42d0 MAComponentWep::WriteAttributes
bool MAComponentWep::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("PlayerID", moe::Variant::makeUInt32(m_playerId));
    return MAComponentDebugText::saveProperties(bag);
}

// MA 0x000b4260 MAComponentWep::Initialize
bool MAComponentWep::initialize() {
    if (!MAComponentDebugText::initialize())
        return false;
    refreshVehicle();
    return true;
}

// MA 0x000b4110 MAComponentWep::Update
bool MAComponentWep::update() {
    const bool result = MAComponentDebugText::update();
    refreshVehicle();
    // +0xbc and +0x104 of the vehicle (an MAMech: MACorporal's loadout and
    // selected weapon group).
    const MACorporal* corporal = asCorporal(m_vehicle);
    engine::MoeEntity* loadout = corporal != nullptr ? corporal->weaponLoadout() : nullptr;
    if (loadout == nullptr) {
        setTextA("0"); // 0x002f6f14
    } else {
        // MA 0x000c5c90 on the loadout; MA 0x00200d70 formats "%d" (0x0052b09c)
        // into the debug text buffer, which SetTextA copies.
        const std::int32_t ammo = asWeaponLoadout(loadout)->groupCurrentAmmo(corporal->selectedWeaponGroup());
        setTextA(std::format("{}", ammo));
    }
    decideTypingDone(); // OpenMA: the frame-rate split of the text's Render
    return result;
}

// MA 0x000b40b0
void MAComponentWep::refreshVehicle() {
    m_vehicle = nullptr;
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return;
    MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId)); // MA 0x000d2e70
    if (player == nullptr)
        return;
    engine::MoeEntity* vehicle = player->vehicle(); // MA 0x000d2880
    if (vehicle != nullptr && vehicle->isKindOf(class_ids::MAMech()))
        m_vehicle = vehicle;
}

} // namespace ma::game
