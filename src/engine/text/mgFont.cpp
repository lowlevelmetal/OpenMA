#include "engine/text/mgFont.h"

#include "core/Log.h"
#include "engine/core/Memory.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "vfs/FileManager.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"

#include <optional>
#include <string>

namespace ma::engine {

namespace {
mem::Heap* g_fontHeap = nullptr; // 0x00383850
}

// MA 0x0007b570 mgFont::mgFont
mgFont::mgFont(ResourceCache* owner) : CachedResource(owner) {
    mem::createHeapOnce(g_fontHeap, 0x7fffffff, "Text\\mgFont");
}

// MA 0x0007b710 mgFont::~mgFont (and MA 0x0007bc80, the deleting destructor)
mgFont::~mgFont() {
    mgFont::unload();
}

// MA 0x0007c370
bool mgFont::loadResource(const char* name) {
    const std::string_view path = name != nullptr ? name : "";
    if (m_font.loaded())
        return false;
    const std::optional<vfs::path::Split> parts = vfs::path::split(path);
    const std::string dir = parts ? parts->dir : std::string();
    const std::string file = parts ? parts->file : std::string();
    vfs::FileManager* files = fileManager();
    vfs::CurrentDirectory* cwd = files != nullptr ? &files->currentDirectory() : nullptr;
    if (cwd != nullptr)
        cwd->push(dir);

    bool loaded = false;
    vfs::StreamIO stream;
    if (stream.open(files, file, vfs::StreamIO::kRead) && stream.file() != nullptr) {
        // MA 0x0007c260 mgFont::Load (fmt): the binary form, else the INI one.
        std::string error;
        fmt::Font font;
        if (font.load(stream.file()->readAll(), &error)) {
            m_font = std::move(font);
            // The page loop of MA 0x0007c060 (and MA 0x0007b760): each page by
            // name through the renderer's FindTexture (slot 16); the font owns
            // them only when 0x00383854 is set, which nothing does (it would
            // load them with LoadImageFile instead).
            loaded = true;
            m_ownsPages = false;
            m_pages.assign(m_font.pages().size(), nullptr);
            for (std::size_t i = 0; i < m_font.pages().size(); ++i) {
                mgD3DRenderer* renderer = nullptr;
                mgD3DRenderer::getChecked(&renderer);
                mgTexture* texture = nullptr;
                loaded = renderer != nullptr && renderer->findTexture(m_font.pages()[i].c_str(), &texture);
                m_pages[i] = texture;
            }
            if (!loaded)
                unload();
        } else {
            log::warn("text: {}: {}", path, error);
        }
    }
    if (cwd != nullptr)
        cwd->pop();
    return loaded;
}

// MA 0x0007b6a0
bool mgFont::unload() {
    if (!m_font.loaded())
        return true;
    for (mgTexture* texture : m_pages) {
        if (texture == nullptr)
            continue;
        if (!m_ownsPages)
            texture->release(); // slot 10
        else
            delete texture; // slot 0
    }
    m_pages.clear();
    m_font = fmt::Font{};
    m_ownsPages = false;
    return true;
}

// MA 0x0007b5f0
std::int32_t mgFont::lineHeight() const {
    if (!m_font.loaded())
        return 0;
    return static_cast<std::int16_t>(m_font.header().height);
}

mgTexture* mgFont::page(std::int32_t index) const {
    if (index < 0 || static_cast<std::size_t>(index) >= m_pages.size())
        return nullptr;
    return m_pages[static_cast<std::size_t>(index)];
}

void mgFont::setFont(fmt::Font font) {
    unload();
    m_font = std::move(font);
    m_pages.assign(m_font.pages().size(), nullptr);
}

} // namespace ma::engine
