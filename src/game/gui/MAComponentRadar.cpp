#include "game/gui/MAComponentRadar.h"

#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/SDS.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/ai/MAAIBrain.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MAEntity.h"
#include "game/gui/G37Pending.h"
#include "game/gui/MAComponentMovie.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/mission/MPGameType.h"
#include "game/mission/MissionState.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/GameClassIds.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <format>

namespace ma::game {

namespace pending = pendingG37;

namespace {

// The nations every player counts as friendly (MAEntity +0x90).
constexpr std::int32_t kNeutralNation = 0;
constexpr std::int32_t kAllNations = 6;

// 0x00384930 (MA 0x00235120 StaticInit_Object_384930): the scene nodes the
// last refresh found, kept between refreshes as the original's static vector.
std::vector<void*>& foundNodes() {
    static std::vector<void*> nodes;
    return nodes;
}

std::uint32_t gameTimeMs() {
    return engine::gameTimer().gameTimeMs(); // 0x00364608
}

// MA 0x000e7700 MACorporal::GetPosition. OpenMA: an entity that is not a
// corporal (none reaches here) is at the origin.
Vec3 corporalPosition(engine::MoeEntity* entity) {
    const MACorporal* corporal = asCorporal(entity);
    return corporal != nullptr ? corporal->position() : Vec3{};
}

engine::SceneNode* corporalNode(engine::MoeEntity* entity) { // +0xa8
    const MACorporal* corporal = asCorporal(entity);
    return corporal != nullptr ? corporal->sceneNode() : nullptr;
}

std::int32_t nationOf(engine::MoeEntity* entity) { // +0x90
    const MAEntity* e = asMAEntity(entity);
    return e != nullptr ? e->nation() : 0;
}

} // namespace

// MA 0x000bf950 MAComponentRadar::ctor
MAComponentRadar::MAComponentRadar() {
    static constexpr std::array<Rgba8, kCategories> kColours = {{
        {0x80, 0x80, 0x80, 0xff},
        {0x00, 0x60, 0x68, 0xff},
        {0x80, 0x80, 0x80, 0xff},
        {0x00, 0x10, 0x70, 0xff},
        {0x00, 0x10, 0x70, 0xff},
        {0x00, 0x10, 0x70, 0xff},
        {0x80, 0x80, 0x80, 0xff},
    }};
    for (std::size_t i = 0; i < kCategories; ++i)
        m_styles[i].colour = kColours[i];
    m_blips.reserve(kReservedBlips);
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000bfb30 MAComponentRadar::dtor, MA 0x000bfec0 MAComponentRadar::ScalarDeletingDtor
MAComponentRadar::~MAComponentRadar() = default;

// MA 0x000bfe60 MAComponentRadar::Create
std::unique_ptr<engine::RuntimeObj> MAComponentRadar::create() {
    return std::make_unique<MAComponentRadar>();
}

std::uint32_t MAComponentRadar::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentRadar");
    return id;
}

MAComponentRadar* MAComponentRadar::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentRadar*>(component)
               : nullptr;
}

// MA 0x000befe0 MAComponentRadar::GetRuntimeClass
const moe::ClassInfo& MAComponentRadar::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentRadar");
    return info;
}

// MA 0x000c11e0 MAComponentRadar::LoadProperties
bool MAComponentRadar::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_radarDistance = bag.get("RadarDist", Variant::makeFloat(m_radarDistance)).asFloat();
    m_refreshMs = bag.get("RadarRefresh", Variant::makeUInt32(m_refreshMs)).asUInt32();
    m_viewAligned = bag.get("RadarViewAligned", Variant::makeInt32(m_viewAligned ? 1 : 0)).asInt32() != 0;
    m_showAnimation = bag.get("ShowAnimation", Variant::makeInt32(m_showAnimation ? 1 : 0)).asInt32() != 0;
    for (std::size_t i = 0; i < kCategories; ++i) {
        BlipStyle& s = m_styles[i];
        s.colour = variantColour(bag.get(std::format("BlipColor{}", i), colourVariant(s.colour)));
        s.size = bag.get(std::format("BlipSize{}", i), Variant::makeInt32(s.size)).asInt32();
        s.sprite = bag.get(std::format("BlipSprite{}", i), Variant::makeString(s.sprite)).asString();
        s.useSpriteSize =
            bag.get(std::format("BlipUseSize{}", i), Variant::makeInt32(s.useSpriteSize ? 1 : 0)).asInt32() !=
            0;
    }
    return MAComponent::loadProperties(bag);
}

// MA 0x000c1750 MAComponentRadar::WriteAttributes
bool MAComponentRadar::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("RadarDist", Variant::makeFloat(m_radarDistance));
    bag.set("RadarRefresh", Variant::makeUInt32(m_refreshMs));
    bag.set("RadarViewAligned", Variant::makeInt32(m_viewAligned ? 1 : 0));
    bag.set("ShowAnimation", Variant::makeInt32(m_showAnimation ? 1 : 0));
    for (std::size_t i = 0; i < kCategories; ++i) {
        const BlipStyle& s = m_styles[i];
        bag.set(std::format("BlipColor{}", i), colourVariant(s.colour));
        bag.set(std::format("BlipSize{}", i), Variant::makeInt32(s.size));
        bag.set(std::format("BlipSprite{}", i), Variant::makeString(s.sprite));
        bag.set(std::format("BlipUseSize{}", i), Variant::makeInt32(s.useSpriteSize ? 1 : 0));
    }
    return MAComponent::saveProperties(bag);
}

// MA 0x000bf510 MAComponentRadar::Initialize
bool MAComponentRadar::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    refreshVehicle(); // inlined in the original
    for (BlipStyle& s : m_styles) {
        if (s.sprite.empty())
            continue;
        // MA 0x00206640, MA 0x002066b0; a sprite that does not load is ignored.
        engine::MovieManager::get(nullptr)->loadDescriptor(s.sprite, &s.movie);
    }
    m_lastRefreshMs = gameTimeMs();
    return true;
}

// MA 0x000bf5a0 MAComponentRadar::Release
void MAComponentRadar::release() {
    m_vehicle = nullptr;
    for (BlipStyle& s : m_styles)
        MAComponentMovie::releaseMovie(s.movie); // slot 2, then slot 0 (deleting)
    GoGuiComponent::release();
}

// MA 0x000c2410 MAComponentRadar::Update
bool MAComponentRadar::update() {
    if (!GoGuiComponent::update()) // MA 0x00011690
        return false;
    const std::uint32_t now = gameTimeMs();
    if (m_refreshMs < now - m_lastRefreshMs) {
        m_lastRefreshMs = now;
        refreshBlips();
        m_objectiveBlips = collectObjectiveBlips();
    }
    for (BlipStyle& s : m_styles)
        if (s.movie != nullptr)
            s.movie->update(); // slot 20
    return true;
}

// MA 0x000c2350 MAComponentRadar::RefreshBlips
void MAComponentRadar::refreshBlips() {
    m_blips.clear();                          // MA 0x000c2300 (vector erase)
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return;
    engine::SDS* sds = World::get().sds(); // MA 0x000cb000, MA 0x00070b30 (+0x18)
    if (sds == nullptr)
        return;
    std::vector<void*>& nodes = foundNodes();
    nodes.clear();
    refreshVehicle(); // MA 0x000bf4d0
    if (m_vehicle == nullptr)
        return;
    const Vec3 position = corporalPosition(m_vehicle);           // MA 0x000e7700
    if (sds->querySphere(position, m_radarDistance, nodes) == 0) // slot 5
        return;
    for (void* hit : nodes) {
        // The spatial database holds scene nodes; their owner (+0x150) is
        // their entity.
        auto* owner = static_cast<engine::MoeEntity*>(static_cast<engine::SceneNode*>(hit)->owner());
        if (owner != nullptr)
            classifyObject(*owner, *this);
    }
}

// MA 0x000c20c0 MAComponentRadar::CollectObjectiveBlips (assembly)
bool MAComponentRadar::collectObjectiveBlips() {
    bool found = false;
    refreshVehicle();                                            // inlined in the original
    if (m_vehicle == nullptr || m_vehicle->library() == nullptr) // +0x68
        return false;
    const MissionState& state = MissionState::get();
    const std::int32_t index = state.currentObjective(); // 0x00387ec8
    // OpenMA: an index past the ten records (AdvanceCurrent can leave 10)
    // reads none; the original reads past them.
    if (index < 0 || index >= MissionState::kObjectiveCount)
        return false;
    const MissionObjective& objective = state.objective(index);
    if (!objective.enabled || objective.complete)
        return false;
    for (const std::uint32_t uid : objective.objects) {
        engine::MoeEntity* entity = m_vehicle->library()->findInUidMap(uid); // MA 0x0006bf10
        if (entity == nullptr || !entity->isKindOf(class_ids::MACorporal()))
            continue;
        if (entity->uid() == m_vehicle->uid()) // +0x28
            continue;
        engine::SceneNode* node = corporalNode(entity);
        engine::SceneNode* vehicleNode = corporalNode(m_vehicle);
        if (node == nullptr || vehicleNode == nullptr)
            continue;
        const Vec3 position = node->worldPosition();      // MA 0x0004c900
        const Vec3 origin = vehicleNode->worldPosition(); // MA 0x0004c900
        const Vec3 offset{
            static_cast<float>(static_cast<X87>(position.x) - origin.x),
            static_cast<float>(static_cast<X87>(position.y) - origin.y),
            static_cast<float>(static_cast<X87>(position.z) - origin.z),
        };
        const X87 range = m_radarDistance;
        // `test ah, 0x41 / jnz`: within when the squared range is greater.
        if (range * range > offset.lengthSquared()) { // MA 0x00053e50
            found = true;
            projectBlip(position, m_styles[kObjective], kObjective);
        }
    }
    return found;
}

// MA 0x000c1d90 MAComponentRadar::ClassifyObject (assembly)
bool MAComponentRadar::classifyObject(engine::MoeEntity& entity, MAComponentRadar& radar) {
    if (!entity.isKindOf(class_ids::MAEntity()) || !entity.isKindOf(class_ids::MACorporal()))
        return true;
    const Vec3 position = corporalPosition(&entity); // MA 0x000e7700
    const std::int32_t nation = nationOf(&entity);   // +0x90
    const bool notTheVehicle = &entity != radar.m_vehicle;
    MAMover* mover = asMover(&entity);
    if (mover == nullptr) // MAMover (0x00388b2c)
        return true;
    // A mover cloaked by its null signature (defence on, type 2) whose
    // cloak's alpha is at or below 0.25 (ordered) is not shown.
    if ((mover->moverFlags() & mover_flag::DefenseOn) != 0 &&
        mover->defenseType() == defense_type::NullSignature && mover->cloakAlpha() <= kCloakedAlpha)
        return true;
    if (!notTheVehicle)
        return true;
    const bool isMech = entity.isKindOf(class_ids::MAMech());
    const BlipStyle* style = nullptr;
    std::int32_t category = 0;
    engine::MoeEntity* parent = entity.parent(); // +0x08
    if (GameOptions::get().isMultiplayer() && isMech && parent != nullptr &&
        parent->isExactly(class_ids::MAPlayer())) { // +0x84; MA 0x0006d670
        // A player's 'Mech in a network game.
        if (static_cast<MAMech&>(entity).mechType() == kMechType16)
            return true;
        const bool freeForAll = mp_game_type::isFreeForAll(pending::CD1Net_GameType()); // MA 0x000fe0c0
        style = &radar.m_styles[kEnemyMech];
        category = kEnemyMech;
        // A team mate keeps the enemy category with the friendly style.
        if (!freeForAll && nationOf(radar.m_vehicle) == nation)
            style = &radar.m_styles[kFriendlyMech];
    } else {
        const bool friendly = nation == kAllNations || nation == kNeutralNation ||
                              (radar.m_vehicle != nullptr && nationOf(radar.m_vehicle) == nation);
        const MACorporal* corporal = asCorporal(&entity);
        const bool armed = corporal != nullptr && corporal->weaponLoadoutUid() != 0; // +0xb8
        const bool isFlyer = entity.isKindOf(engine::classId("MAFlyer"));            // 0x00388b84
        const bool isPerson = entity.isKindOf(engine::classId("MAPerson"));          // 0x00388b78
        if (friendly) {
            if (isFlyer) {
                style = &radar.m_styles[kFriendlyFlyer];
                category = kFriendlyFlyer;
            } else if (isMech && static_cast<MAMech&>(entity).mechType() != kMechType15) {
                if (static_cast<MAMech&>(entity).mechType() == kMechType16)
                    return true;
                style = &radar.m_styles[kFriendlyMech];
                category = kFriendlyMech;
            } else {
                if (!armed || isPerson)
                    return true;
                style = &radar.m_styles[kFriendlyArmed];
                category = kFriendlyArmed;
            }
        } else {
            // An enemy shows only while its brain (MAMover slot 42) is
            // alerted (+0x84).
            MAAIBrain* brain = mover->brain();
            if (brain == nullptr || !brain->m_awake)
                return true;
            if (isFlyer) {
                style = &radar.m_styles[kEnemyFlyer];
                category = kEnemyFlyer;
            } else if (isMech && static_cast<MAMech&>(entity).mechType() != kMechType15) {
                style = &radar.m_styles[kEnemyMech];
                category = kEnemyMech;
            } else {
                if (!armed || isPerson)
                    return true;
                style = &radar.m_styles[kEnemyArmed];
                category = kEnemyArmed;
            }
        }
    }
    radar.projectBlip(position, *style, category);
    return true;
}

// MA 0x000c1c50 MAComponentRadar::ProjectBlip (assembly)
void MAComponentRadar::projectBlip(const Vec3& position, const BlipStyle& style, std::int32_t category) {
    if (m_vehicle == nullptr)
        return;
    const engine::GoGuiRect r = viewport();
    const std::int32_t side = r.width < r.height ? r.width : r.height;
    const auto half = static_cast<float>(static_cast<X87>(side) * static_cast<X87>(kHalf));
    const Vec3 origin = corporalPosition(m_vehicle); // MA 0x000e7700
    const X87 dz = static_cast<X87>(position.z) - origin.z;
    const auto dzRounded = static_cast<float>(dz); // FST into the argument's slot
    const X87 dy = static_cast<X87>(position.y) - origin.y;
    const X87 dx = static_cast<X87>(position.x) - origin.x;
    const X87 range = m_radarDistance;
    const X87 squared = (dx * dx + dy * dy) + dz * dz;
    // `test ah, 0x41 / jnp`: outside when the squared range is less or
    // equal (a NaN is inside).
    if (range * range <= squared)
        return;
    const X87 inverse = static_cast<X87>(1.0f) / range;
    Blip blip;
    blip.x = static_cast<float>(inverse * (static_cast<X87>(origin.x) - position.x) * half);
    blip.y = static_cast<float>(inverse * static_cast<X87>(dzRounded) * half);
    blip.style = style; // MA 0x000bfc10
    blip.category = category;
    m_blips.push_back(blip); // MA 0x000c1c10
}

// MA 0x000bf6a0 (assembly)
bool MAComponentRadar::placeBlip(const Blip& blip, float centreX, float centreY, float angle,
                                 engine::GoGuiRect* out) const {
    engine::Movie* movie = blip.style.movie;
    std::int32_t height;
    if (movie != nullptr && blip.style.useSpriteSize) {
        out->width = movie->width(); // slot 15
        height = movie->height();    // slot 16
    } else {
        out->width = blip.style.size;
        height = blip.style.size;
    }
    out->height = height;
    const auto halfWidth = static_cast<float>(static_cast<X87>(out->width) * static_cast<X87>(kHalf));
    const auto halfHeight = static_cast<float>(static_cast<X87>(out->height) * static_cast<X87>(kHalf));
    float x;
    X87 y;
    if (m_viewAligned) {
        float s = 0.0f;
        float c = 0.0f;
        math::sinCos(-angle, &s, &c); // MA 0x001f5a80
        x = static_cast<float>(static_cast<X87>(blip.x) * c - static_cast<X87>(blip.y) * s);
        y = static_cast<X87>(blip.x) * s + static_cast<X87>(blip.y) * c;
    } else {
        x = blip.x;
        y = blip.y;
    }
    out->x = ftol32(static_cast<X87>(x) - halfWidth + centreX);  // MA 0x001d0a50
    out->y = ftol32(y - static_cast<X87>(halfHeight) + centreY); // MA 0x001d0a50
    return true;
}

// MA 0x000bfee0 MAComponentRadar::Render (assembly)
bool MAComponentRadar::render() {
    if (!MAComponent::render())
        return false;
    // The editor's handles show the animation too.
    const bool animate = m_showAnimation || formShowsOutlines();
    const std::uint32_t now = gameTimeMs();
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    const engine::GoGuiRect r = viewport();
    const engine::Point2 centre{static_cast<float>(r.width / 2 + r.x),
                                static_cast<float>(r.height / 2 + r.y)};
    const std::int32_t side = r.width < r.height ? r.width : r.height;
    const auto radius = static_cast<float>(static_cast<X87>(side) * static_cast<X87>(kHalf));
    if (animate) {
        sprites->drawCircle(centre, ftol32(radius), {0xff, 0xff, 0xff, 0xff}); // MA 0x00048e00
        if (m_refreshMs != 0) {
            // The sweep: a full turn per refresh, from the top clockwise.
            const auto sweep = static_cast<float>(static_cast<X87>(now - m_lastRefreshMs) *
                                                  static_cast<X87>(kTwoPi) / static_cast<X87>(m_refreshMs));
            float s = 0.0f;
            float c = 0.0f;
            math::sinCos(sweep, &s, &c); // MA 0x001f5a80
            const engine::Point2 end{
                static_cast<float>(static_cast<X87>(centre.x) + static_cast<X87>(s) * radius),
                static_cast<float>(static_cast<X87>(centre.y) + -(static_cast<X87>(c) * radius)),
            };
            sprites->drawLine(centre, end, {0xff, 0xff, 0xff, 0xff}); // MA 0x00048470
        }
    }
    // The vehicle (+0x180 in the original; see the class comment).
    engine::MoeEntity* vehicle = nullptr;
    if (GameOptions::get().game() != nullptr) { // MA 0x000e5620, +0x124
        if (MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId))) // MA 0x000d2e70
            vehicle = player->vehicle();                                                 // MA 0x000d2880
    }
    if (vehicle == nullptr)
        return true;
    // MA 0x000e5e30 (called twice): the body's heading (+0x74, degrees).
    // OpenMA: no body (or not a corporal) reads heading 0.
    const MACorporal* corporal = asCorporal(vehicle);
    const engine::MoePhysicsBody* body = corporal != nullptr ? corporal->physicsBody() : nullptr;
    const X87 bodyHeading = body != nullptr ? static_cast<X87>(body->state().heading) : 0.0;
    auto heading = static_cast<float>(bodyHeading * kDegToRad);
    if (vehicle->isKindOf(class_ids::MAMech())) {
        if (static_cast<MAMech&>(*vehicle).torsoNode() != nullptr) // +0x4b0
            heading = static_cast<float>(static_cast<MAMech&>(*vehicle).torsoTwist() * kDegToRad +
                                         static_cast<X87>(heading) + static_cast<X87>(kPi)); // MA 0x000f09f0
        else if (static_cast<MAMech&>(*vehicle).mechType() == kMechType16)                   // +0x4bc
            heading = static_cast<float>(static_cast<X87>(heading) + static_cast<X87>(kPi));
    }
    if (animate) {
        // The view cone: two lines at the base angle -/+ pi/8.
        const float base = m_viewAligned ? 0.0f : heading;
        for (const X87 edge : {-static_cast<X87>(kPiOver8), static_cast<X87>(kPiOver8)}) {
            float s = 0.0f;
            float c = 0.0f;
            math::sinCos(static_cast<float>(static_cast<X87>(base) + edge), &s, &c); // MA 0x001f5a80
            const X87 down = -(static_cast<X87>(c) * radius);
            const engine::Point2 end{
                static_cast<float>(static_cast<X87>(s) * radius + static_cast<X87>(centre.x)),
                static_cast<float>(down + static_cast<X87>(centre.y)),
            };
            sprites->drawLine(centre, end, {0x00, 0xff, 0xff, 0xff}); // MA 0x00048470
        }
    }
    // The blips fade from 128 at the refresh to 0 at the next (the low byte
    // of ftol).
    const X87 faded = static_cast<X87>(kAlphaScale) - static_cast<X87>(now - m_lastRefreshMs) *
                                                          static_cast<X87>(kAlphaScale) /
                                                          static_cast<X87>(m_refreshMs);
    const auto alpha = static_cast<std::uint8_t>(ftol32(faded)); // MA 0x001d0a50
    for (const Blip& blip : m_blips) {
        const Rgba8 colour = {blip.style.colour[0], blip.style.colour[1], blip.style.colour[2], alpha};
        engine::GoGuiRect place;
        if (!placeBlip(blip, centre.x, centre.y, heading, &place))
            continue;
        if (engine::Movie* movie = blip.style.movie) {
            movie->setRect(place.x, place.y, place.width, place.height); // slot 12
            movie->setColor(colour);                                     // slot 14
            movie->draw();                                               // slot 22
        } else {
            sprites->drawRect(rectInts(place).data(), colour, nullptr); // MA 0x00047a20
        }
    }
    return true;
}

// MA 0x000bf4d0
void MAComponentRadar::refreshVehicle() {
    m_vehicle = nullptr;
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return;
    if (MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId))) // MA 0x000d2e70
        m_vehicle = player->vehicle();                                               // MA 0x000d2880
}

} // namespace ma::game
