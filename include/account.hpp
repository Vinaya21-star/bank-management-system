#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "transaction.hpp"

// Rules shared by every kind of account. All amounts are whole cents.
class Account {
 public:
  Account(int id, std::string owner);
  virtual ~Account() = default;

  // An account is one thing with one balance, so it can't be copied. This also
  // stops `*a = *b` from overwriting a balance through base class references.
  Account(const Account&) = delete;
  Account& operator=(const Account&) = delete;

  // The only two ways to change a balance, and each adds one line to the
  // history. Both throw BankError and change nothing if the amount isn't
  // allowed. Passing a type of the wrong direction is a bug in the caller and
  // throws std::invalid_argument.
  void deposit(std::int64_t cents,
               TransactionType type = TransactionType::Deposit,
               std::int64_t time = unix_now());
  void withdraw(std::int64_t cents,
                TransactionType type = TransactionType::Withdrawal,
                std::int64_t time = unix_now());

  // The rules that deposit and withdraw apply, without making the change. A
  // transfer uses them to check both sides before it touches either.
  void check_deposit(std::int64_t cents) const;
  void check_withdraw(std::int64_t cents) const;

  int id() const { return id_; }
  const std::string& owner() const { return owner_; }
  std::int64_t balance() const { return balance_; }
  const std::vector<Transaction>& history() const { return history_; }

  // The most that can be withdrawn right now.
  virtual std::int64_t available() const = 0;

  // Whatever this kind of account does once a month, such as adding interest.
  virtual void month_end() = 0;

  // The short name of this kind of account, such as "savings".
  virtual std::string type_name() const = 0;

  // The number this kind of account is opened with: an interest rate, an
  // overdraft limit, or 0 if it has none. Together with type_name it is what
  // has to be saved to build the same account again.
  virtual std::int64_t terms() const = 0;

 private:
  int id_;
  std::string owner_;
  std::int64_t balance_ = 0;
  std::vector<Transaction> history_;  // oldest first
};
