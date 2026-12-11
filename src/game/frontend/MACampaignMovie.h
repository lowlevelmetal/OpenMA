#pragma once

// MACampaignMovie (RuntimeClass, parent MAGoGuiDispatch; vtable 0x2f2e90,
// 27 slots, 0x54 bytes, descriptor 0x34b190; frontend map 5): a campaign
// cut-scene, Movie\<name>\<name>.mgv for the file the campaign manager
// names (0x00383ed8), full screen, then back to MACampaignManager. Any of
// A, Back, B or Start let go ends it.

#include "game/frontend/MAGoGuiDispatch.h"

#include <memory>
#include <string>
#include <string_view>

namespace ma::engine {
class Movie;
} // namespace ma::engine

namespace ma::game {

class MACampaignMovie : public MAGoGuiDispatch {
public:
    // MA 0x00097880 MACampaignMovie::ctor: no movie, not kept on the back
    // stack (+0x1d).
    MACampaignMovie();
    // MA 0x00097960 MACampaignMovie::dtor, MA 0x00097af0 (deleting): the
    // movie unloaded (slot 2) and deleted.
    ~MACampaignMovie() override;

    // MA 0x000978f0 MACampaignMovie::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00097870 MACampaignMovie::GetRuntimeClass (descriptor 0x34b190)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x00097b10 MACampaignMovie::Update: the movie placed on the
    // 640 x 480 screen (slot 12) and updated (slot 20); while it plays and
    // none of A, Back, B, Start is let go, MAGoGuiDispatch::Update. Else,
    // unless a mission is replayed, the mission select off ("mission_sel"
    // removed), the profile's ended count up and OnMissionEnd(false); the
    // front-end music resumed when paused; MACampaignManager.
    std::uint32_t update() override;
    // slot 7 MA 0x000978e0 MACampaignMovie::RenderUnderlay: the movie drawn
    // (slot 22).
    void renderUnderlay() override;
    // slot 8 MA 0x000978a0 MACampaignMovie::GetDescription.
    const char* description() const override { return "Campaign Movie - Do not use - MikeM"; }
    // slot 13 MA 0x000979d0 MACampaignMovie::Open: MAGoGuiDispatch::Open, the
    // front-end music paused while it plays, the movie's descriptor loaded
    // (MovieManager::LoadDescriptor) and played once.
    void open() override;
    // slot 14 MA 0x000978b0 MACampaignMovie::Close: MAGoGuiDispatch::Close,
    // the movie unloaded and deleted.
    void close() override;

    // 0x00383ed8: the movie's file name ("OpeningCinema.mgv").
    static const std::string& movieFile();
    static void setMovieFile(std::string_view file);
    // The descriptor's path: "Movie\<name>\<file>" (_splitpath's name).
    static std::string moviePath(std::string_view file);

    engine::Movie* movie() const { return m_movie; }

private:
    void releaseMovie();

    engine::Movie* m_movie = nullptr; // +0x50, owned
};

} // namespace ma::game
