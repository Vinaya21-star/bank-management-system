#pragma once

#include <charconv>
#include <optional>
#include <string>
#include <system_error>

// Reads a whole number, for example parse_integer<int>("42"). The entire text
// must be the number and it must fit the type; "", "12x", " 1" and
// "99999999999" (as an int) give nothing. Unlike std::stoi it doesn't stop
// quietly at the first letter.
template <typename Integer>
std::optional<Integer> parse_integer(const std::string& text) {
  Integer value = 0;
  const char* end = text.data() + text.size();
  const auto [stopped_at, error] = std::from_chars(text.data(), end, value);
  if (error != std::errc() || stopped_at != end) {
    return std::nullopt;
  }
  return value;
}
