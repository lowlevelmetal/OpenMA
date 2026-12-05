#pragma once

// mgCore's debug output and its Verify (boot map section 8): printf-style
// messages to the debugger (MA 0x00027a40-0x00027ac0) and the assertion that
// reports a failed condition and calls a hook instead of stopping
// (MA 0x0001efa0, 0x0001efb0). Retail builds keep both: a failed Verify
// prints its message and calls the hook App::Init installs (MA 0x000116c0,
// which relaunches the game).
//
// OpenMA sends the debugger output to the log at debug level; a failed
// Verify is also logged as a warning.

#if defined(__GNUC__) || defined(__clang__)
#define MA_ENGINE_PRINTF(formatIndex, firstArg) __attribute__((format(printf, formatIndex, firstArg)))
#else
#define MA_ENGINE_PRINTF(formatIndex, firstArg)
#endif

namespace ma::engine {

// The debug-output sink (the function pointer at 0x0033d910, initially
// Debug::Output), called with the text and 0.
using DebugOutputFn = void (*)(const char* text, int flags);
// The Verify hook (0x0033d8bc): the message, the source file and the line.
using VerifyHookFn = void (*)(const char* message, const char* file, int line);

// MA 0x00027ac0 Debug::Output: the text to the debugger (OutputDebugStringA).
// OpenMA: to the log at debug level, without its last line break.
void debugOutput(const char* text, int flags = 0);
// OpenMA: replaces the sink at 0x0033d910 and returns the previous one
// (nullptr restores Debug::Output). Nothing in the original sets it.
DebugOutputFn setDebugOutput(DebugOutputFn sink);

// MA 0x00027a80 DebugPrintf: formats into a 1 KiB buffer (at most 1020
// characters, _vsnprintf's limit 0x3fc) and passes it to the sink.
void debugPrintf(const char* format, ...) MA_ENGINE_PRINTF(1, 2);
// MA 0x00027a40 Debug::Printf: the same, straight to the debugger rather than
// through the sink. Memory::DumpStats prints with it by default.
void debugPrintfDirect(const char* format, ...) MA_ENGINE_PRINTF(1, 2);

// MA 0x0001efa0 SetVerifyHook: installs the hook and returns the previous one.
VerifyHookFn setVerifyHook(VerifyHookFn hook);
// MA 0x0001efb0 Verify: prints
//   <file>(<line>) : *** Verify failure ***  "<message>" \n
// through DebugPrintf, then calls the hook if one is installed. It does not
// stop: the caller carries on.
void verify(const char* message, const char* file, int line);

} // namespace ma::engine
