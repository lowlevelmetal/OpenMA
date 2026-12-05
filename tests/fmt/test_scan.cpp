#include "fmt/Scan.h"

#include <gtest/gtest.h>

#include <string>

using namespace ma::fmt;

TEST(Scan, IntegersInEveryBase) {
    int d = 0;
    unsigned x = 0;
    int i = 0;
    EXPECT_EQ(scan(" -42", "%d", &d), 1);
    EXPECT_EQ(d, -42);
    EXPECT_EQ(scan("0x00ff", "%x", &x), 1);
    EXPECT_EQ(x, 0xffu);
    EXPECT_EQ(scan("1F", "%x", &x), 1);
    EXPECT_EQ(x, 0x1fu);
    EXPECT_EQ(scan("0x10", "%i", &i), 1);
    EXPECT_EQ(i, 16);
    EXPECT_EQ(scan("010", "%i", &i), 1);
    EXPECT_EQ(i, 8);
    // 32-bit accumulation wraps, as the 2002 runtime's did.
    EXPECT_EQ(scan("4294967297", "%d", &d), 1);
    EXPECT_EQ(d, 1);
}

TEST(Scan, ShortTargetsTakeTheHLength) {
    short a = 0;
    unsigned short code = 0;
    unsigned short flags = 0;
    EXPECT_EQ(scan(" 0x0041, 0x0002, -3", " %hx, %hx, %hd", &code, &flags, &a), 3);
    EXPECT_EQ(code, 0x41);
    EXPECT_EQ(flags, 2);
    EXPECT_EQ(a, -3);
    // A conversion whose target has the wrong type stops the scan.
    int wide = 0;
    EXPECT_EQ(scan("5", "%hd", &wide), 0);
}

TEST(Scan, Floats) {
    float f[4] = {};
    EXPECT_EQ(scan("0.4687500000, -1, 2.5e-1, .5", "%f, %f, %f, %f", &f[0], &f[1], &f[2], &f[3]), 4);
    EXPECT_EQ(f[0], 0.46875f);
    EXPECT_EQ(f[1], -1.0f);
    EXPECT_EQ(f[2], 0.25f);
    EXPECT_EQ(f[3], 0.5f);
    // Rounded once to float, not through double.
    EXPECT_EQ(scan("0.1", "%f", &f[0]), 1);
    EXPECT_EQ(f[0], 0.1f);
    double d = 0.0;
    EXPECT_EQ(scan("0.1", "%lf", &d), 1);
    EXPECT_EQ(d, 0.1);
    // An exponent without digits is not part of the number.
    std::string rest;
    EXPECT_EQ(scan("3e+x", "%f%s", &f[0], &rest), 2);
    EXPECT_EQ(f[0], 3.0f);
    EXPECT_EQ(rest, "e+x");
    // No "inf" or "nan".
    EXPECT_EQ(scan("inf", "%f", &f[0]), 0);
}

TEST(Scan, StringsAndScansets) {
    std::string s;
    std::string t;
    EXPECT_EQ(scan("  Arial Reg", "%s", &s), 1);
    EXPECT_EQ(s, "Arial");
    EXPECT_EQ(scan(" \"ArialReg20_01.tif\"\t", " \"%[^\"]", &s), 1);
    EXPECT_EQ(s, "ArialReg20_01.tif");
    EXPECT_EQ(scan("abc123", "%[a-c]%[0-9]", &s, &t), 2);
    EXPECT_EQ(s, "abc");
    EXPECT_EQ(t, "123");
    EXPECT_EQ(scan("abcdef", "%3s", &s), 1);
    EXPECT_EQ(s, "abc");
    char c = 0;
    EXPECT_EQ(scan(" x", "%c", &c), 1);
    EXPECT_EQ(c, ' ');
}

TEST(Scan, ResultCountsAssignmentsAndMinusOneForNoInput) {
    int a = 0;
    int b = 0;
    EXPECT_EQ(scan("", "%d", &a), -1);
    EXPECT_EQ(scan("   ", " %d", &a), -1);
    EXPECT_EQ(scan("x", "%d", &a), 0);
    EXPECT_EQ(scan("7", "%d, %d", &a, &b), 1);
    EXPECT_EQ(a, 7);
    EXPECT_EQ(scan("7, 8", "%d, %d", &a, &b), 2);
    EXPECT_EQ(b, 8);
    EXPECT_EQ(scan("1 2", "%*d %d", &a), 1);
    EXPECT_EQ(a, 2);
    EXPECT_EQ(scan("50%", "%d%%", &a), 1);
}
