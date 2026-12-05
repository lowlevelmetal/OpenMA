#pragma once

// Movie descriptors (.mgv, MovieManager): an engine INI file with a [movie]
// section (any case) whose `type` is `movie` (a Bink file, BinkMovie) or
// `sprite` (a sequence of PIC textures, SpriteMovie). The reader runs the
// original's key reads in the original's order; the Bink file and the frame
// textures are named, not opened. Format notes: docs/formats/mgv.md.
//
//   [Movie] Type = MOVIE, ImageType = YUV2, AudioType = 5.1, region = true,
//           localized = true, SrcPath = "D:\Movie", file = MAendCin.bik,
//           play = true, loop = false (also FrameRate, Rate, preload,
//           noskipframes)
//   [movie] type = sprite, Play, Loop, FrameRate = 10, size = 64,16,
//           file = "DOWNstatic.tif" (one line per frame, optional ",dx,dy")

#include "fmt/IniFile.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::fmt {

// MA 0x207490 MovieDesc::ParseAudioType: the number BinkMovie::Open turns
// into Bink sound tracks and speakers (MA 0x206eb0).
enum class MovieAudio : std::uint32_t {
    None = 0,
    Surround51 = 1,
    Surround41 = 2,
    Quad = 3,
    Stereo = 4,
    Mono = 5
};

struct SpriteFrame {
    std::string file; // the frame texture, as written
    std::int32_t dx = 0;
    std::int32_t dy = 0;
    int fields = 1; // how many of file, dx, dy the line gave (dx, dy are unset below 3)
};

struct MovieDesc {
    bool sprite = false;
    std::string typeKey; // as written ("MOVIE", "sprite")

    // Both kinds.
    bool loop = false;
    bool play = false;
    bool noSkipFrames = false;
    std::optional<float> frameRate; // FrameRate (fps); taken only when > 0
    std::optional<float> rateMs;    // Rate (ms per frame)
    // The frame period the loaders keep: 1/fps from FrameRate (when > 0),
    // then Rate * 0.001 over it; for sprites 1/15 s when neither is given,
    // for Bink movies 0 (Bink's own rate).
    float framePeriod = 0.0f;

    // Bink (MA 0x2078b0 BinkMovie::Load)
    std::string file;                   // `file`, " %s" (no quotes in the data)
    std::optional<std::string> srcPath; // SrcPath, quoted
    bool region = false;                // insert PAL\ or NTSC\ (by the display's refresh rate)
    bool localized = false;             // insert <language>\.
    std::string imageTypeKey;
    // MA 0x207310 MovieDesc::ParseImageType: the engine texture format index
    // (fmt::kEngineTextureFormats): YUV2 18 (the default), X8R8G8B8 7,
    // R6G5B5 8, R5G6B5 9, A8R8G8B8 6, R5G5B5A1 10, A4R4G4B4 11.
    std::uint32_t imageFormat = 18;
    std::string audioTypeKey;
    MovieAudio audio = MovieAudio::Stereo;
    bool preload = false;

    // Sprite (MA 0x208250 SpriteMovie::Load)
    std::vector<SpriteFrame> frames;
    std::optional<std::int32_t> width; // size = w,h
    std::optional<std::int32_t> height;

    // MA 0x207160 MovieDesc::BuildSourcePath: SrcPath (with a '\' added) +
    // the file's folder + "PAL\" or "NTSC\" (region) + "<language>\"
    // (localized) + the file's name and extension.
    std::string sourcePath(bool pal50Hz, std::string_view language) const;
};

// MA 0x2066b0 MovieDesc::Load: FindSection("[movie]"), `type` (" %s",
// _stricmp "movie" or "sprite"), then the class's Load. Fails where the
// original fails on the file's contents (no type, no Bink `file`, no sprite
// frame); a Bink file or frame texture that does not exist is the caller's
// check.
std::optional<MovieDesc> readMovieDesc(IniFile& ini, std::string* error = nullptr);
std::optional<MovieDesc> readMovieDesc(std::span<const std::byte> file, std::string* error = nullptr);

} // namespace ma::fmt
