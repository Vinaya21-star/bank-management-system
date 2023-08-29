#include "current_account.hpp"

#include <limits>
#include <utility>

#include "bank_error.hpp"

CurrentAccount::CurrentAccount(int id, std::string owner,
                               std::int64_t overdraft_limit)
    : Account(id, std::move(owner)), overdraft_limit_(overdraft_limit) {
  if (overdraft_limit_ < 0) {
    throw BankError("the overdraft limit can't be negative");
  }
}

std::int64_t CurrentAccount::available() const {
  constexpr std::int64_t max = std::numeric_limits<std::int64_t>::max();
  // The true sum may not fit. No single withdrawal can be larger than max
  // anyway, so stopping there doesn't refuse anything it should allow.
  if (balance() > max - overdraft_limit_) {
    return max;
  }
  return balance() + overdraft_limit_;
}
