#pragma once

#include <stdexcept>

// Thrown when the data file can't be read, understood or written.
class StorageError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};
