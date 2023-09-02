#include "record.hpp"

#include <cstdint>
#include <format>

#include "storage_error.hpp"

namespace {

// 32-bit FNV-1a: a short, well-known hash. It is there to notice accidents
// such as a changed digit, not to stop somebody who edits the file on purpose.
std::string checksum(const std::string& text) {
  std::uint32_t hash = 2166136261U;
  for (unsigned char byte : text) {
    hash ^= byte;
    hash *= 16777619U;
  }
  return std::format("{:08x}", hash);
}

std::string escape(const std::string& field) {
  std::string result;
  for (char c : field) {
    switch (c) {
      case '\\':
        result += "\\\\";
        break;
      case ',':
        result += "\\c";
        break;
      case '\n':
        result += "\\n";
        break;
      case '\r':
        result += "\\r";
        break;
      default:
        result += c;
    }
  }
  return result;
}

std::string unescape(const std::string& field) {
  std::string result;
  for (std::size_t i = 0; i < field.size(); ++i) {
    if (field[i] != '\\') {
      result += field[i];
      continue;
    }
    ++i;  // look at the character after the backslash
    const char code = i < field.size() ? field[i] : '\0';
    switch (code) {
      case '\\':
        result += '\\';
        break;
      case 'c':
        result += ',';
        break;
      case 'n':
        result += '\n';
        break;
      case 'r':
        result += '\r';
        break;
      default:
        throw StorageError("unknown escape sequence");
    }
  }
  return result;
}

}  // namespace

std::string encode_record(const std::vector<std::string>& fields) {
  std::string line;
  for (const std::string& field : fields) {
    line += escape(field) + ",";
  }
  return line + checksum(line);
}

std::vector<std::string> decode_record(const std::string& line) {
  const std::size_t last_comma = line.rfind(',');
  if (last_comma == std::string::npos) {
    throw StorageError("the line is incomplete");
  }
  const std::string body = line.substr(0, last_comma + 1);
  if (line.substr(last_comma + 1) != checksum(body)) {
    throw StorageError("the checksum doesn't match");
  }

  // Every field in the body ends with a comma, including the last.
  std::vector<std::string> fields;
  std::size_t start = 0;
  while (start < body.size()) {
    const std::size_t comma = body.find(',', start);
    fields.push_back(unescape(body.substr(start, comma - start)));
    start = comma + 1;
  }
  return fields;
}
