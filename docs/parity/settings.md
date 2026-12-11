# Parity: settings (OpenMA's options and the values they keep)

## Scope

- `src/ui/` (class **O**): OpenMA's settings model (`SettingsModel`, the pages' rows in
  `SettingsPages`, `OptionModel`, the mouse's and the vibration's rows `ControlsOptions`
  that the Keyboard & Mouse page lists, the key bindings' capture `BindingCapture`, the debug
  overlays `DebugOverlays`). The original has no settings page; its own options live in its
  front end (Volume, Controller Options, Controller Configuration, Difficulty), which is
  ported with the game. OpenMA's pages are shown by screens added to that front end's
  Options menu and to the pause menu (`game/frontend/OpenMAMenus`, built from the original's
  own GoGui components; see [G33](G33-campaign-menus.md) and [G32](G32-frontend-core.md)):
  there is no settings overlay (the F2 / Guide page of earlier versions is gone).
- `src/core/GameSettings.*` (class **M**): the `[Audio]`, `[Game]` and `[Advanced]` sections
  of `openma.ini`. OpenMA-only storage, but its defaults are the original's and are checked
  against the executable below.
- The defaults of `render::DisplaySettings` (`[Display]`) that stand for the original's
  presentation (frame rate, multisampling, filtering, aspect).

Original code consulted: `0x000cc190 Game::Init`, `0x000cbf60`/`0x000cbfb0`
`GlobalSettings::GetVolumes`/`SetVolumes`, `0x0002f9d0 SoundMgr::SoundMgr`,
`0x000a2eb0`-`0x000a3190` `MAMenuVolume`, `0x000a88a0`/`0x000a8990`/`0x000a9c10` `MAComponentSlider`
(position step, set-up, `LoadProperties`), `0x00089ac0 MACampaignManager::CreateDefaultProfile`,
`0x000a3730`-`0x000a39e0` `MAMenuControllerOptions`, `0x000a32b0 MAMenuControllerConfig::Apply`,
`0x00098230 MAPlayerDifficultySelect::Open`, `0x00201190 GetGameLanguage`, `0x00201200 GetLanguageName`,
`0x00012aa0 App::App`, `0x00012060 App::InitRenderer`, `0x000370b0 mgD3DDevice::BuildPresentParameters`,
`0x00038fd0 mgD3DCamera::mgD3DCamera`, `0x000390f0 mgD3DCamera::Apply`,
`0x001409f0 MACamera::MACamera`; text ids from the retail `FrontEnd.mgText`; the Volume and Controller
Options menus' forms (`Common.mgf` `Menus\Volume\Volume.ggf`, `Menus\ControllerOptions\ControllerOptions.ggf`).

## Records

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `settings::Audio::volume` defaults | `0x000cc190 Game::Init` | verified | With no volumes saved (GetVolumes fails on a new console) Game::Init saves and applies SFX 0xcf3c, Music 0xe79d, Speech 0xcf3c (assembly checked: the three stores, then SetMasterVolume for types 0, 2, 1). These are the first volumes ever heard. 0xcf3c and 0xe79d are positions 17 and 19 of the Volume menu's 22-position sliders (below). Shown as 81%, 81%, 90%. |
| (not used) | `0x0002f9d0 SoundMgr::SoundMgr` | verified | Its master volumes 0xc000 / 0xffff / 0x8000 (SFX, Speech, Music) are overwritten by Game::Init before any sound plays, so they are not the defaults the player meets. |
| `settings::Audio` storage (`[Audio] SfxVolume`, `SpeechVolume`, `MusicVolume`) | `0x000cbf60 GlobalSettings::GetVolumes`, `0x000cbfb0 GlobalSettings::SetVolumes` | deviation | The original keeps the three volumes in `T:\GlobalSettings.dat` (order SFX, Music, Speech); OpenMA keeps them in openma.ini as the shortest percentage that reads back to the same engine value (`formatVolumePercent`), so every value 0..0xffff survives a save exactly. |
| `ui` volume sliders | `0x000a2f40 MAMenuVolume::Update`, `0x000a3020 MAMenuVolume::Helper_a3020` (slider setup), `0x000a9c10 MAComponentSlider::LoadProperties` | deviation | The original's sliders have 22 positions (`NumValues` 22 for each slider in the retail `Volume.ggf`): value = position / 21.0f (`0x000a88a0`), volume = ftol(value * 65535.0f) (`MAMenuVolume::Update`, constant 0x477fff00); a volume is put back on the nearest position, ftol(volume * (1/65535) * 21 + 0.5) (`0x000a8990`). The menu lists SOUND, MUSIC, SPEECH (form order; slider components 1, 2, 3 set types 0, 2, 1). OpenMA's options leave these three to the original's own Volume menu (ported with the front end); OpenMA's MASTER VOLUME slider (Advanced) is a copy of that menu's slider with the same 22 positions, 100 / 21 percent apart. |
| `settings::Audio::masterVolume` | none | openma | Scales the three channels; the Xbox left the overall level to the television. Default 100%. |
| `settings::Audio::speakers`, `device` | none | openma | Output choices of a PC. Default stereo, the system's device. |
| `settings::Audio::language` | `0x00201190 GetGameLanguage` | deviation | The original derives the language from the console's game region and language: 1 English on every North American console (region 1) whatever its language; on a Japanese one 2 Japanese unless set to English; on a European one 3 German or 4 French when the console is set to it, else English (names from `0x00201200 GetLanguageName`; the disc's XBE is for North America and Europe, regions 0x5). OpenMA lets the player choose English, French or German, the three voice banks on the disc (`SFX_<language>.d1Bank`; Japanese has text but no voices). Default English, the North American answer. Read at start. |
| `settings::Game::invertY` default true | `0x00089ac0 MACampaignManager::CreateDefaultProfile`, `0x000a3830 MAMenuControllerOptions::InitWidget` | verified | Profile +0x11c = 1. The Controller Options menu's first barrel lists NO (text 0xba) then YES (0xb9) and selects index (byte != 0), so a new profile shows YES. The byte goes to the controller (`0x000d3720 MAPlayer::AttachController`). |
| `settings::Game::vibration` default true | `CreateDefaultProfile`, `0x000a3730 MAMenuControllerOptions::Update`, `0x000a3780 MAMenuControllerOptions::OnAccept` | verified | Profile +0x11d = 1 (read by `0x000f0a10 MAMech::IsVibrationEnabled`). The menu's second barrel writes both +0x11d and +0x128 (footstep vibration; no reader of it was found), so one switch stands for both. |
| `settings::Game::thumbsticks`, `buttons` default Normal | `CreateDefaultProfile`, `0x000a32b0 MAMenuControllerConfig::Apply` | verified | Profile +0x120 and +0x124 are 0: Normal (text 0x65) and Normal (0x72). The choices are the menu's: Normal/Southpaw, Normal/Alternate/Wacky. |
| `settings::Game::difficulty` default Regular | `CreateDefaultProfile`, `0x00098230 MAPlayerDifficultySelect::Open` | verified | Profile +0x134 = 1; the difficulty menu lists GREEN, REGULAR, VETERAN, ELITE (text 0x28e-0x291) by that index. |
| `settings::Game` as new-profile defaults | profile at `0x386260` | deviation | The original keeps these per profile in its save game; the page sets what a new profile starts with. The game's own menus keep changing a profile's. |
| `settings::Game::skipIntroMovies`, `pauseInBackground` | none | openma | Off by default. |
| `settings::Advanced` | none | openma | Log level, debug overlays. |
| `DisplaySettings::frameCap` default 30 | `0x00012aa0 App::App`, `0x00012060 App::InitRenderer`, `0x000370b0 mgD3DDevice::BuildPresentParameters` | inferred | Vsync is on by default (App::App sets the flag; the development switch `vsynch:off` clears it) and selects the presentation interval 0x80000002 (else 0x80000000). Read with the XDK's semantics as "every second vertical blank, or at once when late": 30 pictures a second at 60 Hz (InitRenderer asks for 60 Hz, 50 on a PAL console without its 60 Hz setting, which gives 25). OpenMA paces it at 30000/1001 pictures a second with its frame limiter, the game frames' cadence (GameClock's Original mode: one game frame per picture); 60/120/144/unlimited are OpenMA options that draw between the game frames, whose steps stay the console's (`0x0001f280 Timer::Tick` on the GameClock), so the game frames are the same at every display rate (measured, docs/framerate.md). |
| `DisplaySettings::msaa` default 1 | `0x00012060 App::InitRenderer`, `0x000336b0 RenderParams::RenderParams` | verified | The multisample mode stays 0 (none, D3D type 0x11) unless the development switch `aa` is given. |
| `DisplaySettings::anisotropy` default 1 | none | inferred | 1 leaves every texture stage's filtering as the game sets it; anisotropic filtering is an OpenMA option. Applying the original's per-stage filters is the xgfx layer's. |
| `DisplaySettings::fovMode` default `Original` | `0x000390f0 mgD3DCamera::Apply`, `0x00038fd0 mgD3DCamera::mgD3DCamera`, `0x001409f0 MACamera::MACamera` | open | The original draws a 640 x 480 picture and converts its horizontal FOV linearly to the vertical one, fovY = (1 / aspect) * fov * 0.017453292 (assembly checked: aspect = viewport width / height as a float, 1 / aspect times the FOV rounded to a float, then times the constant; mgD3DCamera's default 64 degrees; the game's cameras 48, also in all retail camera data). `Original` keeps the 4:3 projection and is meant to be pillarboxed; `HorPlus` (OpenMA) keeps the 4:3 vertical FOV on wider windows. The camera port and the pillarboxed scene viewport are not written yet. |
| `DisplaySettings::gamma` | none | openma | 1 = the picture as drawn; the analysis finds no gamma ramp in the original. Stored and shown; the output pass does not apply it yet. |

## Missing

| MA | What porting it needs |
| --- | --- |
| `0x000cbdd0 GlobalSettings::Read`, `0x000cbeb0 GlobalSettings::Write`, `0x000a2eb0`-`0x000a3190` MAMenuVolume | The front end port; its Volume menu should read and write `settings::Audio` instead of `T:\GlobalSettings.dat`. |
| `0x0002f730 SoundMgr::SetMasterVolume` at start (from `Game::Init`) | The audio module's SoundMgr: take the three master volumes from `settings::Audio` (times `masterVolume`). |
| `0x00089ac0 CreateDefaultProfile`, `0x00088db0 ResetProfile`, `0x00088e10 NewProfile` | The front end / save port: fill a new profile's +0x11c, +0x11d, +0x128, +0x120, +0x124, +0x134 from `settings::Game`. |
| `0x00201190 GetGameLanguage` | The game port: return `settings::Audio::language`. |
| `0x000390f0 mgD3DCamera::Apply` | The camera/xgfx port, with `FovMode` applied (pillarboxed viewport for `Original`). |

## Summary

verified 7, deviation 4, inferred 2, open 1, openma 5.
