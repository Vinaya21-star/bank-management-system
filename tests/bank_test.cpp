#include "bank.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "bank_error.hpp"
#include "current_account.hpp"
#include "savings_account.hpp"

namespace {

int open_savings(Bank& bank, const std::string& owner) {
  return bank.open(
      std::make_unique<SavingsAccount>(bank.next_id(), owner, 250));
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
  bank.open(std::make_unique<SavingsAccount>(5, "Asha", 250));
  EXPECT_THROW(bank.open(std::make_unique<SavingsAccount>(5, "Ravi", 250)),
               BankError);
  EXPECT_EQ(bank.find(5).owner(), "Asha");
}

TEST(Bank, RefusesNullAndTheLastPossibleNumber) {
  Bank bank;
  EXPECT_THROW(bank.open(nullptr), BankError);
  // Taking INT_MAX would make next_id overflow.
  EXPECT_THROW(bank.open(std::make_unique<SavingsAccount>(
                   std::numeric_limits<int>::max(), "Asha", 250)),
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

TEST(Bank, ContinuesFromAGivenNumber) {
  Bank bank(40);
  EXPECT_EQ(open_savings(bank, "Asha"), 40);
  EXPECT_EQ(bank.next_id(), 41);
  EXPECT_THROW(Bank(0), BankError);
}

TEST(Bank, ListsAccountsInNumberOrder) {
  Bank bank;
  bank.open(std::make_unique<SavingsAccount>(9, "Nine", 250));
  bank.open(std::make_unique<CurrentAccount>(3, "Three", 50000));
  const auto accounts = bank.accounts();
  ASSERT_EQ(accounts.size(), 2U);
  EXPECT_EQ(accounts[0]->id(), 3);
  EXPECT_EQ(accounts[0]->type_name(), "current");
  EXPECT_EQ(accounts[0]->terms(), 50000);
  EXPECT_EQ(accounts[1]->id(), 9);
  EXPECT_EQ(accounts[1]->type_name(), "savings");
  EXPECT_EQ(accounts[1]->terms(), 250);
}

TEST(BankMonthEnd, PaysInterestOnlyWhereItIsDue) {
  Bank bank;
  const int saver =
      bank.open(std::make_unique<SavingsAccount>(bank.next_id(), "Asha", 1200));
  const int spender = open_current(bank, "Ravi", 50000);
  bank.deposit(saver, 10000);
  bank.deposit(spender, 10000);

  EXPECT_TRUE(bank.month_end().empty());

  EXPECT_EQ(bank.find(saver).balance(), 10100);
  EXPECT_EQ(bank.find(spender).balance(), 10000);
}

TEST(BankMonthEnd, OneFailureIsReportedAndDoesNotStopTheRest) {
  Bank bank;
  const int full = open_savings(bank, "Full");
  const int saver =
      bank.open(std::make_unique<SavingsAccount>(bank.next_id(), "Asha", 1200));
  bank.deposit(full, std::numeric_limits<std::int64_t>::max());
  bank.deposit(saver, 10000);

  EXPECT_EQ(bank.month_end(), std::vector<int>{full});
  EXPECT_EQ(bank.find(saver).balance(), 10100);
}

TEST(BankTransfer, MovesTheMoney) {
  Bank bank;
  const int from = open_savings(bank, "Asha");
  const int to = open_savings(bank, "Ravi");
  bank.deposit(from, 1000);
  bank.transfer(from, to, 1000);
  EXPECT_EQ(bank.find(from).balance(), 0);
  EXPECT_EQ(bank.find(to).balance(), 1000);
}

TEST(BankTransfer, IsRecordedInBothHistories) {
  Bank bank;
  const int from = open_savings(bank, "Asha");
  const int to = open_savings(bank, "Ravi");
  bank.deposit(from, 1000);
  bank.transfer(from, to, 400);

  const Transaction& sent = bank.find(from).history().back();
  const Transaction& received = bank.find(to).history().back();
  EXPECT_EQ(sent.type, TransactionType::TransferOut);
  EXPECT_EQ(sent.balance_after, 600);
  EXPECT_EQ(received.type, TransactionType::TransferIn);
  EXPECT_EQ(received.balance_after, 400);
  EXPECT_EQ(sent.time, received.time);
}

TEST(BankTransfer, FailureChangesNeitherAccount) {
  constexpr std::int64_t max = std::numeric_limits<std::int64_t>::max();
  Bank bank;
  const int from = open_savings(bank, "Asha");
  const int to = open_savings(bank, "Ravi");
  const int full = open_savings(bank, "Full");
  bank.deposit(from, 1000);
  bank.deposit(to, 500);
  bank.deposit(full, max);

  EXPECT_THROW(bank.transfer(from, to, 1001), BankError);  // too much
  EXPECT_THROW(bank.transfer(from, to, 0), BankError);
  EXPECT_THROW(bank.transfer(from, to, -1), BankError);
  EXPECT_THROW(bank.transfer(from, from, 100), BankError);  // same account
  EXPECT_THROW(bank.transfer(from, 99, 100), BankError);    // no such account
  EXPECT_THROW(bank.transfer(99, to, 100), BankError);
  EXPECT_THROW(bank.transfer(from, full, 100), BankError);  // no room for it

  EXPECT_EQ(bank.find(from).balance(), 1000);
  EXPECT_EQ(bank.find(to).balance(), 500);
  EXPECT_EQ(bank.find(full).balance(), max);
  for (int id : {from, to, full}) {
    EXPECT_EQ(bank.find(id).history().size(), 1U);  // just the first deposit
  }
}

TEST(BankTransfer, RandomTransfersKeepTheTotal) {
  Bank bank;
  std::vector<int> ids;
  std::int64_t expected_total = 0;
  for (int i = 0; i < 10; ++i) {
    ids.push_back(i % 2 == 0 ? open_savings(bank, "Saver")
                             : open_current(bank, "Spender", 20000));
    bank.deposit(ids.back(), 10000);
    expected_total += 10000;
  }

  std::mt19937 random(12345);  // fixed seed, so a failure can be repeated
  std::uniform_int_distribution<std::size_t> pick(0, ids.size() - 1);
  std::uniform_int_distribution<std::int64_t> amount(-100, 15000);
  int done = 0;
  int refused = 0;
  for (int i = 0; i < 1000; ++i) {
    try {
      bank.transfer(ids[pick(random)], ids[pick(random)], amount(random));
      ++done;
    } catch (const BankError&) {
      ++refused;
    }
    std::int64_t total = 0;
    for (int id : ids) {
      total += bank.find(id).balance();
    }
    ASSERT_EQ(total, expected_total) << "after transfer " << i;
  }
  // Make sure the run covered both outcomes.
  EXPECT_GT(done, 100);
  EXPECT_GT(refused, 100);
}

}  // namespace
