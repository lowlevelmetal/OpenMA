#pragma once

// Calls of unit G40 (CD1Net) into original functions that are not ported yet
// (local/re/port/PLAN.md 4.7): the NAL lobby and messaging (N01-N03), the
// network message classes (G41), the voice manager (NP:live) and CD1Net's
// own network game interface (CD1Net+4, the rest of this unit). Each stub
// logs once (MA_PENDING) and returns a neutral value; the unit that ports
// the target replaces the stub's callers and deletes the stub (search for
// "MA_PENDING(0x<address>").

#include <cstdint>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game::g40_pending {

// --- N03: the lobby (CLobby 0x0038a058) ------------------------------------------------------------
// MA 0x001c4ba0 CLobby::SetMode(mode) (1 system link, 2 Xbox Live).
void CLobby_SetMode(std::int32_t mode);
// MA 0x001c5a40: the lobby's local players (the play mask's low byte).
void CLobby_SetLocalPlayers(std::uint8_t mask);
// MA 0x001c7410 CLobby::SearchLanGames(on).
void CLobby_SearchLanGames(bool on);
// MA 0x001c3510: the Xbox Live log-on (CD1Net+0x768, +0x360).
void CLobby_LogOn();
// MA 0x001c6d20 CLobby::HostGame and what SetupSessionFromGameInfo does with
// the hosted game (its game-info parameters, MA 0x001c6f50 AdvertiseGame,
// the per-port lobby state MA 0x001b27f0).
void CLobby_HostGame();
// MA 0x00399df8: the messaging layer's peer slots, the bound of the player
// iteration's lobby branch (0 until CMessagingLayer::Initialize).
std::uint32_t CMessagingLayer_PeerSlots();
// MA 0x001c4c80 CLobby::GetPeer(0) and CPeerInfo::GetControllerInfo(port)
// +0x68: a port's 'Mech in the lobby.
std::uint32_t CLobby_PortMech(std::int32_t port);
// MA 0x001ab210 CD1Net::FindGameInfo and CLobbyGameInfo's "rseed".
std::uint32_t CLobbyGameInfo_RandomSeed();

// --- G41: the messages ------------------------------------------------------------------------------
// The MsgPlayerSettingA (vtable 0x0031333c) MA 0x001af0a0 queues to every
// peer for a port's 'Mech (with `replace`, the queued ones removed first).
void Msg_SendPortMech(std::int32_t port, std::uint32_t mech, bool replace);
// The MsgPlayerByte (vtable 0x0031307c) MA 0x001af190 sends to every peer.
void Msg_SendPlayerLoaded();

// --- NP:live: the voice manager (0x00399b10) -----------------------------------------------------
// MA 0x001cd830 (the voice decoders reset), MA 0x001ce440 (the voice
// started).
void Voice_Reset();
void Voice_Start();
// CreateRemotePlayer's voice set-up of a remote player: MA 0x001cda80 (a
// voice slot for the team), MA 0x001aa390 and MA 0x001ce580.
void Voice_AddRemotePlayer(std::int32_t team, std::uint32_t peerInfo);

// --- G40: CD1Net's network game interface (CD1Net+4, vtable 0x00313618) ------------------------------
// slot 2 MA 0x001b0850: the entity's state is sent to the peers from now on
// (a 0x148-byte record of 16 channels at 0.2 s, in the list +0x608).
void CD1Net_TrackEntity(engine::MoeEntity* entity, std::uint32_t arg);

} // namespace ma::game::g40_pending
