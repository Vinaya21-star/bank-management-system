#include "money.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>

namespace {

TEST(ParseMoney, AcceptsUpToTwoDecimals) {
  EXPECT_EQ(parse_money("12"), 1200);
  EXPECT_EQ(parse_money("12.3"), 1230);
  EXPECT_EQ(parse_money("12.34"), 1234);
  EXPECT_EQ(parse_money("0.10"), 10);
  EXPECT_EQ(parse_money("0.05"), 5);
  EXPECT_EQ(parse_money("0"), 0);
  EXPECT_EQ(parse_money("007"), 700);
}

TEST(ParseMoney, RejectsEverythingElse) {
  for (const char* text :
       {"", ".", ".5", "5.", "1.234", "1,50", "1,000", "-5", "+5", "5-", "1.-5",
        "abc", "12abc", "1 2", "1.2.3", "1e3", " 5", "0x10"}) {
    EXPECT_EQ(parse_money(text), std::nullopt) << "'" << text << "'";
  }
}

TEST(ParseMoney, RejectsAmountsTooLargeToStore) {
  EXPECT_EQ(parse_money("92233720368547758.07"),
            std::numeric_limits<std::int64_t>::max());
  EXPECT_EQ(parse_money("92233720368547758.08"), std::nullopt);
  EXPECT_EQ(parse_money("99999999999999999999999999"), std::nullopt);
}

TEST(FormatMoney, AlwaysShowsTwoDecimals) {
  EXPECT_EQ(format_money(0), "0.00");
  EXPECT_EQ(format_money(5), "0.05");
  EXPECT_EQ(format_money(1230), "12.30");
  EXPECT_EQ(format_money(-5), "-0.05");
  EXPECT_EQ(format_money(-123456), "-1234.56");
}

TEST(FormatMoney, HandlesTheLargestAndSmallestValues) {
  EXPECT_EQ(format_money(std::numeric_limits<std::int64_t>::max()),
            "92233720368547758.07");
  EXPECT_EQ(format_money(std::numeric_limits<std::int64_t>::min()),
            "-92233720368547758.08");
}

}  // namespace
