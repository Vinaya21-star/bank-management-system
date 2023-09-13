#pragma once

#include <unistd.h>

#include <filesystem>
#include <string>
#include <system_error>

// An empty directory that is removed again at the end of the test.
class TemporaryDirectory {
 public:
  // The process number keeps tests that run at the same time apart.
  TemporaryDirectory()
      : path_(std::filesystem::temp_directory_path() /
              ("bank_test_" + std::to_string(::getpid()))) {
    std::filesystem::create_directories(path_);
  }
  ~TemporaryDirectory() {
    std::error_code ignored;  // a destructor must not throw
    std::filesystem::remove_all(path_, ignored);
  }
  TemporaryDirectory(const TemporaryDirectory&) = delete;
  TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

  const std::filesystem::path& path() const { return path_; }

 private:
  std::filesystem::path path_;
};
