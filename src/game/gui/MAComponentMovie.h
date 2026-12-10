#pragma once

// MAComponentMovie (RuntimeClass, parent MAComponent; vtable 0x2f11b0, 22
// slots, 0xc0 bytes, descriptor 0x34aea0; frontend map 8.2: "Movie
// Component"): a movie from a .mgv descriptor (a Bink movie or a sprite
// sequence, gameobj map 13), updated in Update and drawn into the viewport
// while it plays, tinted by a colour with an alpha (the low byte of
// MovieAlpha) and a blending mode, optionally only while its parent is in
// a given state. Its "Target" name is what MAActionMovie plays a movie in
// (App::PlayMovieInComponent, MA 0x00015070, unit G01: it sets the path and
// calls Release and Initialize). MAComponentCycleSelectionMovie and
// MAComponentMsnMovie derive from it.
//
// Frame rate (PLAN 4.11): the movie advances in Update (game frames; a Bink
// movie keeps its own clock) and is drawn in Render (drawn frames).

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class MovieBase;
}

namespace ma::game {

class MAComponentMovie : public MAComponent {
public:
    // MA 0x00088150 MAComponentMovie::ctor: MAComponent's; no movie, no path
    // and no target, colour 0x80 0x80 0x80 0xff, alpha 0x80, blending 2, any
    // parent state; DBNode flags |= 0x11.
    MAComponentMovie();
    // MA 0x00088230 MAComponentMovie::dtor, MA 0x00088310 (deleting). The
    // movie is freed by Release, not here (as the original).
    ~MAComponentMovie() override;

    // MA 0x000882b0 MAComponentMovie::Create (0xc0 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00383920).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00087cd0 MAComponentMovie::GetRuntimeClass (descriptor 0x34aea0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000886e0 MAComponentMovie::LoadProperties:
    // "Movie", "MovieColor", "MovieAlpha", "AdditiveBlend" (0 by default;
    // non-zero makes the blending 3 before "MovieBlending" is read with it as
    // the default), "MovieBlending", "ParentStateRequiredToShow", "Target";
    // then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x00088a40 MAComponentMovie::WriteAttributes (no
    // "AdditiveBlend").
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x00087f00 MAComponentMovie::Initialize: the base's;
    // with a path, the movie manager made and the descriptor loaded into
    // the movie; false when it does not load.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x00087ce0 MAComponentMovie::Release: releaseMovie,
    // then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x00087d50 MAComponentMovie::GetTypeName.
    const char* typeDescription() const override { return "Movie Component"; }
    // slot 13 (+0x34) MA 0x00088030 MAComponentMovie::Render (drawn frames):
    // true without drawing when the parent's state hides it; the editor
    // outline; a movie that plays and is not paused gets the viewport, the
    // colour with the alpha's low byte, the blending, and is drawn.
    bool render() override;
    // slot 14 (+0x38) MA 0x00087d20 MAComponentMovie::Update (game frames):
    // GoGuiComponent's, then the movie's Update.
    bool update() override;
    // slot 15 (+0x3c) MA 0x00087d60 MAComponentMovie::GetHelpText.
    const char* helpText() const override { return "A movie specified in an mgv file (usually a bink)."; }

    // MA 0x00087ce0's body (also MAComponentSprite's Release): the movie
    // unloaded (its slot 2) and deleted (slot 0), then none.
    static void releaseMovie(engine::MovieBase*& movie);
    // MA 0x00087f50: "Visible Only When Parent Component State" allows
    // drawing (MAComponent::parentStateAllows with +0xbc).
    bool parentStateShows() const;

    engine::MovieBase* movie() const { return m_movie; }
    const std::string& moviePath() const { return m_moviePath; }
    // The path App::PlayMovieInComponent gives before Release and Initialize.
    void setMoviePath(const std::string& path) { m_moviePath = path; }
    const std::string& target() const { return m_target; }
    const Rgba8& colour() const { return m_colour; }
    std::int32_t alpha() const { return m_alpha; }
    std::int32_t blending() const { return m_blending; }
    std::int32_t parentStateRequired() const { return m_parentStateRequired; }

protected:
    engine::MovieBase* m_movie = nullptr;      // +0x94
    std::string m_moviePath;                   // +0x98 "Movie"
    std::string m_target;                      // +0xa4 "Target"
    Rgba8 m_colour = {0x80, 0x80, 0x80, 0xff}; // +0xb0 "MovieColor"
    std::int32_t m_alpha = 0x80;               // +0xb4 "MovieAlpha" (0-128)
    std::int32_t m_blending = 2;               // +0xb8 "MovieBlending"
    std::int32_t m_parentStateRequired = 0;    // +0xbc "ParentStateRequiredToShow"
};

} // namespace ma::game
