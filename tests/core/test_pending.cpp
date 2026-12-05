// MA_PENDING, the stub of a call into a function not ported yet (core/Pending.h).
#include "core/Log.h"
#include "core/Pending.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace ma;

namespace {

// Two stubs, as a unit's <UnitId>Pending.cpp has them: one per target, each
// returning its neutral value.
int stubA() {
    MA_PENDING(0x7fff0001, "Test::A");
    return 0;
}

bool stubB() {
    MA_PENDING(0x7fff0002, "Test::B");
    return false;
}

} // namespace

TEST(Pending, ReportsEachCallSiteOnce) {
    std::vector<std::string> lines;
    const log::Level was = log::level();
    log::setLevel(log::Level::Warn);
    const int sink = log::addSink([&lines](log::Level lvl, std::string_view line) {
        if (lvl == log::Level::Warn && line.find("pending:") != std::string_view::npos)
            lines.emplace_back(line);
    });
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(stubA(), 0);
        EXPECT_FALSE(stubB());
    }
    log::removeSink(sink);
    log::setLevel(was);

    ASSERT_EQ(lines.size(), 2u);
    EXPECT_NE(lines[0].find("pending: 0x7fff0001 Test::A"), std::string::npos) << lines[0];
    EXPECT_NE(lines[1].find("pending: 0x7fff0002 Test::B"), std::string::npos) << lines[1];
    EXPECT_TRUE(pending::wasReported(0x7fff0001));
    EXPECT_TRUE(pending::wasReported(0x7fff0002));
    EXPECT_FALSE(pending::wasReported(0x7fff0003));
    const auto all = pending::reported();
    EXPECT_EQ(std::count(all.begin(), all.end(), 0x7fff0001u), 1);
}

// The address is written with eight hex digits, so that a search for
// "MA_PENDING(0x<address>" finds the stub, and the log line has the same form.
TEST(Pending, LogsTheAddressWithEightDigits) {
    std::vector<std::string> lines;
    const int sink = log::addSink([&lines](log::Level, std::string_view line) { lines.emplace_back(line); });
    pending::report(0x000f3990, "MAMech::Update");
    log::removeSink(sink);
    ASSERT_FALSE(lines.empty());
    EXPECT_NE(lines.back().find("pending: 0x000f3990 MAMech::Update"), std::string::npos) << lines.back();
}
