#pragma once

// Volume::operator new (MA 0x0004c750, in unit E07's address range; the name
// table calls it SceneNode::SetBoundingVolumeFromSphere): the collision
// volumes of unit E18 (SphereVolume, OBBVolume, CompoundVolume) come from
// the "Math\Volume" heap, created on first use with the flag 0x1000. The
// game's volume factories (MA 0x00110750, 0x00110840, 0x0013b4d0) and the
// .bv parsers (SceneNode::ParseBoundingVolume and its helpers, which inline
// it) allocate through it, and so do the clones (MA 0x001fa830 and the
// others). Unit E18's BoundingVolume::operator new and delete call these.

#include <cstddef>

namespace ma::engine {

// MA 0x0004c750
void* volumeOperatorNew(std::size_t size);
void volumeOperatorDelete(void* p) noexcept;

} // namespace ma::engine
