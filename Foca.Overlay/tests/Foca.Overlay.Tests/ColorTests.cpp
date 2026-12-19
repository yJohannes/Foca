#include "pch.h"

#include <gtest/gtest.h>

#include "Core/Color.h"

using Foca::Core::ParseHexColor;


TEST(ParseHexColor, ReadsRedGreenBlueInAnyCase)
{
    EXPECT_EQ(ParseHexColor("#12aBfF"), RGB(0x12, 0xAB, 0xFF));
    EXPECT_EQ(ParseHexColor("#000000"), RGB(0, 0, 0));
}

class InvalidColor : public testing::TestWithParam<const char*> {};

TEST_P(InvalidColor, ReturnsNulloptInsteadOfThrowing)
{
    EXPECT_EQ(ParseHexColor(GetParam()), std::nullopt);
}

INSTANTIATE_TEST_SUITE_P(ParseHexColor, InvalidColor, testing::Values(
    "", "#", "#123", "112233", "#80112233", "#GG0000", "#-12345", "#+12345", "#0x1234", "#12345 "));
