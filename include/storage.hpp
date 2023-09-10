#pragma once

#include <filesystem>
#include <utility>

#include "bank.hpp"

// Saves a bank to a text file and loads it again. This is the one place that
// has to know every account type by name, to build the right one when loading.
//
// The file holds one record per line (record.hpp describes the encoding):
//   bank,<format version>,<next account number>
//   account,<number>,<type>,<terms>,<owner>
//   transaction,<number>,<type>,<cents>,<time>,<balance afterwards>
//   end,<number of lines before this one>
class Storage {
 public:
  explicit Storage(std::filesystem::path path) : path_(std::move(path)) {}

  // A file that doesn't exist gives an empty bank. A file with any damaged,
  // missing or repeated line throws StorageError naming the line, and nothing
  // is loaded: skipping the line would lose money or history without anybody
  // noticing, and the next save would make that permanent. The file itself is
  // never changed by loading.
  Bank load() const;

  // Throws StorageError if it fails. Even then, or if the program is killed
  // half way, the file holds one complete version: the old one or the new one.
  void save(const Bank& bank) const;

 private:
  std::filesystem::path path_;
};
