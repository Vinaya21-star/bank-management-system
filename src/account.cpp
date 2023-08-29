#include "account.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

#include "bank_error.hpp"

namespace {

void require_positive(std::int64_t cents) {
  if (cents <= 0) {
    throw BankError("the amount must be more than zero");
  }
}

}  // namespace

Account::Account(int id, std::string owner)
    : id_(id), owner_(std::move(owner)) {
  if (id_ <= 0) {
    throw BankError("an account number must be more than zero");
  }
  if (owner_.empty()) {
    throw BankError("the owner's name can't be empty");
  }
}

void Account::check_deposit(std::int64_t cents) const {
  require_positive(cents);
  // Signed overflow is undefined, so compare before adding. With a balance of
  // zero or less the sum always fits, and max - balance_ could itself overflow.
  if (balance_ > 0 &&
      cents > std::numeric_limits<std::int64_t>::max() - balance_) {
    throw BankError("the balance would be too large to store");
  }
}

void Account::check_withdraw(std::int64_t cents) const {
  require_positive(cents);
  if (cents > available()) {
    throw BankError("not enough money available");
  }
}

void Account::deposit(std::int64_t cents, TransactionType type,
                      std::int64_t time) {
  if (!is_incoming(type)) {
    throw std::invalid_argument("deposit needs an incoming transaction type");
  }
  check_deposit(cents);
  // Record first: adding to the vector can run out of memory and throw, while
  // changing the balance can't. This way the two always agree.
  history_.push_back({type, cents, time, balance_ + cents});
  balance_ += cents;
}

void Account::withdraw(std::int64_t cents, TransactionType type,
                       std::int64_t time) {
  if (is_incoming(type)) {
    throw std::invalid_argument("withdraw needs an outgoing transaction type");
  }
  check_withdraw(cents);
  history_.push_back({type, cents, time, balance_ - cents});
  balance_ -= cents;
}
