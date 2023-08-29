#include "bank.hpp"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>

#include "bank_error.hpp"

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

void Bank::deposit(int id, std::int64_t cents) { get(id).deposit(cents); }

void Bank::withdraw(int id, std::int64_t cents) { get(id).withdraw(cents); }

Account& Bank::get(int id) const {
  const auto it = accounts_.find(id);
  if (it == accounts_.end()) {
    throw BankError("there is no account " + std::to_string(id));
  }
  return *it->second;
}
