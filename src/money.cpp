#include "money.hpp"

#include <algorithm>
#include <format>

#include "parse.hpp"

namespace {

bool only_digits(const std::string& text) {
  return std::all_of(text.begin(), text.end(),
                     [](char c) { return c >= '0' && c <= '9'; });
}

}  // namespace

std::optional<std::int64_t> parse_money(const std::string& text) {
  const std::size_t point = text.find('.');
  const std::string whole = text.substr(0, point);
  std::string cents = "00";
  if (point != std::string::npos) {
    cents = text.substr(point + 1);
    if (cents.size() == 1) {
      cents += '0';  // 12.3 means 12.30
    }
  }
  if (whole.empty() || cents.size() != 2 || !only_digits(whole + cents)) {
    return std::nullopt;
  }
  // Without the point, "12.34" is simply the number of cents: 1234.
  return parse_integer<std::int64_t>(whole + cents);
}

std::string format_money(std::int64_t cents) {
  // Unsigned, because the smallest int64_t has no positive counterpart.
  std::uint64_t size = static_cast<std::uint64_t>(cents);
  if (cents < 0) {
    size = 0 - size;
  }
  return std::format("{}{}.{:02}", cents < 0 ? "-" : "", size / 100,
                     size % 100);
}
