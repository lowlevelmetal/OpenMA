#include "core/GameSettings.h"

#include "core/Ini.h"
#include "core/StringUtil.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace ma::settings {
namespace {

template <class E, std::size_t N>
bool parseEnum(std::string_view text, E& out, const std::pair<E, const char*> (&table)[N]) {
    for (const auto& [value, name] : table) {
        if (str::iequals(text, name)) {
            out = value;
            return true;
        }
    }
    return false;
}

template <class E, std::size_t N>
const char* enumName(E value, const std::pair<E, const char*> (&table)[N]) {
    for (const auto& [v, name] : table)
        if (v == value)
            return name;
    return table[0].second;
}

constexpr std::pair<SpeakerSetup, const char*> kSpeakers[] = {{SpeakerSetup::Stereo, "stereo"},
                                                              {SpeakerSetup::Surround51, "5.1"},
                                                              {SpeakerSetup::Headphones, "headphones"}};
constexpr std::pair<Language, const char*> kLanguages[] = {
    {Language::English, "English"}, {Language::French, "French"}, {Language::German, "German"}};
constexpr std::pair<ThumbstickLayout, const char*> kThumbsticks[] = {
    {ThumbstickLayout::Normal, "normal"}, {ThumbstickLayout::Southpaw, "southpaw"}};
constexpr std::pair<ButtonLayout, const char*> kButtons[] = {
    {ButtonLayout::Normal, "normal"}, {ButtonLayout::Alternate, "alternate"}, {ButtonLayout::Wacky, "wacky"}};
constexpr std::pair<Difficulty, const char*> kDifficulties[] = {{Difficulty::Green, "green"},
                                                                {Difficulty::Regular, "regular"},
                                                                {Difficulty::Veteran, "veteran"},
                                                                {Difficulty::Elite, "elite"}};

// A volume key: a percentage 0..100 (anything else keeps `fallback`).
int loadVolume(const IniFile& ini, std::string_view section, std::string_view key, int fallback) {
    const auto v = ini.get(section, key);
    if (!v)
        return fallback;
    const auto p = str::parseDouble(*v);
    if (!p || !std::isfinite(*p) || *p < 0.0 || *p > 100.0)
        return fallback;
    return volumeFromPercent(*p);
}

constexpr const char* kVolumeKeys[kVolumeTypes] = {"SfxVolume", "SpeechVolume", "MusicVolume"};

} // namespace

double volumePercent(int volume) {
    return std::clamp(volume, 0, kMaxVolume) * 100.0 / kMaxVolume;
}

int volumeFromPercent(double percent) {
    if (!std::isfinite(percent))
        return 0;
    const double v = std::round(std::clamp(percent, 0.0, 100.0) * kMaxVolume / 100.0);
    return std::clamp(static_cast<int>(v), 0, kMaxVolume);
}

std::string formatVolumePercent(int volume) {
    volume = std::clamp(volume, 0, kMaxVolume);
    const double p = volumePercent(volume);
    for (int decimals = 0; decimals < 4; ++decimals) {
        std::string text = std::format("{:.{}f}", p, decimals);
        if (volumeFromPercent(str::parseDouble(text).value_or(-1.0)) == volume)
            return text;
    }
    return std::format("{:.4f}", p);
}

const char* languageName(Language language) {
    return enumName(language, kLanguages);
}
const char* speakerSetupName(SpeakerSetup s) {
    return enumName(s, kSpeakers);
}
bool parseSpeakerSetup(std::string_view text, SpeakerSetup& out) {
    return parseEnum(text, out, kSpeakers);
}
bool parseLanguage(std::string_view text, Language& out) {
    return parseEnum(text, out, kLanguages);
}
const char* thumbstickLayoutName(ThumbstickLayout l) {
    return enumName(l, kThumbsticks);
}
const char* buttonLayoutName(ButtonLayout l) {
    return enumName(l, kButtons);
}
const char* difficultyName(Difficulty d) {
    return enumName(d, kDifficulties);
}
bool parseThumbstickLayout(std::string_view text, ThumbstickLayout& out) {
    return parseEnum(text, out, kThumbsticks);
}
bool parseButtonLayout(std::string_view text, ButtonLayout& out) {
    return parseEnum(text, out, kButtons);
}
bool parseDifficulty(std::string_view text, Difficulty& out) {
    return parseEnum(text, out, kDifficulties);
}

void Audio::load(const IniFile& ini, std::string_view s) {
    masterVolume = loadVolume(ini, s, "MasterVolume", masterVolume);
    for (std::size_t i = 0; i < volume.size(); ++i)
        volume[i] = loadVolume(ini, s, kVolumeKeys[i], volume[i]);
    if (auto v = ini.get(s, "Speakers"))
        parseSpeakerSetup(*v, speakers);
    if (auto v = ini.get(s, "Language"))
        parseLanguage(*v, language);
    device = ini.getString(s, "Device", device);
    sanitize();
}

void Audio::save(IniFile& ini, std::string_view s) const {
    ini.set(s, "MasterVolume", formatVolumePercent(masterVolume));
    for (std::size_t i = 0; i < volume.size(); ++i)
        ini.set(s, kVolumeKeys[i], formatVolumePercent(volume[i]));
    ini.set(s, "Speakers", speakerSetupName(speakers));
    ini.set(s, "Language", languageName(language));
    ini.set(s, "Device", device);
}

void Audio::sanitize() {
    masterVolume = std::clamp(masterVolume, 0, kMaxVolume);
    for (int& v : volume)
        v = std::clamp(v, 0, kMaxVolume);
}

void Game::load(const IniFile& ini, std::string_view s) {
    invertY = ini.getBool(s, "InvertY", invertY);
    vibration = ini.getBool(s, "Vibration", vibration);
    if (auto v = ini.get(s, "Thumbsticks"))
        parseThumbstickLayout(*v, thumbsticks);
    if (auto v = ini.get(s, "Buttons"))
        parseButtonLayout(*v, buttons);
    if (auto v = ini.get(s, "Difficulty"))
        parseDifficulty(*v, difficulty);
    skipIntroMovies = ini.getBool(s, "SkipIntroMovies", skipIntroMovies);
    pauseInBackground = ini.getBool(s, "PauseInBackground", pauseInBackground);
}

void Game::save(IniFile& ini, std::string_view s) const {
    ini.setBool(s, "InvertY", invertY);
    ini.setBool(s, "Vibration", vibration);
    ini.set(s, "Thumbsticks", thumbstickLayoutName(thumbsticks));
    ini.set(s, "Buttons", buttonLayoutName(buttons));
    ini.set(s, "Difficulty", difficultyName(difficulty));
    ini.setBool(s, "SkipIntroMovies", skipIntroMovies);
    ini.setBool(s, "PauseInBackground", pauseInBackground);
}

void Advanced::load(const IniFile& ini, std::string_view s) {
    if (auto v = ini.get(s, "LogLevel"))
        log::parseLevel(*v, logLevel);
    overlayFrameTimes = ini.getBool(s, "OverlayFrameTimes", overlayFrameTimes);
    overlayRenderer = ini.getBool(s, "OverlayRenderer", overlayRenderer);
    overlayInput = ini.getBool(s, "OverlayInput", overlayInput);
}

void Advanced::save(IniFile& ini, std::string_view s) const {
    ini.set(s, "LogLevel", log::levelName(logLevel));
    ini.setBool(s, "OverlayFrameTimes", overlayFrameTimes);
    ini.setBool(s, "OverlayRenderer", overlayRenderer);
    ini.setBool(s, "OverlayInput", overlayInput);
}

} // namespace ma::settings
