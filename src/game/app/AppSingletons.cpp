#include "game/app/AppSingletons.h"

#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/camera/LoadLog.h"
#include "game/world/World.h"

#include <cstring>
#include <memory>
#include <string>

namespace ma::game {

namespace {

std::unique_ptr<LoadLog> g_loadLog; // 0x00352484
ControllerPicture g_picture;        // 0x00352434

} // namespace

// MA 0x00011890 (named MissionTextFile::Get)
LoadLog* missionTextFile() {
    if (g_loadLog == nullptr)
        g_loadLog = std::make_unique<LoadLog>(); // MA 0x000ddc10 (0x160 bytes)
    return g_loadLog.get();
}

void resetMissionTextFile() {
    g_loadLog.reset();
}

// MA 0x00011290 (unnamed; OpenMA: ControllerPicture::Load)
bool ControllerPicture::load(std::string_view path) {
    m_color[0] = m_color[1] = m_color[2] = m_color[3] = 0x60;
    m_color2[0] = m_color2[1] = m_color2[2] = m_color2[3] = 0x90;
    m_source[0] = m_source[1] = m_source[2] = m_source[3] = 0;
    m_destination[0] = 0;
    m_destination[1] = 0;
    m_destination[2] = 640;
    m_destination[3] = 480;
    m_writer = World::get().textWriter();
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    const std::string name(path);
    if (!renderer->findTexture(name.c_str(), &m_texture)) // slot 16 (+0x40)
        return false;
    m_texture->getSize(&m_source[2], &m_source[3]); // slot 3 (+0x0c)
    m_loaded = true;
    return true;
}

// MA 0x00011330 (unnamed; OpenMA: ControllerPicture::Draw)
bool ControllerPicture::draw(const void* /*unused*/) {
    engine::Sprite2DMgr* batch = engine::Sprite2DMgr::get();
    if (m_texture != nullptr) {
        // The colour is the four bytes +0x1..+0x4 in order (MA 0x00011240 copies
        // one such colour; here the copy is the array's).
        std::uint32_t color = 0;
        std::memcpy(&color, m_color, sizeof color);
        batch->drawTexture(m_texture, m_source, m_destination, color, 1); // MA 0x00048d00
    }
    return true;
}

// MA 0x00011270 (unnamed; OpenMA: ControllerPicture::Release)
void ControllerPicture::release() {
    m_loaded = false;
    if (m_texture != nullptr) {
        m_texture->release(); // slot 10 (+0x28)
        m_texture = nullptr;
    }
}

// MA 0x000111b0 (unnamed)
bool ControllerPicture::shutdown() {
    release();
    return true;
}

ControllerPicture& ControllerPicture::instance() {
    return g_picture;
}

// MA 0x00234190 StaticInit_Object_352434: MA 0x00011260 on the global.
// OpenMA: a texture still held from before a soft relaunch is released first
// (the original's process ends with the relaunch).
void ControllerPicture::construct() {
    g_picture.release();
    g_picture = ControllerPicture();
}

} // namespace ma::game
