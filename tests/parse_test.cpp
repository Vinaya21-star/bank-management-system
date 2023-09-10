#include "parse.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>

namespace {

TEST(ParseInteger, AcceptsWholeNumbersThatFit) {
  EXPECT_EQ(parse_integer<int>("0"), 0);
  EXPECT_EQ(parse_integer<int>("-42"), -42);
  EXPECT_EQ(parse_integer<int>("2147483647"), 2147483647);
  EXPECT_EQ(parse_integer<std::int64_t>("9223372036854775807"),
            std::numeric_limits<std::int64_t>::max());
}

TEST(ParseInteger, RejectsEverythingElse) {
  for (const char* text : {"", " ", "abc", "12x", "x12", "1 2", " 1", "1 ",
                           "+1", "1.0", "-", "2147483648", "99999999999999"}) {
    EXPECT_EQ(parse_integer<int>(text), std::nullopt) << "'" << text << "'";
  }
  EXPECT_EQ(parse_integer<std::int64_t>("9223372036854775808"), std::nullopt);
}

}  // namespace
