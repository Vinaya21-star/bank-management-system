#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include "account.hpp"

// Owns every account. It knows only the Account interface, never a concrete
// type, and it never prints: callers get results back or a BankError.
class Bank {
 public:
  // A bank loaded from a file continues from the saved next number.
  explicit Bank(int next_id = 1);

  // The number to give the next account. Numbers are never used twice, so an
  // old account number can't end up pointing at somebody else.
  int next_id() const { return next_id_; }

  // The caller builds the account, so the bank needs no list of types:
  //   bank.open(std::make_unique<SavingsAccount>(bank.next_id(), "Asha", 250));
  // Returns the account's number.
  int open(std::unique_ptr<Account> account);

  // Only an account with a balance of exactly zero can be closed.
  void close(int id);

  // Read-only, so that every change goes through the bank.
  const Account& find(int id) const;
  std::vector<const Account*> accounts() const;  // in number order

  void deposit(int id, std::int64_t cents);
  void withdraw(int id, std::int64_t cents);

  // Moves the money completely, or throws and changes neither account.
  void transfer(int from_id, int to_id, std::int64_t cents);

  // Runs month_end on every account. One account that can't take its interest
  // (its balance would overflow) must not stop the others, so failures are
  // returned as a list of account numbers. An empty list means all went well.
  std::vector<int> month_end();

 private:
  Account& get(int id) const;

  // A map rather than an unordered_map, so accounts are always in number order.
  std::map<int, std::unique_ptr<Account>> accounts_;
  int next_id_;
};
