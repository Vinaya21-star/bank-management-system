#include "bank.hpp"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>

#include "bank_error.hpp"

Bank::Bank(int next_id) : next_id_(next_id) {
  if (next_id_ <= 0) {
    throw BankError("the next account number must be more than zero");
  }
}

int Bank::open(std::unique_ptr<Account> account) {
  if (!account) {
    throw BankError("there is no account to open");
  }
  const int id = account->id();
  if (accounts_.contains(id)) {
    throw BankError("account " + std::to_string(id) + " already exists");
  }
  if (id == std::numeric_limits<int>::max()) {
    throw BankError("there are no account numbers left");
  }
  accounts_.emplace(id, std::move(account));
  next_id_ = std::max(next_id_, id + 1);
  return id;
}

void Bank::close(int id) {
  const std::int64_t balance = get(id).balance();
  if (balance > 0) {
    throw BankError("the account still has money in it");
  }
  if (balance < 0) {
    throw BankError("the account is overdrawn");
  }
  accounts_.erase(id);
}

const Account& Bank::find(int id) const { return get(id); }

std::vector<const Account*> Bank::accounts() const {
  std::vector<const Account*> result;
  for (const auto& [id, account] : accounts_) {
    result.push_back(account.get());
  }
  return result;
}

void Bank::deposit(int id, std::int64_t cents) { get(id).deposit(cents); }

void Bank::withdraw(int id, std::int64_t cents) { get(id).withdraw(cents); }

void Bank::transfer(int from_id, int to_id, std::int64_t cents) {
  Account& from = get(from_id);
  Account& to = get(to_id);
  if (from_id == to_id) {
    throw BankError("the two accounts must be different");
  }
  // Check both sides first. After this neither change below can be refused,
  // so there is never a half-finished transfer to undo.
  from.check_withdraw(cents);
  to.check_deposit(cents);

  const std::int64_t time = unix_now();  // the same on both sides
  from.withdraw(cents, TransactionType::TransferOut, time);
  to.deposit(cents, TransactionType::TransferIn, time);
}

std::vector<int> Bank::month_end() {
  std::vector<int> failed;
  for (const auto& [id, account] : accounts_) {
    try {
      account->month_end();
    } catch (const BankError&) {
      failed.push_back(id);
    }
  }
  return failed;
}

Account& Bank::get(int id) const {
  const auto it = accounts_.find(id);
  if (it == accounts_.end()) {
    throw BankError("there is no account " + std::to_string(id));
  }
  return *it->second;
}
