#include "account.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <type_traits>

#include "bank_error.hpp"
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

}  // namespace
