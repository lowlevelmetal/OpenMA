#pragma once

// CD1Net (unit G40; local/re/maps/net.md 8, vtables.md 7.10): the d1Net
// session, the singleton 0x00389830 (0xb28 bytes, primary vtable 0x00313664,
// the network game interface 0x00313618 at +4, the NAL debug interface
// 0x00313600 at +8) the App, the menus and the game ask about a multiplayer
// game: its mode (+0x358: 0 system link, 1 Xbox Live, 2 the local game
// without a network), its settings, its players and their 'Mechs, their
// start places and the game's rules.
//
// The players of a multiplayer level are not in its level file: before the
// level's activation the session makes one MAPlayer for each of its players
// (CreateRemotePlayer, through the player iteration), with a camera and an
// MAInput for a player on this console and the 'Mech the player chose, under
// the level's MATerrain; after it PlaceStartingMechs puts each player's
// vehicle at a start point. Who the players are comes from the lobby's peers
// in the network modes and from the session's own per-port tables in the
// local game.
//
// OpenMA ports, so far, the object's state and the local game's path through
// a session (docs/parity/G40-d1net.md): the mode, the session settings, each
// port's 'Mech, the player iteration's local branch, the players' creation,
// the start placement and the time limit's start. The network modes need the
// NAL lobby and messaging (units N01-N03) and the message classes (G41); they
// and the per-frame rules (CD1Net::Update, MANetGame) are still pending
// (G40Pending.h), and so is the network game interface the World forwards to
// (CD1Net+4, World's NetGameHook).

#include "core/X87.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class AppNetListener;

// One player of the session as the player iteration (MA 0x001ab570) hands it
// to its callback: a 0x34-byte record on the iteration's stack (the lobby
// branch fills it from a peer's controller info, the local branch from the
// session's per-port tables). The names of the fields whose meaning is not
// known yet are their offsets.
struct NetPlayerRecord {
    const char16_t* name = nullptr; // +0x00 the player's name
    std::int32_t netId = 0;         // +0x04 the lobby peer's index (the local game: the port)
    std::int32_t globalId = 0;      // +0x08 the peer's global id (the local game: 0)
    std::int32_t port = 0;          // +0x0c the pad's port
    std::uint32_t mech = 0;         // +0x10 the chosen 'Mech's template UID
    std::int32_t team = 0;          // +0x14 the team (the player's skin index too)
    std::int32_t field18 = 0;       // +0x18
    std::int32_t index = 0;         // +0x1c (the local game: the port; free-for-all games team by it)
    std::int32_t field20 = 0;       // +0x20 (the local game: the port is not the first slot's)
    bool active = false;            // +0x24 (what the iteration's filter 2 selects)
    bool field25 = false;           // +0x25
    bool local = false;             // +0x26 a player on this console
    bool field27 = false;           // +0x27
    bool field28 = false;           // +0x28
    bool field29 = false;           // +0x29
    bool voice = false;             // +0x2a (a remote player's voice is set up when set)
    std::uint8_t field2b = 0;       // +0x2b
    bool field2c = false;           // +0x2c
    std::uint32_t peerInfo = 0;     // +0x30 the lobby's controller info (the local game: 0)
};

// The session's settings as the menus give them (+0x618, seven dwords; MA
// 0x001b18b0 takes a pointer to them, or uses its own defaults).
struct NetSessionSettings {
    std::int32_t gameType = 3;  // +0x00 (+0x618) the game type (MPGameType)
    std::int32_t points = 20;   // +0x04 (+0x61c) the score limit
    std::int32_t players = 8;   // +0x08 (+0x620) the most players
    std::int32_t timeLimit = 0; // +0x0c (+0x624) minutes, 0 for none
    std::int32_t field10 = 8;   // +0x10 (+0x628)
    std::int32_t field14 = 0;   // +0x14 (+0x62c)
    std::int32_t field18 = 0;   // +0x18 (+0x630) not in the defaults (see setUpSession)
};

class CD1Net {
public:
    // The modes (+0x358).
    static constexpr std::int32_t kSystemLink = 0;
    static constexpr std::int32_t kXboxLive = 1;
    static constexpr std::int32_t kLocal = 2;
    static constexpr int kPorts = 4;

    // MA 0x001b0600 CD1Net::Get: made on first use (MA 0x001b0240
    // CD1Net::CD1Net).
    static CD1Net& get();
    // OpenMA: the singleton deleted and the play mask, the local seed and the
    // tests' seed back to their start values (the original's process ends
    // with the relaunch).
    static void destroy();

    // MA 0x001b0240 CD1Net::CD1Net: the fields below as declared.
    CD1Net();
    ~CD1Net();
    CD1Net(const CD1Net&) = delete;
    CD1Net& operator=(const CD1Net&) = delete;

    // --- the session's set-up (the multiplayer menus) --------------------------------------
    // MA 0x001b1cc0 (unnamed; OpenMA: SetMode): the mode, +0x32d cleared;
    // outside the local game the lobby's mode (1 system link, 2 Xbox Live)
    // and its local players (the play mask); each port's name "undef", 'Mech
    // 0 and team 0; system link starts the LAN search (state 2), Xbox Live
    // logs on (state 7). True.
    bool setMode(std::int32_t mode);
    // MA 0x001b18b0 (named maybe_CD1Net::SetupSessionFromGameInfo): +0x5c8
    // cleared, the game type from the settings (or the defaults 3, 20, 8, 0,
    // 8, 0); a grinder (6) has no score or time limit. The local game keeps
    // the mission (+0x634) and the seven settings (+0x618), seeds its start
    // places from GetTickCount and gives each port 'Mech 0, team 0 and +0x690
    // set; the network modes host and advertise the game through the lobby
    // (pending). True.
    bool setUpSession(std::string_view mission, const char16_t* display, NetSessionSettings* settings);
    // MA 0x001af0a0 (unnamed; OpenMA: SetPortMech(port, mech, replace)): the
    // local game's table (+0x670); the network modes tell the peers
    // (pending). True.
    bool setPortMech(std::int32_t port, std::uint32_t mech, bool replace);
    // MA 0x001abb20 (unnamed; OpenMA: PortMech(port)): the local game's
    // table; the network modes ask the lobby's first peer (pending: 0).
    std::uint32_t portMech(std::int32_t port) const;

    // --- the session's players ------------------------------------------------------------------
    // MA 0x001ab570 (unnamed; OpenMA: ForEachPlayer(callback, context,
    // filter)): the callback on each player of the session until it answers
    // false (the answer). The local game passes each port of the play mask,
    // in port order when the mask's first port is the first slot's and in
    // reverse order otherwise, without filtering. The network modes sort the
    // lobby peers' controllers (MA 0x001a9f50) and pass those the filter
    // selects (0 and 2: the active ones, 1: all, numbered); OpenMA has no
    // lobby yet, which has no peers then (MA 0x00399df8 is 0 until the
    // messaging layer's initialisation), so the branch passes nobody.
    using PlayerCallback = bool (*)(NetPlayerRecord& record, void* context);
    bool forEachPlayer(PlayerCallback callback, void* context, std::int32_t filter);
    // MA 0x001b3090 (unnamed; OpenMA: CreatePlayers): CreateRemotePlayer for
    // each active player (filter 2). App::GameSession calls it before
    // App::LoadLevel. True.
    bool createPlayers();
    // MA 0x001b2cc0 CD1Net::CreateRemotePlayer(record, net), the iteration's
    // callback: see the header comment. True.
    static bool createRemotePlayer(NetPlayerRecord& record, void* net);
    // MA 0x001b2a90 CD1Net::PlaceStartingMechs (assembly read): each listed
    // player i gets the start point picked for seed + i (+0xd4) and its team;
    // the player, its vehicle and the vehicle's scene node go to the point's
    // position moved by half its random distance along the angle i * (2 pi /
    // players) (x along the sine, z along the cosine), the vehicle turned to
    // the point's orientation. Then StartSession's work and one scene update
    // (SceneMgr::Update(0)). True.
    bool placeStartingMechs();
    // MA 0x001b27b0 (unnamed; OpenMA: StartSession): no "it" player; game
    // type 4 (NotIT) picks one at random; +0x744 cleared. True.
    bool startSession();
    // MA 0x001acdd0 CD1Net::GetRandomSeed: the local game's seed
    // (0x0038982c), else the session's "rseed" (pending: 0).
    std::uint32_t randomSeed() const;
    // MA 0x001b28b0 (unnamed; OpenMA: PickStartPoint(seed, team)): among the
    // start points (MALevelStart's list) of no team or of team + 1, the
    // (seed mod count)-th; none such: the first start point. OpenMA: no start
    // point gives 0, a UID naming no entity counts as no team (the original
    // reads through both).
    static std::uint32_t pickStartPoint(std::uint32_t seed, std::int32_t team);
    // MA 0x001adbe0 (unnamed; OpenMA: FindPlayerByNetKey): the first listed
    // player whose key (+0xb4: the peer's global id * 256 + port + 1) is it.
    static engine::MoeEntity* findPlayerByNetKey(std::uint16_t key);

    // --- the match's start ------------------------------------------------------------------
    // MA 0x001a9ce0 (unnamed; OpenMA: HasTimeLimit): the local game's
    // setting (+0x624), else the session's (+0x5f0).
    bool hasTimeLimit() const;
    // MA 0x001aaca0 (unnamed; OpenMA: StartTimeLimit): +0x340 = 0, +0x34c
    // set, +0x33c = minutes * 60 (float), +0x344 = the game time (float).
    void startTimeLimit();
    // MA 0x001a9d30 (unnamed; OpenMA: TimeLeft): +0x33c - +0x340 (an x87
    // return).
    X87 timeLeft() const;
    // MA 0x001ac2b0, MA 0x001ac290 (unnamed; OpenMA: ResetVoice, StartVoice):
    // nothing in the local game; else the voice manager's (pending).
    void resetVoice();
    void startVoice();
    // MA 0x001af190 (unnamed; OpenMA: SendPlayerLoaded): nothing in the local
    // game; else a MsgPlayerByte with this console's global id to every peer
    // (pending). True.
    bool sendPlayerLoaded();

    // --- fields ---------------------------------------------------------------------------------
    std::int32_t gameType() const { return m_gameType; } // +0x350
    std::int32_t state() const { return m_state; }       // +0x354
    std::int32_t mode() const { return m_mode; }         // +0x358
    // +0x364, +0x368: the ports of the two profiles' players (-1 none).
    std::int32_t slot(int i) const { return m_slots[static_cast<std::size_t>(i & 1)]; }
    void setSlot(int i, std::int32_t port) { m_slots[static_cast<std::size_t>(i & 1)] = port; }
    AppNetListener* listener() const { return m_listener; } // +0x5f8
    void setListener(AppNetListener* listener) { m_listener = listener; }
    const NetSessionSettings& settings() const { return m_settings; } // +0x618
    const std::string& mission() const { return m_mission; }          // +0x634
    const std::u16string& portName(int port) const { return m_portNames[static_cast<std::size_t>(port & 3)]; }
    std::int32_t portTeam(int port) const { return m_portTeams[static_cast<std::size_t>(port & 3)]; }
    float timeLimitSeconds() const { return m_timeLimitSeconds; } // +0x33c
    float timeElapsed() const { return m_timeElapsed; }           // +0x340
    float timeLimitStart() const { return m_timeLimitStart; }     // +0x344
    bool timeLimitRunning() const { return m_timeLimitRunning; }  // +0x34c
    bool flag32d() const { return m_flag32d; }                    // +0x32d
    bool flag5c8() const { return m_flag5c8; }                    // +0x5c8
    std::uint8_t port690(int port) const { return m_port690[static_cast<std::size_t>(port & 3)]; }
    std::uint32_t field744() const { return m_field744; } // +0x744
    std::int32_t field35c() const { return m_field35c; }  // +0x35c

    // MA 0x0034e19c: the ports of this console's players (1: port 0 alone,
    // the image's value); MA 0x001a9ff0 sets it.
    static std::uint32_t playMask();
    static void setPlayMask(std::uint32_t mask);
    // MA 0x0038982c: the local game's start-place seed.
    static std::uint32_t localSeed();

    // --- OpenMA ---------------------------------------------------------------------------------
    // Development aid: OPENMA_DEBUG_NET_LOCAL=<pad mask> (1 = pad 1, 3 =
    // pads 1 and 2) makes a direct launch (-m:"<name>") of a multiplayer
    // level a local game of those pads; 0 when unset or not a mask of ports
    // 0-3. The original's direct launch never sets the session up: its mode
    // stays 0 with no lobby, its player iteration finds nobody and the level
    // has no player.
    static std::uint32_t debugLocalGameMask();
    // The set-up the split-screen menus leave for a local game of the pads
    // in `padMask` on `mission` (the level's path): the slots (+0x364,
    // +0x368, as MAMenuNetLan::Update sets them: the mask's first and second
    // ports), the mode (MA 0x001b1cc0 SetMode(2)), the play mask (MA
    // 0x001a9ff0), the session with the mission table's game type for the
    // level and the default settings (MA 0x001b18b0), and each port's first
    // allowed 'Mech for its profile (MA 0x000a1280 MAMenuNetLanLobby::Open).
    // The players keep SetMode's name "undef" (the menus give the profiles'
    // names).
    void setUpLocalGame(std::uint32_t padMask, std::string_view mission);
    // Tests: the local seed GetTickCount would give (none: World::tickCount,
    // or OPENMA_DEBUG_SEED as for the game RNG).
    static void setTickCountOverride(std::optional<std::uint32_t> ms);

private:
    static std::uint32_t tickCount();

    bool m_flag32d = false;                         // +0x32d (SetMode clears it)
    float m_timeLimitSeconds = 0.0f;                // +0x33c
    float m_timeElapsed = 0.0f;                     // +0x340
    float m_timeLimitStart = 0.0f;                  // +0x344
    bool m_timeLimitRunning = false;                // +0x34c
    std::int32_t m_gameType = 0;                    // +0x350
    std::int32_t m_state = 0;                       // +0x354
    std::int32_t m_mode = 0;                        // +0x358
    std::int32_t m_field35c = 0;                    // +0x35c (SetMode(1) clears it)
    std::array<std::int32_t, 2> m_slots = {0, 1};   // +0x364, +0x368
    bool m_flag5c8 = false;                         // +0x5c8 (setUpSession clears it)
    std::uint32_t m_sessionTimeLimit = 0;           // +0x5f0 the network session's time limit
    AppNetListener* m_listener = nullptr;           // +0x5f8
    NetSessionSettings m_settings;                  // +0x618
    std::string m_mission;                          // +0x634
    std::array<std::u16string, kPorts> m_portNames; // +0x640 (wide strings)
    // +0x670, +0x680, +0x690: not set by the constructor (SetMode and
    // setUpSession set them; OpenMA starts them at 0).
    std::array<std::uint32_t, kPorts> m_portMechs{}; // +0x670
    std::array<std::int32_t, kPorts> m_portTeams{};  // +0x680
    std::array<std::uint8_t, kPorts> m_port690{};    // +0x690
    std::uint32_t m_field744 = 0;                    // +0x744
};

} // namespace ma::game
