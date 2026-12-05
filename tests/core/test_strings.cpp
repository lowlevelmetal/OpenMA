// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "core/StringUtil.h"

#include <gtest/gtest.h>

using namespace ma;

TEST(StringUtil, NormalizeVirtualPath) {
    EXPECT_EQ(str::normalizeVirtualPath("Media\\Sound.XSB"), "media/sound.xsb");
    EXPECT_EQ(str::normalizeVirtualPath("/Movie//PAL/./x/../Attract.bik/"), "movie/pal/attract.bik");
    EXPECT_EQ(str::normalizeVirtualPath(".."), "");
}

TEST(StringUtil, ParseNumbers) {
    EXPECT_EQ(str::parseInt(" 42 "), 42);
    EXPECT_EQ(str::parseInt("-0x10"), -16);
    EXPECT_FALSE(str::parseInt("4x2"));
    EXPECT_DOUBLE_EQ(*str::parseDouble("+1.5"), 1.5);
    EXPECT_EQ(str::parseBool("Yes"), true);
}
