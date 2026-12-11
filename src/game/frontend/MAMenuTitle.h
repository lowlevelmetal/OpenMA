#pragma once

// The title screens (frontend map 5 and 5.1):
//
// MAMenuTitle (RuntimeClass, parent MAGoGuiDispatch; vtable 0x2f20a0, 27
// slots, 0x58 bytes, descriptor 0x34af24): the intro movie
// Movie\MAIntro\MAIntro.mgv full screen while D:\Common.mgf is cached; when
// the movie ends, or a button is pressed when Common.mgf was cached already,
// MAMenuTitle2.
//
// MAMenuTitle2 (vtable 0x2f0ee0, 27 slots, 0x6c bytes, descriptor 0x34ae84):
// "Press START", Movie\Title\legalese.ggf with the loading bar (tab 5) and
// label (tab 4) while Common.mgf loads; it answers 0x1570a642 ("enter the
// front end", which the App's front-end loop handles) once START is pressed
// with Common.mgf cached at construction, or when its timeout (+0x60, 0.01 s
// from the last loading frame) runs out.
//
// MAMenuTitle2's slot 14 is MA 0x00084ac0 (MAGoGuiDispatch::Close), not
// overridden.

#include "game/frontend/MAGoGuiDispatch.h"

#include <bit>
#include <cstdint>
#include <memory>

namespace ma::engine {
class Movie;
} // namespace ma::engine

namespace ma::vfs {
class FileCache;
} // namespace ma::vfs

namespace ma::game {

// The archive the title screens wait for (0x0034ae9c -> "D:\Common.mgf").
inline constexpr const char* kCommonArchive = "D:\\Common.mgf";
// MAMenuTitle2's answer: enter the front end (restore the queued menus and
// open MAMenuMain).
inline constexpr std::uint32_t kCommandEnterFrontEnd = 0x1570a642u;

class MAMenuTitle : public MAGoGuiDispatch {
public:
    // MA 0x0008ffe0 MAMenuTitle::ctor: no movie, not kept on the back stack.
    MAMenuTitle();
    // MA 0x000901a0 MAMenuTitle::dtor, MA 0x00090210 (deleting): the movie
    // stopped and destroyed.
    ~MAMenuTitle() override;

    // MA 0x00090130 MAMenuTitle::Create (0x58 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x0008ffd0 MAMenuTitle::GetRuntimeClass (descriptor 0x34af24)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x000900b0 MAMenuTitle::Update: without a movie,
    // MAMenuTitle2; else the movie's update, then the forms
    // (GoGuiDispatch::Update) while it plays and no button skips it (a
    // button counts only when Common.mgf was cached at Open); otherwise the
    // movie's slot 6 and MAMenuTitle2.
    std::uint32_t update() override;
    // slot 7 MA 0x00090100 MAMenuTitle::RenderUnderlay: the movie full
    // screen (0, 0, 640, 480). Drawn frames.
    void renderUnderlay() override;
    // slot 8 MA 0x00090000 MAMenuTitle::GetDescription.
    const char* description() const override { return "Title/Legal Screen"; }
    // slot 13 MA 0x00090010 MAMenuTitle::Open: the intro movie loaded and
    // played, Common.mgf requested from the file cache (pinned) and whether
    // it is cached already noted; MAGoGuiDispatch::Open when the movie
    // loaded.
    void open() override;
    // slot 14 MA 0x00090080 MAMenuTitle::Close: the movie stopped and
    // destroyed, then MAGoGuiDispatch::Close.
    void close() override;

    engine::Movie* movie() const { return m_movie; }
    bool commonCached() const { return m_commonCached; }

private:
    engine::Movie* m_movie = nullptr; // +0x50, owned
    bool m_commonCached = false;      // +0x54
};

class MAMenuTitle2 : public MAGoGuiDispatch {
public:
    // The progress bar's range (MA 0x00087b30: 1000; the cache's percent
    // times 10.0f, 0x002e8548).
    static constexpr std::int32_t kProgressMax = 1000;
    static constexpr float kProgressScale = 10.0f;
    // The timeout's initial value (0x3c23d70a).
    static constexpr float kTimeout = std::bit_cast<float>(0x3c23d70au);

    // MA 0x000879b0 MAMenuTitle2::ctor: no form, bar or label, the timeout
    // 0.01 s, input locked, no attract mode, not kept on the back stack, the
    // World's file cache and whether Common.mgf is cached already.
    MAMenuTitle2();
    // MA 0x00087a50 MAMenuTitle2::dtor, MA 0x00087b10 (deleting): the form.
    ~MAMenuTitle2() override;

    // MA 0x00087ab0 MAMenuTitle2::Create (0x6c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000879a0 MAMenuTitle2::GetRuntimeClass (descriptor 0x34ae84)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x00087c10 MAMenuTitle2::Update (assembly read): while
    // Common.mgf was not cached at construction, the start time follows the
    // clock and the bar the cache's progress until it is cached (then the
    // bar and label hidden, the start time 0); afterwards any button
    // answers kCommandEnterFrontEnd. The timeout (clock - start > +0x60,
    // ordered) answers it too; else MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x00087a40 MAMenuTitle2::GetDescription.
    const char* description() const override { return "Title 'Press START' Screen"; }
    // slot 13 MA 0x00087b30 MAMenuTitle2::Open (assembly read): the form
    // loaded the first time, the bar (tab 5) and label (tab 4) found and
    // shown with the progress while Common.mgf loads (hidden otherwise),
    // MAGoGuiDispatch::Open, the start time (the clock as a float), the
    // first button focused.
    void open() override;

    engine::GoGuiForm* form() const { return m_form; }
    engine::GoGuiComponent* progressBar() const { return m_progressBar; }
    engine::GoGuiComponent* loadingLabel() const { return m_loadingLabel; }
    float timeout() const { return m_timeout; }
    void setTimeout(float seconds) { m_timeout = seconds; }
    float startTime() const { return m_startTime; }
    bool commonCached() const { return m_commonCached; }

private:
    engine::GoGuiForm* m_form = nullptr;              // +0x50, owned
    engine::GoGuiComponent* m_progressBar = nullptr;  // +0x54 (tab 5, a MAComponentHealth in the data)
    engine::GoGuiComponent* m_loadingLabel = nullptr; // +0x58 (tab 4, a MAComponentColorOverlay in the data)
    vfs::FileCache* m_fileCache = nullptr;            // +0x5c
    float m_timeout = kTimeout;                       // +0x60
    float m_startTime = 0.0f;                         // +0x64
    bool m_commonCached = false;                      // +0x68
};

} // namespace ma::game
