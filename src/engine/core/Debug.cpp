#include "engine/core/Debug.h"

#include "core/Log.h"

#include <cstdarg>
#include <cstdio>
#include <string_view>

namespace ma::engine {

namespace {

// The buffer of DebugPrintf and Debug::Printf: 0x400 bytes, of which
// _vsnprintf may fill 0x3fc.
constexpr int kPrintfLimit = 0x3fc;

DebugOutputFn s_output = nullptr;    // 0x0033d910 (null: Debug::Output)
VerifyHookFn s_verifyHook = nullptr; // 0x0033d8bc

// _vsnprintf(buffer, 0x3fc, ...): at most 0x3fc characters. When the text is
// longer the original's buffer is not terminated by _vsnprintf; the port ends
// it there.
void formatInto(char (&buffer)[kPrintfLimit + 1], const char* format, std::va_list args) {
    const int n = std::vsnprintf(buffer, sizeof(buffer), format, args);
    if (n < 0)
        buffer[0] = '\0';
}

} // namespace

// MA 0x00027ac0 Debug::Output
void debugOutput(const char* text, int /*flags*/) {
    std::string_view line = text ? text : "";
    if (!line.empty() && line.back() == '\n')
        line.remove_suffix(1);
    log::debug("mgcore: {}", line);
}

DebugOutputFn setDebugOutput(DebugOutputFn sink) {
    const DebugOutputFn previous = s_output ? s_output : &debugOutput;
    s_output = sink;
    return previous;
}

// MA 0x00027a80 DebugPrintf
void debugPrintf(const char* format, ...) {
    char buffer[kPrintfLimit + 1];
    std::va_list args;
    va_start(args, format);
    formatInto(buffer, format, args);
    va_end(args);
    (s_output ? s_output : &debugOutput)(buffer, 0);
}

// MA 0x00027a40 Debug::Printf
void debugPrintfDirect(const char* format, ...) {
    char buffer[kPrintfLimit + 1];
    std::va_list args;
    va_start(args, format);
    formatInto(buffer, format, args);
    va_end(args);
    debugOutput(buffer);
}

// MA 0x0001efa0 SetVerifyHook
VerifyHookFn setVerifyHook(VerifyHookFn hook) {
    const VerifyHookFn previous = s_verifyHook;
    s_verifyHook = hook;
    return previous;
}

// MA 0x0001efb0 Verify
void verify(const char* message, const char* file, int line) {
    if (!message)
        message = "";
    if (!file)
        file = "";
    debugPrintf("%s(%d) : *** Verify failure ***  \"%s\" \n", file, line, message);
    // OpenMA: the debugger output is at debug level; a failure is worth more.
    log::warn("mgcore: verify failed at {}({}): {}", file, line, message);
    if (s_verifyHook)
        s_verifyHook(message, file, line);
}

} // namespace ma::engine
