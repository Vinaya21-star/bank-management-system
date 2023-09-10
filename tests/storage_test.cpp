#include "storage.hpp"

#include <gtest/gtest.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "bank_error.hpp"
#include "current_account.hpp"
#include "record.hpp"
#include "savings_account.hpp"
#include "storage_error.hpp"

namespace fs = std::filesystem;

namespace {

void expect_same(const Bank& actual, const Bank& expected) {
  EXPECT_EQ(actual.next_id(), expected.next_id());
  const auto a = actual.accounts();
  const auto e = expected.accounts();
  ASSERT_EQ(a.size(), e.size());
  for (std::size_t i = 0; i < e.size(); ++i) {
    EXPECT_EQ(a[i]->id(), e[i]->id());
    EXPECT_EQ(a[i]->owner(), e[i]->owner());
    EXPECT_EQ(a[i]->type_name(), e[i]->type_name());
    EXPECT_EQ(a[i]->terms(), e[i]->terms());
    EXPECT_EQ(a[i]->balance(), e[i]->balance());
    EXPECT_EQ(a[i]->available(), e[i]->available());
    EXPECT_EQ(a[i]->history(), e[i]->history());
  }
}

class StorageTest : public ::testing::Test {
 protected:
  // The process number keeps tests that run at the same time apart.
  StorageTest()
      : directory(fs::temp_directory_path() /
                  ("bank_storage_test_" + std::to_string(::getpid()))),
        path(directory / "bank.txt") {
    fs::create_directories(directory);
  }
  ~StorageTest() override { fs::remove_all(directory); }

  std::string read() const {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
  }
  void write(const std::string& text) const {
    std::ofstream(path, std::ios::binary) << text;
  }
  // Writes these records, correctly encoded, as the whole file.
  void write_records(const std::vector<std::vector<std::string>>& records) {
    std::string text;
    for (const auto& record : records) {
      text += encode_record(record) + "\n";
    }
    write(text);
  }
  void expect_refused(const std::string& text) const {
    write(text);
    EXPECT_THROW(Storage(path).load(), StorageError);
    EXPECT_EQ(read(), text) << "loading must not change the file";
  }

  fs::path directory;
  fs::path path;
};

Bank example_bank() {
  Bank bank;
  const int asha = bank.open(std::make_unique<SavingsAccount>(
      bank.next_id(), "Rao, Asha\nFlat 2\r\n\\ rear", 1200));
  const int ravi = bank.open(
      std::make_unique<CurrentAccount>(bank.next_id(), "Ravi", 50000));
  bank.deposit(asha, 10000);
  bank.transfer(asha, ravi, 2500);
  bank.withdraw(ravi, 30000);  // overdrawn
  bank.month_end();
  // Close the newest account, so next_id can't be worked out from the others.
  bank.close(
      bank.open(std::make_unique<SavingsAccount>(bank.next_id(), "Closed", 0)));
  return bank;
}

TEST_F(StorageTest, MissingFileGivesAnEmptyBank) {
  const Bank bank = Storage(path).load();
  EXPECT_TRUE(bank.accounts().empty());
  EXPECT_FALSE(fs::exists(path));
}

TEST_F(StorageTest, EmptyBankComesBackEmpty) {
  Storage(path).save(Bank());
  expect_same(Storage(path).load(), Bank());
}

TEST_F(StorageTest, AccountsAndHistoryComeBackIdentical) {
  const Bank bank = example_bank();
  Storage(path).save(bank);
  expect_same(Storage(path).load(), bank);
}

TEST_F(StorageTest, ExtremeValuesComeBackIdentical) {
  constexpr std::int64_t max = std::numeric_limits<std::int64_t>::max();
  Bank bank;
  const int rich =
      bank.open(std::make_unique<CurrentAccount>(bank.next_id(), "Rich", max));
  const int poor =
      bank.open(std::make_unique<CurrentAccount>(bank.next_id(), "Poor", max));
  bank.transfer(poor, rich, max);
  Storage(path).save(bank);
  expect_same(Storage(path).load(), bank);
}

TEST_F(StorageTest, RandomActivityComesBackIdentical) {
  Bank bank;
  for (int i = 0; i < 10; ++i) {
    bank.open(std::make_unique<SavingsAccount>(bank.next_id(), "Saver", 500));
    bank.open(
        std::make_unique<CurrentAccount>(bank.next_id(), "Spender", 20000));
  }
  std::mt19937 random(2024);
  std::uniform_int_distribution<int> id(1, 20);
  std::uniform_int_distribution<std::int64_t> amount(1, 20000);
  for (int i = 0; i < 1000; ++i) {
    try {
      switch (i % 4) {
        case 0:
        case 1:
          bank.deposit(id(random), amount(random));
          break;
        case 2:
          bank.withdraw(id(random), amount(random));
          break;
        case 3:
          bank.transfer(id(random), id(random), amount(random));
          break;
      }
    } catch (const BankError&) {
      // Refused requests are part of normal use.
    }
  }
  bank.month_end();
  Storage(path).save(bank);
  expect_same(Storage(path).load(), bank);
}

TEST_F(StorageTest, SavingAgainReplacesTheOldContent) {
  Bank bank = example_bank();
  Storage(path).save(bank);
  bank.deposit(1, 500);
  Storage(path).save(bank);
  expect_same(Storage(path).load(), bank);
}

TEST_F(StorageTest, HalfWrittenTemporaryFileIsIgnored) {
  // What a crash in the middle of a save leaves behind.
  const Bank bank = example_bank();
  Storage(path).save(bank);
  std::ofstream(path.string() + ".tmp") << "bank,1,";
  expect_same(Storage(path).load(), bank);
  Storage(path).save(bank);
  EXPECT_FALSE(fs::exists(path.string() + ".tmp"));
}

// Saves the bank in a second process whose files may not grow past `max_bytes`.
// The system sends SIGXFSZ in the middle of the write that crosses the limit,
// which stops a save half way at the same place every time. Returns the
// process's exit code.
int save_with_size_limit(const fs::path& path, const Bank& bank,
                         std::size_t max_bytes, void (*on_limit)(int)) {
  const pid_t child = ::fork();
  if (child == 0) {
    ::signal(SIGXFSZ, on_limit);
    const rlimit limit = {max_bytes, max_bytes};
    ::setrlimit(RLIMIT_FSIZE, &limit);
    try {
      Storage(path).save(bank);
    } catch (const StorageError&) {
      ::_exit(1);
    }
    ::_exit(0);
  }
  int status = 0;
  ::waitpid(child, &status, 0);
  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

TEST_F(StorageTest, DyingHalfWayThroughASaveKeepsTheOldFile) {
  Bank bank = example_bank();
  Storage(path).save(bank);
  const std::string before = read();
  bank.deposit(1, 500);

  // Leaving at once, without any clean-up, is what a crash looks like.
  const auto die = [](int) { ::_exit(9); };
  ASSERT_EQ(save_with_size_limit(path, bank, before.size() / 2, die), 9);

  EXPECT_EQ(fs::file_size(path.string() + ".tmp"), before.size() / 2);
  EXPECT_EQ(read(), before);
}

TEST_F(StorageTest, FailedWriteIsReportedAndKeepsTheOldFile) {
  Bank bank = example_bank();
  Storage(path).save(bank);
  const std::string before = read();
  bank.deposit(1, 500);

  // With the signal ignored the write returns an error, like on a full disk.
  ASSERT_EQ(save_with_size_limit(path, bank, before.size() / 2, SIG_IGN), 1);

  EXPECT_FALSE(fs::exists(path.string() + ".tmp"));
  EXPECT_EQ(read(), before);
}

TEST_F(StorageTest, FailedSaveKeepsTheOldFile) {
  Bank bank = example_bank();
  Storage(path).save(bank);
  const std::string before = read();
  // A directory with something in it is in the way of the temporary file.
  fs::create_directories(path.string() + ".tmp/occupied");
  bank.deposit(1, 500);
  EXPECT_THROW(Storage(path).save(bank), StorageError);
  EXPECT_EQ(read(), before);
}

TEST_F(StorageTest, UnreadableFileIsAnErrorAndNotAnEmptyBank) {
  fs::create_directory(path);
  EXPECT_THROW(Storage(path).load(), StorageError);
}

TEST_F(StorageTest, EveryChangedByteIsNoticed) {
  Storage(path).save(example_bank());
  const std::string good = read();
  for (std::size_t i = 0; i < good.size(); ++i) {
    std::string damaged = good;
    damaged[i] = static_cast<char>(damaged[i] ^ 1);
    SCOPED_TRACE("byte " + std::to_string(i));
    expect_refused(damaged);
  }
}

TEST_F(StorageTest, EveryCutOffFileIsNoticed) {
  Storage(path).save(example_bank());
  const std::string good = read();
  // Up to size - 2: losing only the final line break loses no data.
  for (std::size_t length = 0; length + 1 < good.size(); ++length) {
    SCOPED_TRACE("length " + std::to_string(length));
    expect_refused(good.substr(0, length));
  }
}

TEST_F(StorageTest, EveryMissingOrRepeatedLineIsNoticed) {
  Storage(path).save(example_bank());
  const std::string good = read();
  std::size_t start = 0;
  while (start < good.size()) {
    const std::size_t end = good.find('\n', start) + 1;
    const std::string line = good.substr(start, end - start);
    SCOPED_TRACE(line);
    expect_refused(good.substr(0, start) + good.substr(end));
    expect_refused(good.substr(0, end) + line + good.substr(end));
    start = end;
  }
}

TEST_F(StorageTest, ErrorNamesTheDamagedLine) {
  Storage(path).save(example_bank());
  std::string text = read();
  text[text.find('\n') + 1] = 'X';  // the first character of line 2
  write(text);
  try {
    Storage(path).load();
    FAIL() << "the damaged file was loaded";
  } catch (const StorageError& error) {
    EXPECT_NE(std::string(error.what()).find("line 2"), std::string::npos)
        << error.what();
  }
}

TEST_F(StorageTest, WellFormedLinesThatBreakTheRulesAreRefused) {
  const std::vector<std::string> bank = {"bank", "1", "2"};
  const std::vector<std::string> asha = {"account", "1", "savings", "0",
                                         "Asha"};
  const std::vector<std::vector<std::vector<std::string>>> files = {
      {{"bank", "2", "1"}, {"end", "1"}},            // newer format
      {{"bank", "1", "x"}, {"end", "1"}},            // not a number
      {{"bank", "1", "99999999999"}, {"end", "1"}},  // too big for an int
      {bank, {"account", "1", "gold", "0", "Asha"}, {"end", "2"}},
      {bank, {"account", "1", "savings", "0"}, {"end", "2"}},
      {bank, {"account", "1", "savings", "-5", "Asha"}, {"end", "2"}},
      {bank, {"surprise"}, {"end", "2"}},
      {bank, {}, {"end", "2"}},
      {bank,
       asha,
       {"transaction", "7", "deposit", "5", "0", "5"},
       {"end", "3"}},
      {bank, asha, {"transaction", "1", "gift", "5", "0", "5"}, {"end", "3"}},
      {bank,
       asha,
       {"transaction", "1", "deposit", "5", "0", "6"},
       {"end", "3"}},
      // An overdrawn savings account.
      {bank,
       asha,
       {"transaction", "1", "withdrawal", "5", "0", "-5"},
       {"end", "3"}},
  };
  for (std::size_t i = 0; i < files.size(); ++i) {
    write_records(files[i]);
    EXPECT_THROW(Storage(path).load(), StorageError) << "file " << i;
  }
  // The same helper with a correct file, to show the refusals mean something.
  write_records({bank, asha, {"end", "2"}});
  EXPECT_EQ(Storage(path).load().find(1).owner(), "Asha");
}

}  // namespace
