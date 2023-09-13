// Runs the real program with typed input, the way a person would use it.
#include <gtest/gtest.h>
#include <sys/wait.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "temporary_directory.hpp"

namespace fs = std::filesystem;

namespace {

std::string read_file(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), {}};
}

class ProgramTest : public ::testing::Test {
 protected:
  // Starts the program on `data`, types `input`, waits for it to finish and
  // returns its exit code. What it printed ends up in `output`.
  int run(const std::string& input) {
    const fs::path in = directory.path() / "input.txt";
    const fs::path out = directory.path() / "output.txt";
    std::ofstream(in) << input;
    // BANK_PROGRAM is the path of the built program, set in CMakeLists.txt.
    const std::string command = "\"" BANK_PROGRAM "\" \"" + data.string() +
                                "\" < \"" + in.string() + "\" > \"" +
                                out.string() + "\" 2>&1";
    const int status = std::system(command.c_str());
    output = read_file(out);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
  }

  void expect_output(const std::string& part) const {
    EXPECT_NE(output.find(part), std::string::npos)
        << "'" << part << "' is not in:\n"
        << output;
  }

  TemporaryDirectory directory;
  fs::path data = directory.path() / "bank.txt";
  std::string output;
};

TEST_F(ProgramTest, KeepsAccountsAndHistoryAfterARestart) {
  EXPECT_EQ(run("1\nRao, Asha\n12\n"
                "2\nRavi\n500\n"
                "3\n1\n100.50\n"
                "5\n1\n2\n25.50\n"
                "0\n"),
            0);

  EXPECT_EQ(run("6\n1\n6\n2\n8\n7\n1\nMeera\n0\n0\n"), 0);
  expect_output("Account 1 (savings), Rao, Asha");
  expect_output("deposit               100.50         100.50");
  expect_output("transfer out          -25.50          75.00");
  expect_output("transfer in            25.50          25.50");
  expect_output("Available: 525.50");  // the overdraft limit was kept
  expect_output("75.75  Rao, Asha");   // so was the interest rate
  expect_output("Opened savings account 3.");
}

TEST_F(ProgramTest, NumberOfAClosedAccountIsNotReusedAfterARestart) {
  EXPECT_EQ(run("1\nAsha\n0\n9\n1\n0\n"), 0);
  EXPECT_EQ(run("1\nRavi\n0\n0\n"), 0);
  expect_output("Opened savings account 2.");
}

TEST_F(ProgramTest, SurvivesLettersAndEndOfInput) {
  EXPECT_EQ(run("hello\n1\nAsha\nfree\n2.50\n3\n1\nlots"), 0);
  expect_output("Please type a whole number");
  EXPECT_EQ(run(""), 0);
  EXPECT_EQ(run("6\n1\n"), 0);
  expect_output("Account 1 (savings), Asha");
  expect_output("Balance:   0.00");
}

TEST_F(ProgramTest, RefusesADamagedFileAndLeavesItAlone) {
  EXPECT_EQ(run("1\nAsha\n0\n3\n1\n100\n0\n"), 0);
  std::string text = read_file(data);
  const std::size_t amount = text.find("10000");
  ASSERT_NE(amount, std::string::npos);
  text[amount] = '9';
  std::ofstream(data, std::ios::binary) << text;

  EXPECT_EQ(run("1\nRavi\n0\n0\n"), 1);

  expect_output("line 3: the checksum doesn't match");
  EXPECT_EQ(read_file(data), text);
}

TEST_F(ProgramTest, ExitCodeShowsThatChangesWereNotSaved) {
  data = directory.path() / "missing" / "bank.txt";
  EXPECT_EQ(run("1\nAsha\n0\n0\n"), 1);
  expect_output("WARNING: your changes are not saved yet");
}

}  // namespace
