// Unit G40's pending stubs (G40Pending.h): each logs once (MA_PENDING) and
// returns a neutral value.
#include "game/net/G40Pending.h"

#include "core/Pending.h"

namespace ma::game::g40_pending {

// --- N03 ----------------------------------------------------------------------------------------

void CLobby_SetMode(std::int32_t /*mode*/) {
    MA_PENDING(0x001c4ba0, "CLobby::SetMode");
}

void CLobby_SetLocalPlayers(std::uint8_t /*mask*/) {
    MA_PENDING(0x001c5a40, "CLobby (the local players)");
}

void CLobby_SearchLanGames(bool /*on*/) {
    MA_PENDING(0x001c7410, "CLobby::SearchLanGames");
}

void CLobby_LogOn() {
    MA_PENDING(0x001c3510, "CLobby (the Xbox Live log-on)");
}

void CLobby_HostGame() {
    MA_PENDING(0x001c6d20, "CLobby::HostGame (the session hosted and advertised)");
}

std::uint32_t CMessagingLayer_PeerSlots() {
    MA_PENDING(0x001bcec0, "CMessagingLayer::Initialize (the peer slots 0x00399df8)");
    return 0;
}

std::uint32_t CLobby_PortMech(std::int32_t /*port*/) {
    MA_PENDING(0x001c4c80, "CLobby::GetPeer (a port's 'Mech)");
    return 0;
}

std::uint32_t CLobbyGameInfo_RandomSeed() {
    MA_PENDING(0x001ab210, "CD1Net::FindGameInfo (\"rseed\")");
    return 0;
}

// --- G41 ----------------------------------------------------------------------------------------

void Msg_SendPortMech(std::int32_t /*port*/, std::uint32_t /*mech*/, bool /*replace*/) {
    MA_PENDING(0x001abc80, "CD1Net::QueueToAllPeers (MsgPlayerSettingA)");
}

void Msg_SendPlayerLoaded() {
    MA_PENDING(0x001bd1c0, "CMessagingLayer::SendMessage (MsgPlayerByte)");
}

// --- NP:live ------------------------------------------------------------------------------------

void Voice_Reset() {
    MA_PENDING(0x001cd830, "(the voice decoders reset)");
}

void Voice_Start() {
    MA_PENDING(0x001ce440, "(the voice started)");
}

void Voice_AddRemotePlayer(std::int32_t /*team*/, std::uint32_t /*peerInfo*/) {
    MA_PENDING(0x001ce580, "(a remote player's voice)");
}

// --- G40 ----------------------------------------------------------------------------------------

void CD1Net_TrackEntity(engine::MoeEntity* /*entity*/, std::uint32_t /*arg*/) {
    MA_PENDING(0x001b0850, "CD1Net (the network game interface's slot 2)");
}

} // namespace ma::game::g40_pending
