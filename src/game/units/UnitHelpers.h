#pragma once

// Helpers the unit classes of unit G10 share (MAPerson, MAFlyer, MATurret,
// MATank, MAVehicle, MAElemental): the slot bodies several of their vtables
// point at, and OpenMA's typed access to what the original reads through
// fixed offsets.

#include "engine/moe/MoeEntity.h"

namespace ma::engine {
class AnimNode;
class MoeMsg;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MACorporal;
class MAMover;

// The entity whose message interface (+0x24) sent the message (the original
// subtracts 0x24 from the sender, null staying null).
engine::MoeEntity* unitSenderEntity(const engine::MoeMsg& msg);

// The model's node (MACorporal +0xac) as the animation node whose
// animation-control interface (+0x160) the units' animation code calls.
// OpenMA: null when the node is no animation node; the original reads the
// interface whatever the node is (its models always have one).
engine::AnimNode* unitAnimNode(engine::SceneNode* node);

// MA 0x00137f50 (named MAEntityShared_IsValidParent_137f50; slot 3 of
// MAPerson and MATurret): false without a parent, true under any
// MACorporal (a building's roof), otherwise MAMover::IsValidParent.
bool unitIsValidParentOnCorporal(MAMover& self, engine::MoeEntity* parent);

// MA 0x00137910 (slot 3 of MAFlyer, MAElemental, MATank, MAVehicle and
// MAMech): false without a parent, otherwise MAMover::IsValidParent (which
// tests the parent again).
bool unitIsValidParent(MAMover& self, engine::MoeEntity* parent);

// MA 0x00137980 (slot 21 of MAFlyer and MAElemental): MACorporal's
// SyncModelToBody, its answer dropped; true.
bool unitSyncModelToBody(MACorporal& self, std::uint32_t dtMs);

// MA 0x00138150 MATurret::FindTrackNodesCallback and MA 0x00139980
// MATank::FindTrackNodesCallback (a post-order traversal callback, the unit
// as the context): an MAModSubObjectState (unit G25) whose flags (+0xe0)
// have bit 0 gives its node (slot 29) as the turret's node, bit 1 as the
// barrel's. Always true. The two originals differ only in the unit's offsets.
bool unitFindTrackNodes(engine::MoeEntity& entity, engine::SceneNode*& turretNode,
                        engine::SceneNode*& barrelNode);

} // namespace ma::game
