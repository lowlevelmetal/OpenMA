#pragma once

// The vertex programs and declarations the game's code passes to the
// renderer by address (census map 4.12): the original points at its own
// .data; OpenMA reads them from the user's executable as data (xgfx's
// EmbeddedShaders.h), never keeping their bytes. The application gives the
// executable with the game source it runs on (setGameExecutable, from
// app::Context::useGameSource; tests give their own); code that passed the
// address 0x00345bf0 calls embeddedVertexProgram(0x00345bf0) instead.

#include <cstdint>
#include <memory>

namespace ma::xgfx {
class XbeImage;
}

namespace ma::engine {

// OpenMA: the executable the programs are read from (null: none), which
// drops what was read from the previous one.
void setGameExecutable(std::shared_ptr<const xgfx::XbeImage> xbe);
const xgfx::XbeImage* gameExecutable();

// OpenMA: the program's words (the XVU header, then the instructions), read
// once and kept; null without an executable or when the address holds no
// valid program.
const std::uint32_t* embeddedVertexProgram(std::uint32_t address);
// OpenMA: a declaration's tokens up to D3DVSD_END; null as above.
const std::uint32_t* embeddedDeclaration(std::uint32_t address);

} // namespace ma::engine
