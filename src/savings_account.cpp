#include "savings_account.hpp"

#include <utility>

#include "bank_error.hpp"

SavingsAccount::SavingsAccount(int id, std::string owner,
                               std::int64_t yearly_rate_bp)
    : Account(id, std::move(owner)), yearly_rate_bp_(yearly_rate_bp) {
  // The upper limit catches typing mistakes and keeps the interest
  // calculation far away from overflow.
  if (yearly_rate_bp_ < 0 || yearly_rate_bp_ > 10'000) {
    throw BankError("the interest rate must be between 0% and 100%");
  }
}

void SavingsAccount::month_end() {
  const std::int64_t interest = monthly_interest(balance(), yearly_rate_bp_);
  // Small balances can round to nothing, and deposit refuses zero.
  if (interest > 0) {
    deposit(interest, TransactionType::Interest);
  }
}

std::int64_t monthly_interest(std::int64_t balance,
                              std::int64_t yearly_rate_bp) {
  // The exact answer is balance * rate / (10,000 basis points * 12 months).
  constexpr std::int64_t divisor = 10'000 * 12;
  // balance * rate could overflow, so handle the whole multiples of the
  // divisor and the remainder separately. The result is still exact.
  const std::int64_t whole = balance / divisor * yearly_rate_bp;
  const std::int64_t rest = balance % divisor * yearly_rate_bp;
  return whole + (rest + divisor / 2) / divisor;
}
