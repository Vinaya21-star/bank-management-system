#include "record.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "storage_error.hpp"

namespace {

using Fields = std::vector<std::string>;

TEST(Record, IsReadableTextWithAChecksum) {
  // The checksum was calculated separately, outside this program. A fixed line
  // here also means the file format can't change without a test failing.
  EXPECT_EQ(encode_record({"A", "1", "savings", "250", "Rao, Asha"}),
            "A,1,savings,250,Rao\\c Asha,b2df7bfd");
}

TEST(Record, AwkwardFieldsComeBackUnchanged) {
  const std::vector<Fields> cases = {
      {"plain"},
      {"Rao, Asha", "two\nlines", "carriage\r\nreturn"},
      {"back\\slash", "\\n is not a line break", "ends with \\"},
      {"", "", ""},
      {",", "\n", "\\", "\\c", "\\,"},
      {"Zoë", "अनु"},
      {std::string("zero\0byte", 9)},
  };
  for (const Fields& fields : cases) {
    const std::string line = encode_record(fields);
    EXPECT_EQ(line.find('\n'), std::string::npos) << line;
    EXPECT_EQ(decode_record(line), fields) << line;
  }
}

TEST(Record, NoticesEveryChangedCharacter) {
  const std::string line = encode_record({"A", "12", "Rao, Asha"});
  for (std::size_t i = 0; i < line.size(); ++i) {
    std::string damaged = line;
    damaged[i] = damaged[i] == '7' ? '8' : '7';
    EXPECT_THROW(decode_record(damaged), StorageError) << damaged;
  }
}

TEST(Record, NoticesACutOffLine) {
  const std::string line = encode_record({"A", "12", "Rao, Asha"});
  for (std::size_t length = 0; length < line.size(); ++length) {
    EXPECT_THROW(decode_record(line.substr(0, length)), StorageError) << length;
  }
}

}  // namespace
