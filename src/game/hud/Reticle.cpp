#include "game/hud/Reticle.h"

#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgTexture.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"
#include "engine/sprite/RenderHelper.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "engine/text/TextManager.h"
#include "engine/text/mgFont.h"
#include "game/entity/MACorporal.h"
#include "game/hud/G14Pending.h"
#include "game/mission/ResourceCache.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/world/World.h"

#include <bit>

namespace ma::game {

namespace pending = g14_pending;

namespace {

// The distance an unused carat slot holds (0x7e967699, about 1e38).
constexpr float kNoCaratDistance = std::bit_cast<float>(0x7e967699u);
constexpr float kNoDistance = -1.0f; // MA 0x002e8dc4: a lock marker's "distance"
constexpr float kHalf = 0.5f;        // MA 0x002e9e64
// The reticle's alpha while a weapon charges (MA 0x00198b30): (0.5 c + 0.25) * 128.
constexpr float kChargeAlphaScale = 0.5f;   // MA 0x00312180
constexpr float kChargeAlphaOffset = 0.25f; // MA 0x0031217c
constexpr float kAlphaRange = 128.0f;       // MA 0x002eb7c0
// The core's (MA 0x00198620): (c^2 (1 - 0.3) + 0.3) * 128.
constexpr float kCoreAlphaFloor = 0.3f; // MA 0x0031216c
// The health bar (MA 0x00198700): 25 x 5 pixels, its left edge 12.5 left of
// the point and its top 2.5 above it; green above 0.666, yellow above 0.333.
constexpr float kBarHalfWidth = 12.5f; // MA 0x00312178
constexpr float kBarRaise = 2.5f;      // MA 0x00311858
constexpr float kBarWidth = 25.0f;     // MA 0x002fd4d8
constexpr std::int32_t kBarWidthPixels = 0x19;
constexpr std::int32_t kBarHeight = 5;
constexpr float kBarHigh = std::bit_cast<float>(0x3f2a7efau); // 0.666f, MA 0x00312174
constexpr float kBarLow = std::bit_cast<float>(0x3eaa7efau);  // 0.333f, MA 0x00312170
// The flags 0x0034e178-0x0034e17b (all 1 in retail): the frame grown by one
// pixel, the frame, the second (subtractive) fill, the background.
constexpr bool kBarFrameGrown = true;
constexpr bool kBarFrame = true;
constexpr bool kBarSecondFill = true;
constexpr bool kBarBackground = true;
// The names' colours (MA 0x00389680 friendly, 0x00389670 enemy: the
// writer's unused first float, then red, green, blue).
constexpr std::array<float, 4> kFriendlyNameColor = {1.0f, 0.0f, 0.4f, 1.0f};
constexpr std::array<float, 4> kEnemyNameColor = {1.0f, 1.0f, 0.15f, 0.1f};
constexpr std::int32_t kNameWrapWidth = 0x280;

constexpr const char* kCaratNode = "\\Sprites\\Objectives\\Carat\\OBJ_carat.node"; // 0x312140
constexpr const char* kCrosshairNode =
    "\\Models\\Targeting\\Crosshair_general\\3D_crosshair_general.node";           // 0x312100
constexpr const char* kNameFont = "\\Fonts\\English\\ArialUnicodeMSBold14.mgFont"; // 0x2f0b04
constexpr std::uint32_t kMarkerColor = 0x60ff0000; // the unused colour argument (MA 0x001985c0, 0x001985f0)

// MA 0x0038966e: the health bars' gate (OpenMA: tests can open it).
bool g_healthBarsEnabled = false;
// MA 0x0038966c: with no lock marker counted, the base marker alone is drawn
// when it is set. Nothing writes it.
constexpr bool kDrawBaseMarker = false;

// The material state the shells and the cores get (MA 0x00198f20,
// 0x00199100): mask | 0x113 (shading, blend, filter, z write), bits with
// 0x412 cleared and 0x10d set (no shading, additive blend, point filter).
void setSpriteState(engine::mgMaterialBase& material) {
    engine::MaterialRenderState state = *material.renderState(); // slot 5
    state.mask |= 0x113u;
    state.bits = (state.bits & ~0x412u) | 0x10du;
    material.setRenderState(state); // slot 4
}

} // namespace

// MA 0x00197ff0 Reticle::Reticle
Reticle::Reticle() {
    m_caratDistances.fill(kNoCaratDistance);
    m_byte04 = true;
    m_shellGroup = 0;
    m_lockMarkerBase = 0;
    // The original makes the 0x38-byte singleton here when it is missing
    // (RenderHelper::Get, MA 0x00011900, inlined).
    m_renderHelper = engine::RenderHelper::get();
}

// MA 0x001980e0 Reticle::`scalar deleting dtor', MA 0x00197d60 Reticle::Release
Reticle::~Reticle() {
    for (engine::mgMaterialBase*& shell : m_shells) {
        if (shell != nullptr) {
            shell->release(); // slot 14 (+0x38)
            shell = nullptr;
        }
    }
    for (engine::mgMaterialBase*& core : m_cores) {
        if (core != nullptr) {
            core->release();
            core = nullptr;
        }
    }
    for (engine::SceneNode*& marker : m_lockMarkers) {
        if (marker != nullptr) {
            marker->destroyTree(); // slot 4 (+0x10)
            marker = nullptr;
        }
    }
    for (std::size_t i = 0; i < m_carats.size(); ++i) {
        if (m_carats[i] != nullptr) {
            m_carats[i]->destroyTree();
            m_carats[i] = nullptr;
            m_caratDistances[i] = kNoCaratDistance;
        }
    }
    // MA 0x0007b380: the writer's font released (its destructor).
}

// MA 0x001992b0 Reticle::LoadResources
void Reticle::loadResources(engine::MoeEntity* vehicle) {
    pending::StreamIO_EnableOpenLog(false);
    MACorporal* corporal = asCorporal(vehicle);
    if (corporal != nullptr && corporal->weaponLoadout() != nullptr) { // +0xbc
        loadShells(corporal->weaponLoadout());
        loadCores();
        loadLockMarkers();
        loadFont();
    }
    loadObjectiveCarats();
    pending::StreamIO_EnableOpenLog(true);
}

// MA 0x00198f20 Reticle::LoadShells. Groups 3 and 4 have no shell. The
// texture gets a reference of its own while the material is made, released
// after. OpenMA: no renderer (tests), no shells; a renderer that made no
// material leaves the slot empty.
void Reticle::loadShells(engine::MoeEntity* loadout) {
    // MA 0x00033620 Renderer::Get (OpenMA: the renderer as it is, none made).
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::current();
    for (std::int32_t group = 0; group < 6; ++group) {
        std::int32_t slot = group;
        if (group >= 3) {
            if (group != 5)
                continue;
            slot = 3;
        }
        engine::MoeEntity* weaponGroup = asWeaponLoadout(loadout)->findGroup(group);
        const std::int32_t classIndex =
            weaponGroup != nullptr ? asWpnGrp(weaponGroup)->barrelClassName() : -1; // +0x9c
        const std::string name = shellTextureName(classIndex);
        if (name.empty() || renderer == nullptr)
            continue;
        engine::mgTexture* texture = nullptr;
        renderer->findTexture(name.c_str(), &texture); // slot 16 (+0x40), the answer not checked
        if (texture == nullptr)
            continue;
        texture->addRef(); // slot 9 (+0x24)
        engine::mgMaterialBase*& shell = m_shells[static_cast<std::size_t>(slot)];
        if (shell != nullptr) {
            shell->release(); // slot 14
            shell = nullptr;
        }
        renderer->createMaterial(1, &shell); // slot 13 (+0x34): BASE
        if (shell != nullptr) {
            shell->setTexture(engine::MaterialTextureBinding{texture, true}); // slot 15 (+0x3c)
            setSpriteState(*shell);
        }
        texture->release(); // slot 10 (+0x28)
    }
}

// MA 0x00199100 Reticle::LoadCores: as the shells, the texture flag clear and
// no extra reference. OpenMA: as loadShells.
void Reticle::loadCores() {
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::current(); // MA 0x00033620 (none made)
    for (std::int32_t i = 0; i < kCoreCount; ++i) {
        const std::string name = coreTextureName(i);
        if (name.empty() || renderer == nullptr)
            continue;
        engine::mgTexture* texture = nullptr;
        if (!renderer->findTexture(name.c_str(), &texture) || texture == nullptr) // slot 16
            continue;
        engine::mgMaterialBase*& core = m_cores[static_cast<std::size_t>(i)];
        if (core != nullptr) {
            core->release();
            core = nullptr;
        }
        renderer->createMaterial(1, &core); // slot 13
        if (core != nullptr) {
            core->setTexture(engine::MaterialTextureBinding{texture, false}); // slot 15
            setSpriteState(*core);
        }
        texture->release(); // slot 10
    }
}

// MA 0x001985c0 Reticle::LoadLockMarkers
void Reticle::loadLockMarkers() {
    for (std::int32_t i = 0; i < kLockMarkerCount; ++i)
        loadMarkerNode(kMarkerColor, i, false);
}

// MA 0x001985f0 Reticle::LoadObjectiveCarats
void Reticle::loadObjectiveCarats() {
    for (std::int32_t i = 0; i < kCaratCount; ++i)
        loadMarkerNode(kMarkerColor, i, true);
}

// MA 0x00198100 Reticle::LoadMarkerNode. The World's renderer (+0x28, MA
// 0x000c6eb0) is read and not used. OpenMA: no resource cache (tests), no
// node.
bool Reticle::loadMarkerNode(std::uint32_t /*color*/, std::int32_t index, bool carat) {
    World& world = World::get();
    m_scene = world.sceneMgr(); // MA 0x0002fba0
    (void)world.renderer();
    const char* path = carat ? kCaratNode : kCrosshairNode;
    ResourceCache* cache = world.resourceCache(); // World +0x58
    if (cache == nullptr)
        return false;
    cache->preloadNodeByPath(path);                         // MA 0x000fced0
    engine::SceneNode* node = cache->instantiateNode(path); // MA 0x000fc7e0
    if (node == nullptr)
        return false;
    if (carat)
        m_carats[static_cast<std::size_t>(index)] = node;
    else
        m_lockMarkers[static_cast<std::size_t>(index)] = node;
    node->setPosition(Vec3{0.0f, 0.0f, 0.0f}); // slot 12 (+0x30)
    Transform rotation;
    rotation.setEuler(0.0f, 0.0f, 0.0f); // MA 0x001f56c0 (SetEuler's twin)
    node->setRotation(rotation);         // slot 13 (+0x34)
    node->setCastShadow(false);          // MA 0x0004c390
    node->setVisible(false, 1);          // MA 0x0004c180
    node->setCollidable(false, 1);       // MA 0x0004c1c0
    return true;
}

// MA 0x00198520 Reticle::LoadFont. The shadow colour is {128, 0, 0, 0} (the
// writer does not use the first float). OpenMA: no font manager (tests), no
// font.
void Reticle::loadFont() {
    engine::FontManager* fonts = World::get().fontManager(); // MA 0x0007b3e0 (the folded +0x30 getter)
    engine::mgFont* font = nullptr;
    if (fonts == nullptr || !fonts->loadFont(kNameFont, &font, false) || font == nullptr) // MA 0x0021cb90
        return;
    m_writer.setShadow(true);                            // MA 0x0007b490
    m_writer.setShadowColor({128.0f, 0.0f, 0.0f, 0.0f}); // MA 0x0007b420
    m_writer.setShadowOffset(1, 1);                      // MA 0x0007b450
    m_writer.setFont(font);                              // MA 0x0007b540
    font->release();                                     // slot 3 (+0x0c)
}

// MA 0x00197fc0 Reticle::SetShellGroup
void Reticle::setShellGroup(std::int32_t group) {
    if (group < 3)
        m_shellGroup = group < 0 ? 0 : group;
    else
        m_shellGroup = 3;
}

// MA 0x00197e40 Reticle::FindFarthestCarat. A NaN distance is never the
// largest.
std::int32_t Reticle::findFarthestCarat() const {
    float largest = kNoDistance;
    std::int32_t index = 0;
    if (m_caratDistances[0] > kNoDistance)
        largest = m_caratDistances[0];
    for (std::int32_t i = 1; i < kCaratCount; ++i) {
        if (largest < m_caratDistances[static_cast<std::size_t>(i)]) {
            largest = m_caratDistances[static_cast<std::size_t>(i)];
            index = i;
        }
    }
    return index;
}

// MA 0x00197f40 Reticle::PlaceMarker. The carat's distance is stored before
// the index is checked (OpenMA: only inside the array; the callers' indices
// are below 10).
bool Reticle::placeMarker(std::uint32_t index, const Vec3& position, const Transform& rotation,
                          float distance) {
    engine::SceneNode* node = nullptr;
    if (distance == kNoDistance) {
        index += m_lockMarkerBase;
        if (index < static_cast<std::uint32_t>(kLockMarkerCount))
            node = m_lockMarkers[index];
    } else {
        if (index < static_cast<std::uint32_t>(kCaratCount)) {
            m_caratDistances[index] = distance;
            node = m_carats[index];
        }
    }
    if (node == nullptr)
        return false;
    node->setPosition(position);   // slot 12 (+0x30)
    node->setRotation(rotation);   // slot 13 (+0x34)
    node->updateTransforms(false); // slot 29 (+0x74)
    return true;
}

// MA 0x00198b30 Reticle::Draw
bool Reticle::draw(const Vec2& point, const void* /*viewport*/, std::int32_t /*metric*/, float charge,
                   std::int32_t mode) {
    std::uint32_t color = kColorNormal;
    if (mode == ModeTargets)
        color = kColorTarget;
    else if (mode == ModeFriendly)
        color = kColorFriendly;
    if (charge < 1.0f) {
        const X87 alpha = (static_cast<X87>(kChargeAlphaScale) * charge + kChargeAlphaOffset) * kAlphaRange;
        color = (color & 0x00ffffffu) | (ftolU32(alpha) & 0xffu) << 24; // MA 0x001d0a50, the low byte
    }
    bool drawn = false;
    if (engine::mgMaterialBase* shell = m_shells[static_cast<std::size_t>(m_shellGroup)])
        drawn = drawSprite(point, shell, color);
    if (mode == ModeFriendly)
        return drawCore(point, ModeFriendly, charge) && drawn;
    return drawn;
}

// MA 0x00198620 Reticle::DrawCore. Mode 1 uses the target-acquired core in
// the normal colour, mode 2 the same core in red, mode 3 the friendly core in
// blue, any other the null core. The alpha factor 1 - 0.3 is a static float
// (MA 0x00389694) set on first use.
bool Reticle::drawCore(const Vec2& point, std::int32_t mode, float charge) {
    std::uint32_t color = kColorNormal;
    std::int32_t index = 0;
    if (mode == ModeEnemy) {
        index = 1;
    } else if (mode == ModeTargets) {
        color = kColorTarget;
        index = 1;
    } else if (mode == ModeFriendly) {
        color = kColorFriendly;
        index = 2;
    }
    if (charge < 1.0f) {
        static const auto kFactor = static_cast<float>(1.0 - static_cast<X87>(kCoreAlphaFloor));
        const X87 alpha = ((static_cast<X87>(charge) * charge) * kFactor + kCoreAlphaFloor) * kAlphaRange;
        color = (color & 0x00ffffffu) | (ftolU32(alpha) & 0xffu) << 24;
    }
    engine::mgMaterialBase* core = m_cores[static_cast<std::size_t>(index)];
    if (core == nullptr)
        return false;
    return drawSprite(point, core, color);
}

// MA 0x001981e0 Reticle::DrawSprite. OpenMA: no sprite batch (no renderer),
// nothing drawn.
bool Reticle::drawSprite(const Vec2& point, engine::mgMaterialBase* material, std::uint32_t color) {
    engine::Sprite2DMgr* batch = engine::Sprite2DMgr::get(); // MA 0x000111d0
    engine::mgTexture* texture = nullptr;
    std::int32_t width = 1;
    std::int32_t height = 1;
    if (material->texture(0, &texture)) {         // slot 11 (+0x2c)
        if (!texture->getSize(&width, &height)) { // slot 3 (+0x0c)
            height = 1;
            width = 1;
        }
    }
    if (texture != nullptr) {
        texture->release(); // slot 10 (+0x28)
        texture = nullptr;
    }
    std::int32_t rect[4];
    rect[0] = ftol32(static_cast<X87>(point.x) - static_cast<X87>(width) * kHalf);
    rect[1] = ftol32(static_cast<X87>(point.y) - static_cast<X87>(height) * kHalf);
    rect[2] = width;
    rect[3] = height;
    if (batch == nullptr)
        return false;
    return batch->drawImage(material, 0.0f, 0.0f, 1.0f, 1.0f, rect, color); // MA 0x00048c40
}

// MA 0x001982d0 Reticle::DrawTargetName. The name is laid out 640 wide and
// drawn centred on the point's x with its bottom at the point's y (the y
// rounded to float before the conversion, the x not).
bool Reticle::drawTargetName(const Vec2& point, std::u16string_view name, bool friendly) {
    // OpenMA: an empty name is the original's null pointer.
    if (name.empty())
        return false;
    std::int32_t width = 0;
    std::int32_t height = 0;
    m_writer.setColor(friendly ? kFriendlyNameColor : kEnemyNameColor);        // MA 0x0007b3f0
    if (!engine::measureText(&width, &height, kNameWrapWidth, m_writer, name)) // MA 0x0007ac70
        return false;
    const X87 left = static_cast<X87>(point.x) - static_cast<X87>(width) * kHalf;
    const auto top = static_cast<float>(static_cast<X87>(point.y) - static_cast<X87>(height));
    const engine::TextRect clip{0, 0, width, height};
    engine::TextRect box;
    box.x = ftol32(left);
    box.y = ftol32(top);
    box.w = width;
    box.h = height;
    engine::drawText(box, clip, m_writer, name); // MA 0x0007ae90
    return true;
}

// MA 0x00198700 Reticle::DrawHealthBar. The fill is `fraction` of 25 pixels
// wide, drawn with a solid material (additive) and then again (subtractive)
// over a grey background, in a black frame. OpenMA: no renderer, no
// material: the rectangles are drawn without one.
bool Reticle::drawHealthBar(const Vec2& point, float fraction) {
    if (!g_healthBarsEnabled)
        return true;
    engine::Sprite2DMgr* batch = engine::Sprite2DMgr::get(); // MA 0x000111d0
    bool drawn = false;
    if (batch == nullptr)
        return drawn;
    // The colours (static bytes 0x0038969c-0x003896bb, built on first use).
    static constexpr engine::ColorBytes kBackground = {0x20, 0x20, 0x20, 0x60}; // 0x3896b8
    static constexpr engine::ColorBytes kHigh = {0x00, 0x40, 0x00, 0x60};       // 0x3896b4
    static constexpr engine::ColorBytes kMiddle = {0x00, 0x30, 0x30, 0x60};     // 0x3896b0
    static constexpr engine::ColorBytes kLow = {0x00, 0x00, 0x60, 0x60};        // 0x3896ac
    static constexpr engine::ColorBytes kHigh2 = {0x40, 0x00, 0x40, 0x60};      // 0x3896a8
    static constexpr engine::ColorBytes kMiddle2 = {0x30, 0x00, 0x00, 0x60};    // 0x3896a4
    static constexpr engine::ColorBytes kLow2 = {0x60, 0x60, 0x00, 0x60};       // 0x3896a0
    static constexpr engine::ColorBytes kFrame = {0x00, 0x00, 0x00, 0x60};      // 0x38969c

    std::int32_t fill[4];
    fill[0] = ftol32(static_cast<X87>(point.x) - kBarHalfWidth);
    fill[1] = ftol32(static_cast<X87>(point.y) - kBarRaise);
    fill[2] = ftol32(static_cast<X87>(fraction) * kBarWidth);
    fill[3] = kBarHeight;
    engine::mgMaterialBase* material = nullptr;
    if (engine::mgD3DRenderer* renderer = World::get().renderer()) { // MA 0x000c6eb0 (World +0x28)
        renderer->createMaterial(0, &material);                      // slot 13: SOLID
        if (material != nullptr) {
            engine::MaterialRenderState state;
            state.construct();   // MA 0x0003d530
            state.setDefaults(); // MA 0x0003d550
            state.mask |= 0x103u;
            state.bits = (state.bits & ~0x412u) | 0xdu;
            material->setRenderState(state); // slot 4
        }
    }
    std::int32_t back[4];
    back[0] = ftol32(static_cast<X87>(point.x) - kBarHalfWidth);
    back[1] = ftol32(static_cast<X87>(point.y) - kBarRaise);
    back[2] = kBarWidthPixels;
    back[3] = kBarHeight;
    if (kBarBackground)
        drawn = batch->drawRect(back, kBackground, material); // MA 0x00047a20
    const engine::ColorBytes& first = fraction > kBarHigh ? kHigh : (fraction > kBarLow ? kMiddle : kLow);
    drawn = batch->drawRect(fill, first, material) || drawn;
    if (kBarSecondFill) {
        engine::MaterialRenderState state;
        state.construct();
        state.setDefaults();
        state.mask |= 0x103u;
        state.bits = (state.bits & ~0x40eu) | 0x11u;
        if (material != nullptr)
            material->setRenderState(state);
        const engine::ColorBytes& second =
            fraction > kBarHigh ? kHigh2 : (fraction > kBarLow ? kMiddle2 : kLow2);
        drawn = batch->drawRect(fill, second, material) || drawn;
    }
    if (material != nullptr) {
        material->release(); // slot 14
        material = nullptr;
    }
    if (kBarFrame) {
        std::int32_t frame[4] = {back[0], back[1], back[2], back[3]};
        if (kBarFrameGrown) {
            frame[0] -= 1;
            frame[1] -= 1;
            frame[2] += 2;
            frame[3] += 2;
        }
        drawn = batch->drawFrame(frame, kFrame) || drawn; // MA 0x00048780
    }
    return drawn;
}

// MA 0x00198420 Reticle::DrawMarkers. Each node's render item (+0x160, slot
// 1) draws it at once; the lock markers with the renderer's mode 2 and test 2
// off (slots 24 and 25), restored after. OpenMA: a node without a render
// item is skipped.
void Reticle::drawMarkers(bool skip) {
    if (skip)
        return;
    auto drawNode = [](engine::SceneNode* node) {
        void* item = nullptr;
        node->getInterface(1, &item);
        if (item != nullptr)
            static_cast<engine::RenderItem*>(item)->render();
    };
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::current(); // MA 0x00033620 (none made)
    if (renderer != nullptr) {
        renderer->setRenderMode(2, false); // slot 24 (+0x60)
        renderer->enableTest(2, false);    // slot 25 (+0x64)
    }
    if (m_lockMarkerCount == 0 && kDrawBaseMarker) {
        if (engine::SceneNode* node = m_lockMarkers[m_lockMarkerBase])
            drawNode(node);
    } else {
        for (std::uint32_t i = 0; i < m_lockMarkerCount; ++i) {
            const std::uint32_t index = m_lockMarkerBase + i;
            if (index < static_cast<std::uint32_t>(kLockMarkerCount) && m_lockMarkers[index] != nullptr)
                drawNode(m_lockMarkers[index]);
        }
    }
    if (renderer != nullptr) {
        renderer->enableTest(2, true);
        renderer->setRenderMode(2, true);
    }
    for (std::uint32_t i = 0; i < m_caratCount; ++i) {
        if (m_carats[i] != nullptr)
            drawNode(m_carats[i]);
    }
}

// MA 0x00198bf0 Reticle::GetShellTextureName. The table (0x003896c0, 21
// strings, its destructor registered with atexit through MA 0x002382e0) is
// built on first use.
const std::string& Reticle::shellTextureName(std::int32_t classIndex) {
    static const std::array<std::string, 21> kNames = {
        "",
        "\\Sprites\\Targeting\\reticle shell\\shell_autocannon.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_crossbow.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_gaussrifle.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_javelin.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_laser.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_machinegun.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_ppc.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_pulselaser.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_warhammer.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_lava.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_autocannon64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_crossbow64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_gaussrifle64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_javelin64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_laser64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_machinegun64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_ppc64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_pulselaser64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_warhammer64.tif",
        "\\Sprites\\Targeting\\reticle shell\\shell_lava64.tif",
    };
    std::size_t index = 0;
    if (classIndex != -1 && classIndex >= 0 && classIndex < 10) {
        index = static_cast<std::size_t>(classIndex) + 1;
        if (PlayerList::countLocal() > 1) // MA 0x000d2ec0
            index = static_cast<std::size_t>(classIndex) + 11;
    }
    return kNames[index];
}

// MA 0x00198e20 Reticle::GetCoreTextureName (the table 0x003897c0, six
// strings, its destructor through MA 0x00238300).
const std::string& Reticle::coreTextureName(std::int32_t index) {
    static const std::array<std::string, 6> kNames = {
        "\\Sprites\\Targeting\\reticle core\\core_null.tif",
        "\\Sprites\\Targeting\\reticle core\\core_targetaquired.tif",
        "\\Sprites\\Targeting\\reticle core\\core_friendly.tif",
        "\\Sprites\\Targeting\\reticle core\\core_null64.tif",
        "\\Sprites\\Targeting\\reticle core\\core_targetaquired64.tif",
        "\\Sprites\\Targeting\\reticle core\\core_friendly64.tif",
    };
    std::size_t slot = 0;
    if (index >= 0 && index < 3) {
        slot = static_cast<std::size_t>(index);
        if (PlayerList::countLocal() > 1) // MA 0x000d2ec0
            slot = static_cast<std::size_t>(index) + 3;
    }
    return kNames[slot];
}

bool Reticle::healthBarsEnabled() {
    return g_healthBarsEnabled;
}

void Reticle::setHealthBarsEnabledForTests(bool on) {
    g_healthBarsEnabled = on;
}

} // namespace ma::game
