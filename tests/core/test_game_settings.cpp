// The settings the page changes and openma.ini keeps (core/GameSettings.h): the original's defaults, the
// round trip of every section through the file, hand-edited files.
#include "core/GameSettings.h"
#include "core/Ini.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::settings;

namespace {
IniFile reread(const IniFile& ini) {
    IniFile copy;
    copy.parse(ini.serialize());
    return copy;
}
} // namespace

// MA 0x000cc190 Game::Init: the volumes of a console that has saved none (SFX 0xcf3c, Music 0xe79d, Speech
// 0xcf3c); SoundMgr::SoundMgr's own (0xc000, 0xffff, 0x8000) are replaced before any sound plays.
TEST(GameSettings, AudioDefaultsAreTheOriginals) {
    const Audio a;
    EXPECT_EQ(a.channel(VolumeType::Sfx), 0xcf3c);
    EXPECT_EQ(a.channel(VolumeType::Speech), 0xcf3c);
    EXPECT_EQ(a.channel(VolumeType::Music), 0xe79d);
    // Positions 17 and 19 of the Volume menu's 22 (NumValues in its form): MAComponentSlider's value
    // position / 21.0f (0x000a88a0), truncated by MAMenuVolume::Update 0x000a2f40 to value * 65535.0f.
    EXPECT_EQ(static_cast<int>(17.0f / 21.0f * 65535.0f), 0xcf3c);
    EXPECT_EQ(static_cast<int>(19.0f / 21.0f * 65535.0f), 0xe79d);
    // And back on those positions, rounded to the nearest (0x000a8990).
    EXPECT_EQ(static_cast<int>(0xcf3c * 1.5259022e-05f * 21.0f + 0.5f), 17);
    EXPECT_EQ(static_cast<int>(0xe79d * 1.5259022e-05f * 21.0f + 0.5f), 19);
    EXPECT_EQ(a.masterVolume, kMaxVolume);
    EXPECT_EQ(a.speakers, SpeakerSetup::Stereo);
    EXPECT_EQ(a.language, Language::English);
    EXPECT_TRUE(a.device.empty());
    // Shown as percentages.
    EXPECT_EQ(static_cast<int>(volumePercent(a.channel(VolumeType::Sfx)) + 0.5), 81);
    EXPECT_EQ(static_cast<int>(volumePercent(a.channel(VolumeType::Music)) + 0.5), 90);
}

// MA 0x00089ac0 MACampaignManager::CreateDefaultProfile: +0x11c (invert Y), +0x11d (vibration) and +0x134
// (difficulty, REGULAR) are 1, the stick and button layouts 0.
TEST(GameSettings, NewProfileDefaultsAreTheOriginals) {
    const Game g;
    EXPECT_TRUE(g.invertY);
    EXPECT_TRUE(g.vibration);
    EXPECT_EQ(g.thumbsticks, ThumbstickLayout::Normal);
    EXPECT_EQ(g.buttons, ButtonLayout::Normal);
    EXPECT_EQ(g.difficulty, Difficulty::Regular);
    EXPECT_EQ(static_cast<int>(g.difficulty), 1);
    EXPECT_FALSE(g.skipIntroMovies); // OpenMA additions are off
    EXPECT_FALSE(g.pauseInBackground);
    const Advanced adv;
    EXPECT_EQ(adv.logLevel, log::Level::Info);
    EXPECT_FALSE(adv.overlayFrameTimes || adv.overlayRenderer || adv.overlayInput);
}

TEST(GameSettings, EveryVolumeSurvivesTheFile) {
    for (int v = 0; v <= kMaxVolume; ++v) {
        const std::string text = formatVolumePercent(v);
        ASSERT_EQ(volumeFromPercent(std::stod(text)), v) << text;
        ASSERT_LE(text.size(), 8u) << text;
    }
    EXPECT_EQ(formatVolumePercent(0), "0");
    EXPECT_EQ(formatVolumePercent(kMaxVolume), "100");
    EXPECT_EQ(formatVolumePercent(0x8000), "50");
    EXPECT_EQ(formatVolumePercent(-5), "0");
    EXPECT_EQ(volumeFromPercent(150.0), kMaxVolume);
    EXPECT_EQ(volumeFromPercent(-1.0), 0);
}

TEST(GameSettings, RoundTripThroughIni) {
    Audio a;
    a.masterVolume = volumeFromPercent(65.0);
    a.setChannel(VolumeType::Sfx, 1234);
    a.setChannel(VolumeType::Speech, 0);
    a.setChannel(VolumeType::Music, kMaxVolume);
    a.speakers = SpeakerSetup::Headphones;
    a.language = Language::German;
    a.device = "USB Audio [Headset]";
    Game g;
    g.invertY = false;
    g.vibration = false;
    g.thumbsticks = ThumbstickLayout::Southpaw;
    g.buttons = ButtonLayout::Wacky;
    g.difficulty = Difficulty::Elite;
    g.skipIntroMovies = true;
    g.pauseInBackground = true;
    Advanced adv;
    adv.logLevel = log::Level::Trace;
    adv.overlayFrameTimes = true;
    adv.overlayInput = true;

    IniFile ini;
    a.save(ini);
    g.save(ini);
    adv.save(ini);
    const IniFile file = reread(ini);
    Audio a2;
    Game g2;
    Advanced adv2;
    a2.load(file);
    g2.load(file);
    adv2.load(file);
    EXPECT_EQ(a2, a);
    EXPECT_EQ(g2, g);
    EXPECT_EQ(adv2, adv);
    EXPECT_EQ(file.get("Audio", "MasterVolume").value_or(""), "65");
    EXPECT_EQ(file.get("Audio", "Language").value_or(""), "German");
    EXPECT_EQ(file.get("Game", "Difficulty").value_or(""), "elite");

    // The defaults survive too (they are no whole percentages).
    IniFile defaults;
    Audio().save(defaults);
    Audio a3;
    a3.volume = {1, 2, 3};
    a3.load(reread(defaults));
    EXPECT_EQ(a3, Audio());
}

TEST(GameSettings, ToleratesHandEditedValues) {
    for (const char* bad : {"nan", "inf", "-inf", "1e999", "", "50%", "0x40", "100.0001"}) {
        IniFile ini;
        ini.parse(std::string("[Audio]\nSfxVolume=") + bad + "\nMasterVolume=" + bad + "\n");
        Audio a;
        a.load(ini);
        EXPECT_EQ(a, Audio()) << bad;
    }

    IniFile ini;
    ini.parse("[Audio]\nMasterVolume=150\nSfxVolume=abc\nSpeechVolume=25\nMusicVolume=-3\nSpeakers=5.1\n"
              "Language=japanese\n"
              "[Game]\nInvertY=no\nThumbsticks=SOUTHPAW\nButtons=sideways\nDifficulty=Veteran\n"
              "[Advanced]\nLogLevel=bogus\nOverlayRenderer=yes\n");
    Audio a;
    Game g;
    Advanced adv;
    a.load(ini);
    g.load(ini);
    adv.load(ini);
    EXPECT_EQ(a.masterVolume, kMaxVolume);                    // out of range: the default
    EXPECT_EQ(a.channel(VolumeType::Sfx), kDefaultSfxVolume); // not a number: the default
    EXPECT_EQ(a.channel(VolumeType::Speech), volumeFromPercent(25.0));
    EXPECT_EQ(a.channel(VolumeType::Music), kDefaultMusicVolume);
    EXPECT_EQ(a.speakers, SpeakerSetup::Surround51);
    EXPECT_EQ(a.language, Language::English); // no Japanese voices on the disc
    EXPECT_FALSE(g.invertY);
    EXPECT_EQ(g.thumbsticks, ThumbstickLayout::Southpaw);
    EXPECT_EQ(g.buttons, ButtonLayout::Normal);
    EXPECT_EQ(g.difficulty, Difficulty::Veteran);
    EXPECT_TRUE(g.vibration);
    EXPECT_EQ(adv.logLevel, log::Level::Info);
    EXPECT_TRUE(adv.overlayRenderer);
}

TEST(GameSettings, NamesRoundTrip) {
    for (SpeakerSetup s : {SpeakerSetup::Stereo, SpeakerSetup::Surround51, SpeakerSetup::Headphones}) {
        SpeakerSetup back{};
        EXPECT_TRUE(parseSpeakerSetup(speakerSetupName(s), back));
        EXPECT_EQ(back, s);
    }
    for (Language l : {Language::English, Language::French, Language::German}) {
        Language back{};
        EXPECT_TRUE(parseLanguage(languageName(l), back));
        EXPECT_EQ(back, l);
    }
    for (Difficulty d : {Difficulty::Green, Difficulty::Regular, Difficulty::Veteran, Difficulty::Elite}) {
        Difficulty back{};
        EXPECT_TRUE(parseDifficulty(difficultyName(d), back));
        EXPECT_EQ(back, d);
    }
    for (ButtonLayout b : {ButtonLayout::Normal, ButtonLayout::Alternate, ButtonLayout::Wacky}) {
        ButtonLayout back{};
        EXPECT_TRUE(parseButtonLayout(buttonLayoutName(b), back));
        EXPECT_EQ(back, b);
    }
    EXPECT_STREQ(languageName(Language::French), "French"); // the directory name in the game's files
}
