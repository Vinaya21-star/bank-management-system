#include "account.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>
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
  SavingsAccount account(7, "Asha", 250);
  EXPECT_EQ(account.id(), 7);
  EXPECT_EQ(account.owner(), "Asha");
  EXPECT_EQ(account.balance(), 0);
}

TEST(Account, RejectsBadIdAndEmptyOwner) {
  EXPECT_THROW(SavingsAccount(0, "Asha", 250), BankError);
  EXPECT_THROW(SavingsAccount(-1, "Asha", 250), BankError);
  EXPECT_THROW(SavingsAccount(1, "", 250), BankError);
}

TEST(Account, DepositAndWithdrawChangeTheBalance) {
  SavingsAccount account(1, "Asha", 250);
  account.deposit(1000);
  account.withdraw(300);
  EXPECT_EQ(account.balance(), 700);
}

TEST(Account, RejectsZeroAndNegativeAmounts) {
  SavingsAccount account(1, "Asha", 250);
  account.deposit(1000);
  for (std::int64_t bad : {std::int64_t{0}, std::int64_t{-1},
                           std::numeric_limits<std::int64_t>::min()}) {
    EXPECT_THROW(account.deposit(bad), BankError);
    EXPECT_THROW(account.withdraw(bad), BankError);
  }
  EXPECT_EQ(account.balance(), 1000);
}

TEST(Account, DepositThatWouldOverflowChangesNothing) {
  SavingsAccount account(1, "Asha", 250);
  account.deposit(kMaxCents - 5);
  EXPECT_THROW(account.deposit(6), BankError);
  EXPECT_EQ(account.balance(), kMaxCents - 5);
  account.deposit(5);
  EXPECT_EQ(account.balance(), kMaxCents);
}

TEST(AccountHistory, RecordsTypeAmountTimeAndBalance) {
  SavingsAccount account(1, "Asha", 250);
  account.deposit(1000, TransactionType::Deposit, 100);
  account.withdraw(300, TransactionType::TransferOut, 200);

  const std::vector<Transaction> expected = {
      {TransactionType::Deposit, 1000, 100, 1000},
      {TransactionType::TransferOut, 300, 200, 700},
  };
  EXPECT_EQ(account.history(), expected);
}

TEST(TransactionType, NamesConvertBothWays) {
  for (TransactionType type :
       {TransactionType::Deposit, TransactionType::Withdrawal,
        TransactionType::TransferIn, TransactionType::TransferOut,
        TransactionType::Interest}) {
    EXPECT_EQ(transaction_type_from(to_string(type)), type);
  }
  EXPECT_EQ(transaction_type_from("gift"), std::nullopt);
}

TEST(AccountHistory, UsesTheCurrentTimeByDefault) {
  SavingsAccount account(1, "Asha", 250);
  const std::int64_t before = unix_now();
  account.deposit(1000);
  const std::int64_t after = unix_now();
  EXPECT_GE(account.history().at(0).time, before);
  EXPECT_LE(account.history().at(0).time, after);
}

TEST(AccountHistory, RefusedRequestsLeaveNoRecord) {
  SavingsAccount account(1, "Asha", 250);
  EXPECT_THROW(account.deposit(0), BankError);
  EXPECT_THROW(account.withdraw(1), BankError);
  EXPECT_TRUE(account.history().empty());
}

TEST(AccountHistory, RejectsATypeOfTheWrongDirection) {
  SavingsAccount account(1, "Asha", 250);
  account.deposit(1000);
  EXPECT_THROW(account.deposit(1, TransactionType::Withdrawal),
               std::invalid_argument);
  EXPECT_THROW(account.withdraw(1, TransactionType::TransferIn),
               std::invalid_argument);
  EXPECT_EQ(account.balance(), 1000);
  EXPECT_EQ(account.history().size(), 1U);
}

TEST(SavingsAccount, CanWithdrawExactlyTheBalance) {
  SavingsAccount account(1, "Asha", 250);
  account.deposit(1000);
  account.withdraw(1000);
  EXPECT_EQ(account.balance(), 0);
}

TEST(SavingsAccount, OneCentTooMuchFailsAndChangesNothing) {
  SavingsAccount account(1, "Asha", 250);
  account.deposit(1000);
  EXPECT_THROW(account.withdraw(1001), BankError);
  EXPECT_EQ(account.balance(), 1000);
}

TEST(MonthlyInterest, RoundsToTheNearestCentHalfUp) {
  // At 12% a year, one month is exactly 1%.
  EXPECT_EQ(monthly_interest(10000, 1200), 100);
  EXPECT_EQ(monthly_interest(49, 1200), 0);   // 0.49 cents
  EXPECT_EQ(monthly_interest(50, 1200), 1);   // 0.50 cents
  EXPECT_EQ(monthly_interest(149, 1200), 1);  // 1.49 cents
  EXPECT_EQ(monthly_interest(150, 1200), 2);  // 1.50 cents
  // 1,000.00 at 2.50% is 208.33 cents a month.
  EXPECT_EQ(monthly_interest(100000, 250), 208);
  EXPECT_EQ(monthly_interest(0, 250), 0);
  EXPECT_EQ(monthly_interest(100000, 0), 0);
}

TEST(MonthlyInterest, LargestBalanceAndRateDoNotOverflow) {
  // 100% a year is a twelfth of the balance each month.
  EXPECT_EQ(monthly_interest(kMaxCents, 10000), kMaxCents / 12 + 1);
  static_assert(kMaxCents % 12 == 7);  // 7/12 of a cent rounds up
}

TEST(SavingsAccount, MonthEndAddsInterestToBalanceAndHistory) {
  SavingsAccount account(1, "Asha", 1200);
  account.deposit(10000);
  account.month_end();
  EXPECT_EQ(account.balance(), 10100);
  EXPECT_EQ(account.history().back().type, TransactionType::Interest);
  EXPECT_EQ(account.history().back().cents, 100);
}

TEST(SavingsAccount, MonthEndWithoutInterestLeavesNoRecord) {
  SavingsAccount account(1, "Asha", 1200);
  account.month_end();
  EXPECT_TRUE(account.history().empty());
}

TEST(SavingsAccount, InterestThatWouldOverflowChangesNothing) {
  SavingsAccount account(1, "Asha", 1200);
  account.deposit(kMaxCents);
  EXPECT_THROW(account.month_end(), BankError);
  EXPECT_EQ(account.balance(), kMaxCents);
  EXPECT_EQ(account.history().size(), 1U);
}

TEST(SavingsAccount, RejectsRatesOutsideZeroToOneHundredPercent) {
  EXPECT_THROW(SavingsAccount(1, "Asha", -1), BankError);
  EXPECT_THROW(SavingsAccount(1, "Asha", 10001), BankError);
  EXPECT_NO_THROW(SavingsAccount(1, "Asha", 0));
  EXPECT_NO_THROW(SavingsAccount(1, "Asha", 10000));
}

TEST(CurrentAccount, MonthEndChangesNothing) {
  CurrentAccount account(1, "Ravi", 50000);
  account.withdraw(1000);
  account.month_end();
  EXPECT_EQ(account.balance(), -1000);
  EXPECT_EQ(account.history().size(), 1U);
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
