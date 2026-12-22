#pragma once

#include "account.hpp"

// Can't be overdrawn.
class SavingsAccount : public Account {
 public:
  using Account::Account;

  std::int64_t available() const override { return balance(); }
};
