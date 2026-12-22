#pragma once

#include <cstdint>
#include <string>

// Rules shared by every kind of account. All amounts are whole cents.
class Account {
 public:
  Account(int id, std::string owner);
  virtual ~Account() = default;

  // An account is one thing with one balance, so it can't be copied. This also
  // stops `*a = *b` from overwriting a balance through base class references.
  Account(const Account&) = delete;
  Account& operator=(const Account&) = delete;

  // Both throw BankError and change nothing if the amount isn't allowed.
  void deposit(std::int64_t cents);
  void withdraw(std::int64_t cents);

  // The rules that deposit and withdraw apply, without making the change. A
  // transfer uses them to check both sides before it touches either.
  void check_deposit(std::int64_t cents) const;
  void check_withdraw(std::int64_t cents) const;

  int id() const { return id_; }
  const std::string& owner() const { return owner_; }
  std::int64_t balance() const { return balance_; }

  // The most that can be withdrawn right now.
  virtual std::int64_t available() const = 0;

 private:
  int id_;
  std::string owner_;
  std::int64_t balance_ = 0;
};
