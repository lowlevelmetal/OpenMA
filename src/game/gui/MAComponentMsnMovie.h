#pragma once

// MAComponentMsnMovie (RuntimeClass, parent MAComponent; vtable 0x2f6330, 22
// slots, 0x98 bytes, descriptor 0x34ba28; frontend map 8.2: "Mission
// Specific Movie"): the briefing movie of the mission being briefed, whose
// descriptor (.mgv) the mission loader keeps in GameOptions (+0x3c). It
// derives from MAComponent, not MAComponentMovie, but shares that class's
// Release (MA 0x00087ce0) and Update (MA 0x00087d20) bodies; it has no
// attributes of its own (its slots 4 and 5, MA 0x000aa2b0 and MA 0x000aa2c0,
// are /OPT:ICF jumps to MAComponent's). No retail form holds it.
//
// Frame rate (PLAN 4.11): the movie advances in Update (game frames) and
// Render (drawn frames) only draws.

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class Movie;
}

namespace ma::game {

class MAComponentMsnMovie : public MAComponent {
public:
    // MA 0x000ade80 MAComponentMsnMovie::ctor (inlined in Create): MAComponent's;
    // DBNode flags |= 0x11; no movie.
    MAComponentMsnMovie();
    // MA 0x000ade00 MAComponentMsnMovie::dtor, MA 0x000adeb0 (deleting). The
    // movie is freed by Release, not here (as the original).
    ~MAComponentMsnMovie() override;

    // MA 0x000adf90 MAComponentMsnMovie::Create (0x98 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x0038457c).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000addf0 MAComponentMsnMovie::GetRuntimeClass (descriptor 0x34ba28)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 6 (+0x18) MA 0x000ae020 MAComponentMsnMovie::Initialize: the base's;
    // with a briefing movie named in GameOptions, the movie manager made and
    // the descriptor loaded; false when it does not load.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x00087ce0 MAComponentMovie::Release (shared): the
    // movie unloaded and deleted, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000ade20 MAComponentMsnMovie::GetTypeName.
    const char* typeDescription() const override { return "Mission Specific Movie"; }
    // slot 13 (+0x34) MA 0x000aded0 MAComponentMsnMovie::Render (drawn frames):
    // MAComponent's; the editor outline when the form shows its edit
    // handles; a movie that plays and is not paused gets the viewport and
    // is drawn (its colour and blending are left as they are).
    bool render() override;
    // slot 14 (+0x38) MA 0x00087d20 MAComponentMovie::Update (shared, game
    // frames): GoGuiComponent's, then the movie's Update.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000ade30 MAComponentMsnMovie::GetHelpText.
    const char* helpText() const override {
        return "Movie associated with current mission (movie file path is specified through mission wdf "
               "file).";
    }

    engine::Movie* movie() const { return m_movie; }

private:
    engine::Movie* m_movie = nullptr; // +0x94
};

} // namespace ma::game
