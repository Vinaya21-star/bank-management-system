#include "menu.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <sstream>
#include <string>

#include "bank.hpp"
#include "bank_error.hpp"
#include "savings_account.hpp"
#include "storage.hpp"
#include "temporary_directory.hpp"

namespace {

class MenuTest : public ::testing::Test {
 protected:
  // Types `input` into the menu and returns everything it printed.
  std::string run(const std::string& input) {
    std::istringstream in(input);
    std::ostringstream out;
    all_saved = Menu(bank, storage, in, out).run();
    return out.str();
  }

  TemporaryDirectory directory;
  std::filesystem::path path = directory.path() / "bank.txt";
  Storage storage{path};
  Bank bank;
  bool all_saved = false;
};

void expect_contains(const std::string& text, const std::string& part) {
  EXPECT_NE(text.find(part), std::string::npos)
      << "'" << part << "' is not in:\n"
      << text;
}

const std::string kOpenAsha = "1\nRao, Asha\n12\n";  // becomes account 1
const std::string kOpenRavi = "2\nRavi\n500\n";      // becomes account 2
const std::string kDepositToAsha = "3\n1\n100.50\n";

TEST_F(MenuTest, RunsEveryCommand) {
  const std::string output = run(kOpenAsha + kOpenRavi + kDepositToAsha +
                                 "4\n1\n0.50\n"      // withdraw
                                 "5\n1\n2\n25\n"     // transfer
                                 "8\n"               // month end: 1% of 75.00
                                 "6\n1\n"            // statement
                                 "7\n"               // list
                                 "4\n2\n25\n9\n2\n"  // empty and close Ravi
                                 "0\n");
  expect_contains(output, "Opened savings account 1.");
  expect_contains(output, "Opened current account 2.");
  expect_contains(output, "New balance: 100.50");
  expect_contains(output, "Moved 25.00 from account 1 to account 2.");
  expect_contains(output, "Account 1 (savings), Rao, Asha");
  expect_contains(output, "Balance:   75.75");
  expect_contains(output, "transfer out          -25.00          75.00");
  expect_contains(output, "interest                0.75          75.75");
  expect_contains(output, "     2 current           25.00  Ravi");
  expect_contains(output, "Closed account 2.");
  EXPECT_TRUE(all_saved);
  EXPECT_EQ(bank.find(1).balance(), 7575);
  EXPECT_THROW(bank.find(2), BankError);
}

TEST_F(MenuTest, AsksAgainWhenLettersAreTypedForANumber) {
  const std::string output = run("abc\n\n3x\n99999999999\n" + kOpenAsha +
                                 "3\none\n1\nten\n1.234\n-5\n10\n0\n");
  expect_contains(output, "Please type a whole number");
  expect_contains(output, "at most two decimals");
  EXPECT_EQ(bank.find(1).balance(), 1000);
}

TEST_F(MenuTest, ShowsWhyARequestWasRefusedAndCarriesOn) {
  const std::string output = run(kOpenAsha + kDepositToAsha +
                                 "4\n1\n100.51\n"  // one cent too much
                                 "3\n1\n0\n"       // zero
                                 "5\n1\n1\n5\n"    // to the same account
                                 "5\n1\n8\n5\n"    // to a missing account
                                 "9\n1\n"          // still has money
                                 "1\n   \n2\n"     // no name
                                 "42\n"            // no such option
                                 "0\n");
  expect_contains(output, "Not done: not enough money available.");
  expect_contains(output, "Not done: the amount must be more than zero.");
  expect_contains(output, "Not done: the two accounts must be different.");
  expect_contains(output, "Not done: there is no account 8.");
  expect_contains(output, "Not done: the account still has money in it.");
  expect_contains(output, "Not done: the owner's name can't be empty.");
  expect_contains(output, "There is no option 42.");
  EXPECT_EQ(bank.find(1).balance(), 10050);
  EXPECT_EQ(bank.accounts().size(), 1U);
}

TEST_F(MenuTest, InputMayEndAtAnyPoint) {
  const std::string full =
      kOpenAsha + kOpenRavi + kDepositToAsha + "5\n1\n2\n25\n6\n1\n";
  for (std::size_t length = 0; length <= full.size(); ++length) {
    bank = Bank();
    run(full.substr(0, length));  // must return instead of asking forever
    EXPECT_TRUE(all_saved);
  }
  EXPECT_EQ(bank.find(1).balance(), 7550);
}

TEST_F(MenuTest, EndOfInputInTheMiddleOfACommandChangesNothing) {
  run(kOpenAsha + "3\n1\n");  // no amount
  EXPECT_EQ(bank.find(1).balance(), 0);
}

TEST_F(MenuTest, SavesAfterEveryChange) {
  run(kOpenAsha + kDepositToAsha);  // ends without choosing Quit
  EXPECT_EQ(storage.load().find(1).balance(), 10050);
}

TEST_F(MenuTest, WarnsWhenSavingFails) {
  // Something is in the way of the temporary file, so no save can work.
  std::filesystem::create_directories(path.string() + ".tmp/occupied");
  const std::string output = run(kOpenAsha + "0\n");
  expect_contains(output, "WARNING: your changes are not saved yet");
  EXPECT_FALSE(all_saved);
}

TEST_F(MenuTest, ALineBreakInANameDoesNotBreakTheList) {
  bank.open(std::make_unique<SavingsAccount>(1, "Asha\n     2 savings", 0));
  expect_contains(run("7\n0\n"), "Asha      2 savings\n");
}

}  // namespace
