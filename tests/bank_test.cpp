#include "bank.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <memory>
#include <string>

#include "bank_error.hpp"
#include "current_account.hpp"
#include "savings_account.hpp"

namespace {

int open_savings(Bank& bank, const std::string& owner) {
  return bank.open(std::make_unique<SavingsAccount>(bank.next_id(), owner));
}

int open_current(Bank& bank, const std::string& owner, std::int64_t limit) {
  return bank.open(
      std::make_unique<CurrentAccount>(bank.next_id(), owner, limit));
}

TEST(Bank, OpensAndFindsAccounts) {
  Bank bank;
  const int asha = open_savings(bank, "Asha");
  const int ravi = open_current(bank, "Ravi", 50000);
  EXPECT_NE(asha, ravi);
  EXPECT_EQ(bank.find(asha).owner(), "Asha");
  EXPECT_EQ(bank.find(ravi).owner(), "Ravi");
}

TEST(Bank, UnknownAccountIsAnError) {
  Bank bank;
  EXPECT_THROW(bank.find(1), BankError);
  EXPECT_THROW(bank.close(1), BankError);
  EXPECT_THROW(bank.deposit(1, 100), BankError);
  EXPECT_THROW(bank.withdraw(1, 100), BankError);
}

TEST(Bank, RefusesADuplicateNumberAndKeepsTheFirstAccount) {
  Bank bank;
  bank.open(std::make_unique<SavingsAccount>(5, "Asha"));
  EXPECT_THROW(bank.open(std::make_unique<SavingsAccount>(5, "Ravi")),
               BankError);
  EXPECT_EQ(bank.find(5).owner(), "Asha");
}

TEST(Bank, RefusesNullAndTheLastPossibleNumber) {
  Bank bank;
  EXPECT_THROW(bank.open(nullptr), BankError);
  // Taking INT_MAX would make next_id overflow.
  EXPECT_THROW(bank.open(std::make_unique<SavingsAccount>(
                   std::numeric_limits<int>::max(), "Asha")),
               BankError);
}

TEST(Bank, DepositsAndWithdrawsByNumber) {
  Bank bank;
  const int id = open_savings(bank, "Asha");
  bank.deposit(id, 1000);
  bank.withdraw(id, 400);
  EXPECT_EQ(bank.find(id).balance(), 600);
}

TEST(Bank, ClosesOnlyAtZero) {
  Bank bank;
  const int id = open_current(bank, "Ravi", 50000);

  bank.deposit(id, 100);
  EXPECT_THROW(bank.close(id), BankError);
  bank.withdraw(id, 200);
  EXPECT_THROW(bank.close(id), BankError);
  EXPECT_EQ(bank.find(id).balance(), -100);

  bank.deposit(id, 100);
  bank.close(id);
  EXPECT_THROW(bank.find(id), BankError);
}

TEST(Bank, NeverReusesANumber) {
  Bank bank;
  const int first = open_savings(bank, "Asha");
  bank.close(first);
  EXPECT_NE(open_savings(bank, "Ravi"), first);
}

}  // namespace
