#pragma once

// The settings other modules read: the sound (the original's three master
// volumes and OpenMA's output choices), the game's options (the values a new
// player profile starts with, and OpenMA's extras) and the development
// options. Each struct is one section of openma.ini with its own
// load(ini)/save(ini), as render::DisplaySettings is for [Display]; app::run
// loads them at start, the settings page (ui) changes them while the game
// runs and app::Context::saveSettings writes them. They change live: a
// module reads the values in force from the app's Context each frame (or
// keeps a copy and compares).
//
// They sit in core, below every module, so that input and audio (which come
// before ui in the module order) can read them too.

#include "core/Log.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace ma {
class IniFile;
}

namespace ma::settings {

// --- [Audio] ----------------------------------------------------------------

// The original's master volume channels: a sound's `Volume Type` attribute
// (SFX 0, Speech 1, Music 2), each with its own master volume in SoundMgr
// (MA 0x0002f730 SoundMgr::SetMasterVolume).
enum class VolumeType : std::uint8_t { Sfx = 0, Speech = 1, Music = 2 };
inline constexpr int kVolumeTypes = 3;
// The engine's volumes are linear integers 0..0xffff.
inline constexpr int kMaxVolume = 0xffff;

// The volumes a new console starts with. MA 0x000cc190 Game::Init: when
// T:\GlobalSettings.dat holds no volumes yet (0x000cbf60
// GlobalSettings::GetVolumes fails), it saves and applies SFX 0xcf3c, Music
// 0xe79d and Speech 0xcf3c (0x000cbfb0 GlobalSettings::SetVolumes, then
// SoundMgr::SetMasterVolume for types 0, 2, 1) before any sound plays. They
// replace SoundMgr's own 0xc000 / 0xffff / 0x8000 (0x0002f9d0
// SoundMgr::SoundMgr), which are therefore never heard. 0xcf3c and 0xe79d
// are positions 17 and 19 of the Volume menu's 22-position sliders: each
// slider has NumValues 22 in the retail form (Menus\Volume\Volume.ggf, read
// by 0x000a9c10 MAComponentSlider::LoadProperties), a position p is the
// value p / 21.0f (0x000a88a0) and 0x000a2f40 MAMenuVolume::Update sets
// ftol(value * 65535.0f); the menu places a volume back on the nearest
// position, ftol(volume / 65535 * 21 + 0.5) (0x000a8990).
inline constexpr int kDefaultSfxVolume = 0xcf3c;    // 81%
inline constexpr int kDefaultSpeechVolume = 0xcf3c; // 81%
inline constexpr int kDefaultMusicVolume = 0xe79d;  // 90%

// A volume as a percentage of full scale (0 .. 100, not rounded).
double volumePercent(int volume);
// The volume nearest to `percent` (clamped to 0 .. 100).
int volumeFromPercent(double percent);
// The shortest decimal percentage (whole, or with up to four decimals) that
// volumeFromPercent turns back into `volume`: "100", "50", "80.952". This is
// how openma.ini keeps a volume, so every volume survives a save exactly.
std::string formatVolumePercent(int volume);

// OpenMA: how the sound reaches the player. The Xbox mixed for the output its
// dashboard was set to (stereo, or Dolby Digital 5.1 through the digital
// output); a PC chooses here.
enum class SpeakerSetup : std::uint8_t { Stereo, Surround51, Headphones };

// The voice-over and text language. The original takes it from the
// console's language and region (MA 0x00201190 GetGameLanguage, which
// returns 1 English, 2 Japanese, 3 German, 4 French, the names of
// 0x00201200 GetLanguageName): English on every North American console
// whatever its language, German or French on a European one set to them.
// The disc has English, French and German voice banks
// (\Audio\SFX_<language>.d1Bank; Japanese text but no Japanese voices), so
// OpenMA offers those three. The enum's values are OpenMA's, not those codes.
enum class Language : std::uint8_t { English, French, German };
// The language's directory name in the game's files (\Sound\Voice\<name>\,
// Text\<name>\, SFX_<name>.d1Bank).
const char* languageName(Language language);

struct Audio {
    // The master volume of each VolumeType (SFX, Speech, Music). The
    // original's Volume menu sets them and keeps them in
    // T:\GlobalSettings.dat; OpenMA in [Audio] as percentages.
    std::array<int, kVolumeTypes> volume{kDefaultSfxVolume, kDefaultSpeechVolume, kDefaultMusicVolume};
    // OpenMA: scales the three channels (the Xbox left the overall level to
    // the television). The app applies it as the sound output's gain,
    // through the game's volume curve (audio::AudioDevice::setGain), so the
    // ported SoundMgr takes only the three channels' volumes.
    int masterVolume = kMaxVolume;
    SpeakerSetup speakers = SpeakerSetup::Stereo;
    // English: GetGameLanguage's answer on a North American console.
    Language language = Language::English;
    std::string device; // the output device's name; empty = the system's default

    int channel(VolumeType type) const { return volume[static_cast<std::size_t>(type)]; }
    void setChannel(VolumeType type, int value) { volume[static_cast<std::size_t>(type)] = value; }

    void load(const IniFile& ini, std::string_view section = "Audio");
    void save(IniFile& ini, std::string_view section = "Audio") const;
    // Clamps every volume to 0..0xffff.
    void sanitize();

    bool operator==(const Audio&) const = default;
};

const char* speakerSetupName(SpeakerSetup s);
bool parseSpeakerSetup(std::string_view text, SpeakerSetup& out);
bool parseLanguage(std::string_view text, Language& out);

// --- [Game] -----------------------------------------------------------------

// The thumbstick and button layouts of the original's Controller
// Configuration menu (text 0x65/0x66 Normal, Southpaw; 0x72-0x74 Normal,
// Alternate, Wacky; diagrams ThumbstickA_Default / ThumbstickB_Southpaw,
// ButtonsA_Default / ButtonsB_Alternate / ButtonsC_whacky).
enum class ThumbstickLayout : std::uint8_t { Normal, Southpaw };
enum class ButtonLayout : std::uint8_t { Normal, Alternate, Wacky };
// The four difficulty levels, named as the front end's difficulty menu names
// them (text 0x28e-0x291: GREEN, REGULAR, VETERAN, ELITE).
enum class Difficulty : std::uint8_t { Green, Regular, Veteran, Elite };

struct Game {
    // The original keeps these in each player profile (the 0x186c-byte
    // profile at 0x386260 for player 1); here they are what a new profile
    // starts with. MA 0x00089ac0 MACampaignManager::CreateDefaultProfile
    // (and 0x00088db0 ResetProfile, 0x00088e10 NewProfile) clears the
    // profile and sets +0x11c, +0x11d, +0x128 and +0x134 to 1:
    //   +0x11c invert Y: the Controller Options menu's first barrel (NO/YES,
    //          0x000a3830 MAMenuControllerOptions::InitWidget), pushed to
    //          the player's controller (0x000d3720); YES in a new profile;
    //   +0x11d vibration: the second barrel (0x000f0a10
    //          MAMech::IsVibrationEnabled reads it); +0x128 (footstep
    //          vibration, no reader found) is written from the same
    //          barrel, so one switch here sets both;
    //   +0x120 thumbstick layout and +0x124 button layout: 0 (Controller
    //          Configuration, 0x000a32b0);
    //   +0x134 difficulty: 1, REGULAR (0x00098230
    //          MAPlayerDifficultySelect::Open).
    // The values of ThumbstickLayout, ButtonLayout and Difficulty are the
    // profile's.
    bool invertY = true;
    bool vibration = true;
    ThumbstickLayout thumbsticks = ThumbstickLayout::Normal;
    ButtonLayout buttons = ButtonLayout::Normal;
    Difficulty difficulty = Difficulty::Regular;

    // OpenMA additions, off by default:
    bool skipIntroMovies = false;   // start at the title screen without the logo movies
    bool pauseInBackground = false; // the game pauses while another window has the focus

    void load(const IniFile& ini, std::string_view section = "Game");
    void save(IniFile& ini, std::string_view section = "Game") const;

    bool operator==(const Game&) const = default;
};

const char* thumbstickLayoutName(ThumbstickLayout l);
const char* buttonLayoutName(ButtonLayout l);
const char* difficultyName(Difficulty d);
bool parseThumbstickLayout(std::string_view text, ThumbstickLayout& out);
bool parseButtonLayout(std::string_view text, ButtonLayout& out);
bool parseDifficulty(std::string_view text, Difficulty& out);

// --- [Advanced] -------------------------------------------------------------

// OpenMA's development options. The debug overlays are drawn above the game
// while their switch is on; none is in the original.
struct Advanced {
    log::Level logLevel = log::Level::Info; // --log-level overrides it for one run
    bool overlayFrameTimes = false;         // a graph of the last frames' times
    bool overlayRenderer = false;           // the device, the targets and the frame's draw statistics
    bool overlayInput = false;              // the connected gamepads and what they hold

    void load(const IniFile& ini, std::string_view section = "Advanced");
    void save(IniFile& ini, std::string_view section = "Advanced") const;

    bool operator==(const Advanced&) const = default;
};

} // namespace ma::settings
