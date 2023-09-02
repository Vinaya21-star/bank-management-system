#pragma once

#include "account.hpp"

// Earns interest and can't be overdrawn.
class SavingsAccount : public Account {
 public:
  // The rate is per year, in basis points: 250 means 2.50%.
  SavingsAccount(int id, std::string owner, std::int64_t yearly_rate_bp);

  std::int64_t available() const override { return balance(); }
  void month_end() override;
  std::string type_name() const override { return "savings"; }
  std::int64_t terms() const override { return yearly_rate_bp_; }

 private:
  std::int64_t yearly_rate_bp_;
};

// One month of interest on a balance of zero or more, rounded to the nearest
// cent with half a cent rounded up. Whole-number arithmetic only.
std::int64_t monthly_interest(std::int64_t balance,
                              std::int64_t yearly_rate_bp);
