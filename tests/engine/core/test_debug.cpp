// mgCore's debug output and Verify (engine/core/Debug.h): the Verify text,
// the hook, the sink and the 1020-character limit of DebugPrintf.
#include "engine/core/Debug.h"

#include <gtest/gtest.h>

#include <string>

using namespace ma::engine;

namespace {

std::string& lastOutput() {
    static std::string text;
    return text;
}

void sink(const char* text, int) {
    lastOutput() = text;
}

struct HookCall {
    std::string message;
    std::string file;
    int line = 0;
    int calls = 0;
};

HookCall& hookCall() {
    static HookCall call;
    return call;
}

void hook(const char* message, const char* file, int line) {
    hookCall().message = message;
    hookCall().file = file;
    hookCall().line = line;
    ++hookCall().calls;
}

} // namespace

// MA 0x0001efb0 Verify, MA 0x0001efa0 SetVerifyHook, MA 0x00027a80 DebugPrintf
TEST(EngineDebug, VerifyPrintsAndCallsTheHook) {
    const DebugOutputFn previousSink = setDebugOutput(&sink);
    const VerifyHookFn previousHook = setVerifyHook(&hook);
    EXPECT_EQ(previousHook, nullptr);
    hookCall() = {};
    verify("Requesting too much memory!", "c:\\mrmake\\buildCore\\src\\mgCore\\Memory.cpp", 0x117);
    EXPECT_EQ(lastOutput(), "c:\\mrmake\\buildCore\\src\\mgCore\\Memory.cpp(279) : *** Verify failure ***  "
                            "\"Requesting too much memory!\" \n");
    EXPECT_EQ(hookCall().calls, 1);
    EXPECT_EQ(hookCall().message, "Requesting too much memory!");
    EXPECT_EQ(hookCall().line, 0x117);
    EXPECT_EQ(setVerifyHook(previousHook), &hook);
    verify("again", "f", 1);
    EXPECT_EQ(hookCall().calls, 1);
    setDebugOutput(previousSink);
}

TEST(EngineDebug, PrintfLimit) {
    const DebugOutputFn previousSink = setDebugOutput(&sink);
    const std::string longText(2000, 'x');
    debugPrintf("%s", longText.c_str());
    EXPECT_EQ(lastOutput().size(), 0x3fcu);
    debugPrintf("%d-%s", 42, "z");
    EXPECT_EQ(lastOutput(), "42-z");
    setDebugOutput(previousSink);
}
