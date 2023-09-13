#pragma once

#include <cstdint>
#include <optional>
#include <string>

// Converts between what people type, such as "12.34", and whole cents. Neither
// direction goes through a floating-point number.

// Accepts "12", "12.3" and "12.34". Anything else gives nothing, including
// signs, a third decimal and amounts too large to store.
std::optional<std::int64_t> parse_money(const std::string& text);

// Always shows two decimals: 5 gives "0.05" and -123456 gives "-1234.56".
std::string format_money(std::int64_t cents);
