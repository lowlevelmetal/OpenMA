#pragma once

// Small objects of the App's translation unit: the load log's getter and the
// full-screen picture of the controller layout.

#include <cstdint>
#include <string_view>

namespace ma::engine {
class TextWriter;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class LoadLog;

// MA 0x00011890 (named MissionTextFile::Get): the load log singleton
// (0x00352484, 0x160 bytes, MA 0x000ddc10, unit G15's class), made on first
// use: it records the entities that do not activate during a level load.
LoadLog* missionTextFile();
// OpenMA: forgets it (the soft relaunch, tests).
void resetMissionTextFile();

// The picture of the controller's layout drawn over the game
// (Sprites\Load\controller_config.tif; the global 0x00352434, constructed by
// MA 0x00234190 StaticInit_Object_352434). App::DrawOverlayAndUpdatePause
// draws it while 0x0035240f is set, which nothing in retail does.
class ControllerPicture {
public:
    // MA 0x00011260 (unnamed): not loaded, no texture.
    ControllerPicture() = default;

    // MA 0x00011290 (unnamed; OpenMA: Load(path)): the colours 0x60 (+0x1)
    // and 0x90 (+0x5), the source rectangle empty and the destination 640x480,
    // the World's text writer (+0x30), the renderer's texture (FindTexture,
    // slot 16) and its size as the source rectangle's; loaded. False when the
    // texture is not found.
    bool load(std::string_view path);
    // MA 0x00011330 (unnamed; OpenMA: Draw): the texture over the screen in
    // the first colour (the argument is not used). True.
    bool draw(const void* unused);
    // MA 0x00011270 (unnamed; OpenMA: Release, the static object's atexit
    // routine 0x00237e00): not loaded, the texture released (its slot 10).
    void release();
    // MA 0x000111b0 (unnamed; App::Shutdown's): release, true.
    bool shutdown();
    // The loaded flag (+0x00), read through the folded getter MA 0x000240a0.
    bool loaded() const { return m_loaded; }

    // The global object.
    static ControllerPicture& instance();
    // MA 0x00234190 StaticInit_Object_352434 (slot 4): constructed again.
    static void construct();

private:
    bool m_loaded = false;                  // +0x00
    std::uint8_t m_color[4] = {};           // +0x01
    std::uint8_t m_color2[4] = {};          // +0x05
    std::int32_t m_source[4] = {};          // +0x0c
    std::int32_t m_destination[4] = {};     // +0x1c
    engine::mgTexture* m_texture = nullptr; // +0x2c
    engine::TextWriter* m_writer = nullptr; // +0x30
};

} // namespace ma::game
