#pragma once

#include <cstdint>
#include <istream>
#include <ostream>
#include <string>

#include "bank.hpp"
#include "storage.hpp"

// The text menu: the only code that reads what people type or prints. The
// streams are passed in, so the tests can use strings instead of a terminal.
class Menu {
 public:
  Menu(Bank& bank, const Storage& storage, std::istream& in, std::ostream& out)
      : bank_(bank), storage_(storage), in_(in), out_(out) {}

  // Runs until the user quits or the input ends. The bank is saved after every
  // change. Returns false if the last changes could not be saved.
  bool run();

 private:
  void run_command(int choice);
  void open_savings();
  void open_current();
  void deposit();
  void withdraw();
  void transfer();
  void show_statement();
  void list_accounts();
  void month_end();
  void close_account();

  void save();

  // These ask until the answer is usable, and throw EndOfInput (menu.cpp) if
  // there is no more input.
  std::string read_line(const std::string& prompt);
  int read_number(const std::string& prompt);
  std::int64_t read_money(const std::string& prompt);

  Bank& bank_;
  const Storage& storage_;
  std::istream& in_;
  std::ostream& out_;
  bool unsaved_ = false;
};
