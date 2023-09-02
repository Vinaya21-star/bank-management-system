#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>

#include "account.hpp"
#include "bank.hpp"
#include "bank_error.hpp"
#include "current_account.hpp"

// A kind of account that exists only in this file. Bank was written without
// it, so if these tests build and pass, Bank depends only on the virtual
// functions and a new type needs no change there.
//
// Its rules differ from both real types: 10.00 must always stay in the
// account, and each month costs a fee of 2.00.
namespace {

class StudentAccount : public Account {
 public:
  using Account::Account;

  std::int64_t available() const override {
    return balance() > 1000 ? balance() - 1000 : 0;
  }
  void month_end() override {
    if (available() >= 200) {
      withdraw(200);
    }
  }
  std::string type_name() const override { return "student"; }
  std::int64_t terms() const override { return 0; }
};

class ThirdAccountType : public ::testing::Test {
 protected:
  Bank bank;
  int student =
      bank.open(std::make_unique<StudentAccount>(bank.next_id(), "Meera"));
  int current = bank.open(
      std::make_unique<CurrentAccount>(bank.next_id(), "Ravi", 50000));
};

TEST_F(ThirdAccountType, BankAppliesItsOwnWithdrawalRule) {
  bank.deposit(student, 5000);
  EXPECT_THROW(bank.withdraw(student, 4001), BankError);
  bank.withdraw(student, 4000);
  EXPECT_EQ(bank.find(student).balance(), 1000);
}

TEST_F(ThirdAccountType, TransfersWorkInBothDirections) {
  bank.transfer(current, student, 5000);
  EXPECT_THROW(bank.transfer(student, current, 4001), BankError);
  bank.transfer(student, current, 4000);
  EXPECT_EQ(bank.find(student).balance(), 1000);
  EXPECT_EQ(bank.find(current).balance(), -1000);
}

TEST_F(ThirdAccountType, MonthEndRunsItsOwnRule) {
  bank.deposit(student, 5000);
  EXPECT_TRUE(bank.month_end().empty());
  EXPECT_EQ(bank.find(student).balance(), 4800);
}

TEST_F(ThirdAccountType, CanBeClosedAtZero) {
  bank.close(student);
  EXPECT_THROW(bank.find(student), BankError);
}

}  // namespace
