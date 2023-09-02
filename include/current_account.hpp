#pragma once

#include "account.hpp"

// Can go below zero, down to a fixed overdraft limit.
class CurrentAccount : public Account {
 public:
  // The limit is a positive number of cents: 50000 allows a balance of -500.00.
  CurrentAccount(int id, std::string owner, std::int64_t overdraft_limit);

  std::int64_t available() const override;
  void month_end() override {}  // no interest and no fees
  std::string type_name() const override { return "current"; }
  std::int64_t terms() const override { return overdraft_limit_; }

 private:
  std::int64_t overdraft_limit_;
};
