#include "fmt/MovieDesc.h"

#include "core/StringUtil.h"
#include "fmt/EnginePath.h"
#include "fmt/Scan.h"

#include <bit>
#include <format>
#include <utility>

namespace ma::fmt {
namespace {

std::optional<MovieDesc> fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return std::nullopt;
}

// MA 0x2069a0 BinkMovie::ParseFrameRate / 0x207c50 (sprites): 1.0f / fps,
// for fps > 0.
void parseFrameRate(IniFile& ini, MovieDesc& m) {
    float fps = 0.0f;
    if (ini.scan("FrameRate", " %f", &fps) == 0)
        return;
    m.frameRate = fps;
    if (fps > 0.0f)
        m.framePeriod = static_cast<float>(1.0 / static_cast<double>(fps));
}

// MA 0x2069f0 BinkMovie::ParseFrameTime / 0x207ca0 (sprites): ms * 0.001f.
void parseFrameTime(IniFile& ini, MovieDesc& m) {
    float ms = 0.0f;
    if (ini.scan("Rate", " %f", &ms) == 0)
        return;
    m.rateMs = ms;
    m.framePeriod = static_cast<float>(static_cast<double>(ms) * static_cast<double>(0.001f));
}

bool readBool(IniFile& ini, std::string_view key) {
    bool value = false;
    ini.getBool(key, value);
    return value;
}

// MA 0x207310 MovieDesc::ParseImageType
void parseImageType(IniFile& ini, MovieDesc& m) {
    m.imageFormat = 18;
    if (ini.scan("ImageType", " %s", &m.imageTypeKey) == 0)
        return;
    static constexpr std::pair<std::string_view, std::uint32_t> kTypes[] = {
        {"X8R8G8B8", 7},  {"R6G5B5", 8},    {"R5G6B5", 9}, {"A8R8G8B8", 6},
        {"R5G5B5A1", 10}, {"A4R4G4B4", 11}, {"YUV2", 18},
    };
    for (const auto& [name, format] : kTypes) {
        if (str::iequals(m.imageTypeKey, name)) {
            m.imageFormat = format;
            return;
        }
    }
}

// MA 0x207490 MovieDesc::ParseAudioType: "5.1", "stereo", "mono" and "none"
// with _stricmp, "4.1", "4.0", "2.0" and "1.0" exactly.
void parseAudioType(IniFile& ini, MovieDesc& m) {
    m.audio = MovieAudio::Stereo;
    if (ini.scan("AudioType", " %s", &m.audioTypeKey) == 0)
        return;
    const std::string& t = m.audioTypeKey;
    if (str::iequals(t, "5.1"))
        m.audio = MovieAudio::Surround51;
    else if (t == "4.1")
        m.audio = MovieAudio::Surround41;
    else if (t == "4.0")
        m.audio = MovieAudio::Quad;
    else if (t == "2.0" || str::iequals(t, "stereo"))
        m.audio = MovieAudio::Stereo;
    else if (t == "1.0" || str::iequals(t, "mono"))
        m.audio = MovieAudio::Mono;
    else if (str::iequals(t, "none"))
        m.audio = MovieAudio::None;
}

// MA 0x2078b0 BinkMovie::Load, without opening the file.
bool loadBink(IniFile& ini, MovieDesc& m, std::string* error) {
    // MA 0x207160 MovieDesc::BuildSourcePath reads file, SrcPath, region and
    // localized first.
    if (ini.scan("file", " %s", &m.file) == 0) {
        if (error)
            *error = "mgv: movie without a file key";
        return false;
    }
    std::string src;
    if (ini.scan("SrcPath", " \"%[^\"]", &src) != 0)
        m.srcPath = src;
    m.region = readBool(ini, "region");
    m.localized = readBool(ini, "localized");
    // (The original fails here when the built path does not exist.)
    parseImageType(ini, m);
    parseAudioType(ini, m);
    parseFrameRate(ini, m);
    parseFrameTime(ini, m);
    m.loop = readBool(ini, "loop");
    m.play = readBool(ini, "play");
    m.preload = readBool(ini, "preload");
    m.noSkipFrames = readBool(ini, "noskipframes");
    return true;
}

// MA 0x208250 SpriteMovie::Load with MA 0x208080 SpriteMovie::LoadFrames.
bool loadSprite(IniFile& ini, MovieDesc& m, std::string* error) {
    // The frames are the `file` lines after the cursor (the type line),
    // counted with NextKey, then read from the first one in the section.
    int count = 0;
    while (ini.nextKey(std::string_view("file")))
        ++count;
    if (count == 0) {
        if (error)
            *error = "mgv: sprite without a file line after its type";
        return false;
    }
    for (int i = 0; i < count; ++i) {
        const auto value = i == 0 ? ini.findKey("file") : ini.nextKey(std::string_view("file"));
        SpriteFrame frame;
        const int fields =
            value ? fmt::scan(*value, " \"%[^\"]\",%d,%d", &frame.file, &frame.dx, &frame.dy) : 0;
        if (fields < 1) {
            if (error)
                *error = std::format("mgv: sprite frame {} without a quoted file name", i);
            return false;
        }
        frame.fields = fields;
        // (The original loads the texture here; a frame that does not load
        // fails the sprite.)
        m.frames.push_back(std::move(frame));
    }
    // SpriteMovie+0x14: 1/15 s (0x3d888889) unless framerate or rate say.
    m.framePeriod = std::bit_cast<float>(0x3d888889u);
    float fps = 0.0f;
    if (ini.scan("framerate", " %f", &fps) != 0) {
        m.frameRate = fps;
        if (fps > 0.0f)
            m.framePeriod = static_cast<float>(1.0 / static_cast<double>(fps));
    }
    float ms = 0.0f;
    if (ini.scan("rate", " %f", &ms) != 0) {
        m.rateMs = ms;
        m.framePeriod = static_cast<float>(static_cast<double>(ms) * static_cast<double>(0.001f));
    }
    // MA 0x207ce0 SpriteMovie::ParseSize
    std::int32_t w = 0, h = 0;
    if (ini.scan("size", " %d,%d", &w, &h) == 2) {
        m.width = w;
        m.height = h;
    }
    m.loop = readBool(ini, "loop");
    m.play = readBool(ini, "play");
    m.noSkipFrames = readBool(ini, "noskipframes");
    return true;
}

} // namespace

std::string MovieDesc::sourcePath(bool pal50Hz, std::string_view language) const {
    std::string src = srcPath.value_or("");
    if (srcPath && (src.empty() || src.back() != '\\'))
        src += '\\';
    // _splitpath on the value as written (no Path::Split): the drive is
    // dropped and '/' kept.
    const SplitPath parts = cSplitPath(file);
    std::string out = src + parts.dir;
    if (region)
        out += pal50Hz ? "PAL\\" : "NTSC\\";
    if (localized)
        out += std::format("{}\\", language);
    return out + parts.name + parts.ext;
}

// MA 0x2066b0 MovieDesc::Load
std::optional<MovieDesc> readMovieDesc(IniFile& ini, std::string* error) {
    if (!ini.findSection("[movie]"))
        return fail(error, "mgv: no [movie] section");
    MovieDesc m;
    if (ini.scan("type", " %s", &m.typeKey) == 0)
        return fail(error, "mgv: no type key");
    if (str::iequals(m.typeKey, "movie"))
        m.sprite = false;
    else if (str::iequals(m.typeKey, "sprite"))
        m.sprite = true;
    else
        return fail(error, std::format("mgv: unknown type \"{}\"", m.typeKey));
    std::string message;
    if (!(m.sprite ? loadSprite(ini, m, &message) : loadBink(ini, m, &message)))
        return fail(error, message);
    return m;
}

std::optional<MovieDesc> readMovieDesc(std::span<const std::byte> file, std::string* error) {
    IniFile ini;
    ini.parse(file);
    return readMovieDesc(ini, error);
}

} // namespace ma::fmt
