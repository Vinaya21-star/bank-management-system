#include "account.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <vector>

#include "bank_error.hpp"
#include "current_account.hpp"
#include "savings_account.hpp"

namespace {

constexpr std::int64_t kMaxCents = std::numeric_limits<std::int64_t>::max();

static_assert(std::has_virtual_destructor_v<Account>);
static_assert(std::is_abstract_v<Account>);
static_assert(!std::is_copy_constructible_v<SavingsAccount>);
static_assert(!std::is_copy_assignable_v<SavingsAccount>);

TEST(Account, StartsEmpty) {
  SavingsAccount account(7, "Asha");
  EXPECT_EQ(account.id(), 7);
  EXPECT_EQ(account.owner(), "Asha");
  EXPECT_EQ(account.balance(), 0);
}

TEST(Account, RejectsBadIdAndEmptyOwner) {
  EXPECT_THROW(SavingsAccount(0, "Asha"), BankError);
  EXPECT_THROW(SavingsAccount(-1, "Asha"), BankError);
  EXPECT_THROW(SavingsAccount(1, ""), BankError);
}

TEST(Account, DepositAndWithdrawChangeTheBalance) {
  SavingsAccount account(1, "Asha");
  account.deposit(1000);
  account.withdraw(300);
  EXPECT_EQ(account.balance(), 700);
}

TEST(Account, RejectsZeroAndNegativeAmounts) {
  SavingsAccount account(1, "Asha");
  account.deposit(1000);
  for (std::int64_t bad : {std::int64_t{0}, std::int64_t{-1},
                           std::numeric_limits<std::int64_t>::min()}) {
    EXPECT_THROW(account.deposit(bad), BankError);
    EXPECT_THROW(account.withdraw(bad), BankError);
  }
  EXPECT_EQ(account.balance(), 1000);
}

TEST(Account, DepositThatWouldOverflowChangesNothing) {
  SavingsAccount account(1, "Asha");
  account.deposit(kMaxCents - 5);
  EXPECT_THROW(account.deposit(6), BankError);
  EXPECT_EQ(account.balance(), kMaxCents - 5);
  account.deposit(5);
  EXPECT_EQ(account.balance(), kMaxCents);
}

TEST(AccountHistory, RecordsTypeAmountTimeAndBalance) {
  SavingsAccount account(1, "Asha");
  account.deposit(1000, TransactionType::Deposit, 100);
  account.withdraw(300, TransactionType::TransferOut, 200);

  const std::vector<Transaction> expected = {
      {TransactionType::Deposit, 1000, 100, 1000},
      {TransactionType::TransferOut, 300, 200, 700},
  };
  EXPECT_EQ(account.history(), expected);
}

TEST(AccountHistory, UsesTheCurrentTimeByDefault) {
  SavingsAccount account(1, "Asha");
  const std::int64_t before = unix_now();
  account.deposit(1000);
  const std::int64_t after = unix_now();
  EXPECT_GE(account.history().at(0).time, before);
  EXPECT_LE(account.history().at(0).time, after);
}

TEST(AccountHistory, RefusedRequestsLeaveNoRecord) {
  SavingsAccount account(1, "Asha");
  EXPECT_THROW(account.deposit(0), BankError);
  EXPECT_THROW(account.withdraw(1), BankError);
  EXPECT_TRUE(account.history().empty());
}

TEST(AccountHistory, RejectsATypeOfTheWrongDirection) {
  SavingsAccount account(1, "Asha");
  account.deposit(1000);
  EXPECT_THROW(account.deposit(1, TransactionType::Withdrawal),
               std::invalid_argument);
  EXPECT_THROW(account.withdraw(1, TransactionType::TransferIn),
               std::invalid_argument);
  EXPECT_EQ(account.balance(), 1000);
  EXPECT_EQ(account.history().size(), 1U);
}

TEST(SavingsAccount, CanWithdrawExactlyTheBalance) {
  SavingsAccount account(1, "Asha");
  account.deposit(1000);
  account.withdraw(1000);
  EXPECT_EQ(account.balance(), 0);
}

TEST(SavingsAccount, OneCentTooMuchFailsAndChangesNothing) {
  SavingsAccount account(1, "Asha");
  account.deposit(1000);
  EXPECT_THROW(account.withdraw(1001), BankError);
  EXPECT_EQ(account.balance(), 1000);
}

TEST(CurrentAccount, CanWithdrawExactlyDownToTheLimit) {
  CurrentAccount account(1, "Ravi", 50000);
  account.deposit(1000);
  EXPECT_EQ(account.available(), 51000);
  account.withdraw(51000);
  EXPECT_EQ(account.balance(), -50000);
  EXPECT_EQ(account.available(), 0);
}

TEST(CurrentAccount, OneCentOverTheLimitFailsAndChangesNothing) {
  CurrentAccount account(1, "Ravi", 50000);
  account.deposit(1000);
  EXPECT_THROW(account.withdraw(51001), BankError);
  EXPECT_EQ(account.balance(), 1000);
}

TEST(CurrentAccount, DepositPaysBackTheOverdraft) {
  CurrentAccount account(1, "Ravi", 50000);
  account.withdraw(20000);
  account.deposit(25000);
  EXPECT_EQ(account.balance(), 5000);
}

TEST(CurrentAccount, RejectsNegativeLimit) {
  EXPECT_THROW(CurrentAccount(1, "Ravi", -1), BankError);
}

TEST(CurrentAccount, HugeBalanceAndLimitDoNotOverflow) {
  CurrentAccount account(1, "Ravi", kMaxCents);
  account.withdraw(kMaxCents);
  EXPECT_EQ(account.balance(), -kMaxCents);
  account.deposit(kMaxCents);
  account.deposit(kMaxCents);
  EXPECT_EQ(account.balance(), kMaxCents);
  EXPECT_EQ(account.available(), kMaxCents);
}

}  // namespace
