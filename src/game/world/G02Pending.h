#pragma once

// Calls of unit G02 into original functions that are not ported yet
// (local/re/port/PLAN.md 4.7). Each stub logs once (MA_PENDING) and returns a
// neutral value; the unit that ports the target replaces the stub's callers
// and deletes the stub (search for "MA_PENDING(0x<address>").
//
// G02 is the game's integrator: the World and the Game reach into almost
// every other system. Where the original reads or writes a field of an object
// whose class is not ported yet, the stub is an accessor named after the
// class and the field, and cites the class's constructor (or its singleton
// getter), so that the unit porting the class finds it with the same search.
// Entities are passed as engine::MoeEntity (every MA entity class is one);
// other objects of unported classes are opaque pointers of forward-declared
// classes.

#include "core/Vector.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
class DBNodeDB;
class SceneNode;
class SDS;
class mgD3DRenderer;
class SoundMgr;
class TextManager;
class TextTable;
class FontManager;
class mgFont;
class TextWriter;
class Sprite2DMgr;
class mgMesh;
namespace mgfx {
class Manager;
class Module;
class ParticleModule;
class StdCtrlModule;
} // namespace mgfx
} // namespace ma::engine

namespace ma::game {

class LoadingScreen;
class ResourceCache;
class PlayerController;

class MAAIBrain; // G11
class MechArmor; // G07

namespace g02_pending {

using engine::MoeEntity;

// --- vfs: the content cache (files.md: not in the vfs foundation yet) ------------------
// MA 0x00024590 FileManager::SetContentCacheEnabled, MA 0x00025d30
// ContentCache::Clear.
void FileManager_SetContentCacheEnabled(bool on);
void ContentCache_Clear();

// --- G13 roads ---------------------------------------------------------------------------------
// MA 0x001206c0 (filed under G13 by the plan; GameRandom's destructor, ported here).

// --- G35 menus ------------------------------------------------------------------------------------------
// (The MP mission table's string helpers MA 0x000aad90 / 0x000aae40 and
// 0x00092010 / 0x000923d0 are STLport's wstring assignments: std::u16string.)

} // namespace g02_pending
} // namespace ma::game
