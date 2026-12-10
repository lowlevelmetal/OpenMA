#pragma once

// MAActionMovie (MoeClassInfo 0x0034d5d4, 0x8c bytes, vtables 0x0030e028,
// 0x0030e020 at +0x20, 0x0030e018 at +0x24; gameobj.md 13.3): plays a movie
// (an .mgv descriptor) inside the MAComponentMovie of the current screen
// whose target name matches, through the application's message 1
// (App::PlayMovieInComponent, MA 0x00015070, unit G01). The game keeps
// running. No retail level holds one.

#include "game/mission/actions/MAAction.h"

#include <string>

namespace ma::game {

class MAActionMovie : public MAAction {
public:
    // MA 0x0016d950 MAActionMovie::MAActionMovie: MAAction's, two empty
    // strings (the second from the literal 0x2e8393, ""), flag 0x8.
    MAActionMovie();
    // MA 0x0016da40 MAActionMovie::Create (0x8c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016daf0 (scalar deleting), MA 0x0016d9d0 (the destructor)
    ~MAActionMovie() override;
    // slot 4 (+0x10) MA 0x0016d840: "Action Movie".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016db10 MAActionMovie::CopyFrom: both strings
    // whatever keepIdentity says, then MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016d830 MAActionMovie::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016d920 MAActionMovie::Execute: with an
    // application (0x368618), its HandleMessage(1, movie, target), both as
    // `const char*`.
    void perform(engine::MoeEntity* source) override;

    // +0x20 slot 0: MA 0x0016dc20 MAActionMovie::SaveProperties (Movie,
    // Target; strings of the characters up to the first NUL, MA 0x0002bb70).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016dd50 MAActionMovie::LoadProperties (each string
    // up to its first NUL).
    bool loadProperties(const moe::PropertyBag& bag) override;

    const std::string& movie() const { return m_movie; }
    void setMovie(const std::string& path) { m_movie = path; }
    const std::string& target() const { return m_target; }
    void setTarget(const std::string& name) { m_target = name; }

protected:
    std::string m_movie;  // +0x74 Movie (an .mgv path)
    std::string m_target; // +0x80 Target (the component's name)
};

} // namespace ma::game
