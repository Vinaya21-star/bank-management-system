#pragma once

#include <stdexcept>

// Thrown when a request breaks a rule of the bank, such as withdrawing too
// much. The message is written for the person using the program.
class BankError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};
