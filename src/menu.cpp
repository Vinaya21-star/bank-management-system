#include "menu.hpp"

#include <chrono>
#include <format>
#include <memory>
#include <optional>

#include "bank_error.hpp"
#include "current_account.hpp"
#include "money.hpp"
#include "parse.hpp"
#include "savings_account.hpp"
#include "storage_error.hpp"

namespace {

// Thrown when the input ends, for example with Ctrl+D. It can happen at any
// question, and an exception gets from there back to run() without every
// function in between having to pass it on. Nothing has changed at that point,
// because each command asks all its questions before it acts.
struct EndOfInput {};

constexpr const char* kOptions = R"(
1 Open savings account    6 Show balance and history
2 Open current account    7 List accounts
3 Deposit                 8 Run month end
4 Withdraw                9 Close account
5 Transfer                0 Quit
)";

std::string trim(const std::string& text) {
  const char* spaces = " \t\r";
  const std::size_t first = text.find_first_not_of(spaces);
  if (first == std::string::npos) {
    return "";
  }
  return text.substr(first, text.find_last_not_of(spaces) - first + 1);
}

// A name may hold a line break, which would look like an extra row on screen.
std::string on_one_line(std::string text) {
  for (char& c : text) {
    if (c == '\n' || c == '\r' || c == '\t') {
      c = ' ';
    }
  }
  return text;
}

std::string format_time(std::int64_t unix_time) {
  const std::chrono::sys_seconds time{std::chrono::seconds(unix_time)};
  return std::format("{:%Y-%m-%d %H:%M:%S}", time);
}

}  // namespace

bool Menu::run() {
  try {
    while (true) {
      out_ << kOptions;
      const int choice = read_number("Choice: ");
      if (choice == 0) {
        break;
      }
      run_command(choice);
    }
  } catch (const EndOfInput&) {
    out_ << "\n";
  }
  if (unsaved_) {
    save();  // one more try, the problem may be gone by now
  }
  return !unsaved_;
}

void Menu::run_command(int choice) {
  try {
    switch (choice) {
      case 1:
        return open_savings();
      case 2:
        return open_current();
      case 3:
        return deposit();
      case 4:
        return withdraw();
      case 5:
        return transfer();
      case 6:
        return show_statement();
      case 7:
        return list_accounts();
      case 8:
        return month_end();
      case 9:
        return close_account();
      default:
        out_ << "There is no option " << choice << ".\n";
    }
  } catch (const BankError& error) {
    out_ << "Not done: " << error.what() << ".\n";
  }
}

void Menu::open_savings() {
  const std::string owner = read_line("Owner's name: ");
  // A percentage with two decimals has the same form as money, and its
  // "cents" are exactly basis points: 2.50 becomes 250.
  const std::int64_t rate = read_money("Interest per year in %: ");
  const int id = bank_.open(
      std::make_unique<SavingsAccount>(bank_.next_id(), owner, rate));
  out_ << "Opened savings account " << id << ".\n";
  save();
}

void Menu::open_current() {
  const std::string owner = read_line("Owner's name: ");
  const std::int64_t limit = read_money("Overdraft limit: ");
  const int id = bank_.open(
      std::make_unique<CurrentAccount>(bank_.next_id(), owner, limit));
  out_ << "Opened current account " << id << ".\n";
  save();
}

void Menu::deposit() {
  const int id = read_number("Account number: ");
  const std::int64_t cents = read_money("Amount: ");
  bank_.deposit(id, cents);
  out_ << "New balance: " << format_money(bank_.find(id).balance()) << "\n";
  save();
}

void Menu::withdraw() {
  const int id = read_number("Account number: ");
  const std::int64_t cents = read_money("Amount: ");
  bank_.withdraw(id, cents);
  out_ << "New balance: " << format_money(bank_.find(id).balance()) << "\n";
  save();
}

void Menu::transfer() {
  const int from = read_number("From account number: ");
  const int to = read_number("To account number: ");
  const std::int64_t cents = read_money("Amount: ");
  bank_.transfer(from, to, cents);
  out_ << "Moved " << format_money(cents) << " from account " << from
       << " to account " << to << ".\n";
  save();
}

void Menu::show_statement() {
  const Account& account = bank_.find(read_number("Account number: "));
  out_ << "Account " << account.id() << " (" << account.type_name() << "), "
       << on_one_line(account.owner()) << "\n"
       << "Balance:   " << format_money(account.balance()) << "\n"
       << "Available: " << format_money(account.available()) << "\n";
  if (account.history().empty()) {
    out_ << "No transactions yet.\n";
    return;
  }
  out_ << std::format("{:<20} {:<13} {:>14} {:>14}\n", "Time (UTC)", "Type",
                      "Amount", "Balance");
  for (const Transaction& entry : account.history()) {
    const std::int64_t change =
        is_incoming(entry.type) ? entry.cents : -entry.cents;
    out_ << std::format("{:<20} {:<13} {:>14} {:>14}\n",
                        format_time(entry.time), to_string(entry.type),
                        format_money(change),
                        format_money(entry.balance_after));
  }
}

void Menu::list_accounts() {
  if (bank_.accounts().empty()) {
    out_ << "There are no accounts.\n";
    return;
  }
  out_ << std::format("{:>6} {:<8} {:>14}  {}\n", "Number", "Type", "Balance",
                      "Owner");
  for (const Account* account : bank_.accounts()) {
    out_ << std::format("{:>6} {:<8} {:>14}  {}\n", account->id(),
                        account->type_name(), format_money(account->balance()),
                        on_one_line(account->owner()));
  }
}

void Menu::month_end() {
  for (int id : bank_.month_end()) {
    out_ << "Account " << id << " could not be processed.\n";
  }
  out_ << "Month end finished.\n";
  save();
}

void Menu::close_account() {
  const int id = read_number("Account number: ");
  bank_.close(id);
  out_ << "Closed account " << id << ".\n";
  save();
}

void Menu::save() {
  try {
    storage_.save(bank_);
    unsaved_ = false;
  } catch (const StorageError& error) {
    unsaved_ = true;
    out_ << "WARNING: your changes are not saved yet: " << error.what() << "\n";
  }
}

std::string Menu::read_line(const std::string& prompt) {
  out_ << prompt;
  std::string line;
  if (!std::getline(in_, line)) {
    throw EndOfInput();
  }
  return trim(line);
}

int Menu::read_number(const std::string& prompt) {
  while (true) {
    const std::optional<int> number = parse_integer<int>(read_line(prompt));
    if (number) {
      return *number;
    }
    out_ << "Please type a whole number, such as 3.\n";
  }
}

std::int64_t Menu::read_money(const std::string& prompt) {
  while (true) {
    const std::optional<std::int64_t> cents = parse_money(read_line(prompt));
    if (cents) {
      return *cents;
    }
    out_ << "Please type a number with at most two decimals, such as 12.34.\n";
  }
}
