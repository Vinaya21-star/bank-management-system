#include "storage.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <charconv>
#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "bank_error.hpp"
#include "current_account.hpp"
#include "record.hpp"
#include "savings_account.hpp"
#include "storage_error.hpp"

namespace {

const std::string kFormatVersion = "1";

using Fields = std::vector<std::string>;

// A new account type needs one more line here.
std::unique_ptr<Account> make_account(const std::string& type, int id,
                                      const std::string& owner,
                                      std::int64_t terms) {
  if (type == "savings") {
    return std::make_unique<SavingsAccount>(id, owner, terms);
  }
  if (type == "current") {
    return std::make_unique<CurrentAccount>(id, owner, terms);
  }
  throw StorageError("unknown account type '" + type + "'");
}

// Works for int and std::int64_t. The whole text must be a number that fits.
template <typename Integer>
Integer parse_integer(const std::string& text) {
  Integer value = 0;
  const char* end = text.data() + text.size();
  const auto [stopped_at, error] = std::from_chars(text.data(), end, value);
  if (error != std::errc() || stopped_at != end) {
    throw StorageError("'" + text + "' isn't a valid number");
  }
  return value;
}

void require_record(const Fields& fields, const std::string& name,
                    std::size_t count) {
  if (fields.empty() || fields[0] != name || fields.size() != count) {
    throw StorageError("expected a complete '" + name + "' record");
  }
}

// Builds a bank from records, one line at a time.
class Loader {
 public:
  void add_line(const std::string& line) {
    if (ended_) {
      throw StorageError("there is data after the end record");
    }
    const Fields fields = decode_record(line);
    if (lines_ == 0) {
      add_header(fields);
    } else if (fields.at(0) == "account") {
      add_account(fields);
    } else if (fields.at(0) == "transaction") {
      add_transaction(fields);
    } else if (fields.at(0) == "end") {
      add_end(fields);
    } else {
      throw StorageError("unknown record '" + fields.at(0) + "'");
    }
    ++lines_;
  }

  Bank finish() {
    if (!ended_) {
      throw StorageError("the file stops before its end record");
    }
    Bank bank(next_id_);
    for (auto& [id, account] : accounts_) {
      bank.open(std::move(account));
    }
    return bank;
  }

 private:
  void add_header(const Fields& fields) {
    require_record(fields, "bank", 3);
    if (fields[1] != kFormatVersion) {
      throw StorageError("unknown format version '" + fields[1] + "'");
    }
    next_id_ = parse_integer<int>(fields[2]);
  }

  void add_account(const Fields& fields) {
    require_record(fields, "account", 5);
    const int id = parse_integer<int>(fields[1]);
    if (accounts_.contains(id)) {
      throw StorageError("account " + fields[1] + " appears twice");
    }
    accounts_[id] = make_account(fields[2], id, fields[4],
                                 parse_integer<std::int64_t>(fields[3]));
  }

  // Runs the transaction again, so the rules for deposits and withdrawals also
  // check the file, and the balance is never set from outside the account.
  void add_transaction(const Fields& fields) {
    require_record(fields, "transaction", 6);
    const auto found = accounts_.find(parse_integer<int>(fields[1]));
    if (found == accounts_.end()) {
      throw StorageError("transaction for unknown account " + fields[1]);
    }
    Account& account = *found->second;

    const auto type = transaction_type_from(fields[2]);
    if (!type) {
      throw StorageError("unknown transaction type '" + fields[2] + "'");
    }
    const auto cents = parse_integer<std::int64_t>(fields[3]);
    const auto time = parse_integer<std::int64_t>(fields[4]);
    if (is_incoming(*type)) {
      account.deposit(cents, *type, time);
    } else {
      account.withdraw(cents, *type, time);
    }
    if (account.balance() != parse_integer<std::int64_t>(fields[5])) {
      throw StorageError("the balance doesn't follow from the history");
    }
  }

  void add_end(const Fields& fields) {
    require_record(fields, "end", 2);
    if (parse_integer<int>(fields[1]) != lines_) {
      throw StorageError("lines are missing or repeated");
    }
    ended_ = true;
  }

  std::map<int, std::unique_ptr<Account>> accounts_;
  int next_id_ = 1;
  int lines_ = 0;
  bool ended_ = false;
};

std::string to_text(const Bank& bank) {
  int lines = 0;
  std::string text;
  const auto add = [&](const Fields& fields) {
    text += encode_record(fields) + "\n";
    ++lines;
  };

  add({"bank", kFormatVersion, std::to_string(bank.next_id())});
  for (const Account* account : bank.accounts()) {
    const std::string id = std::to_string(account->id());
    add({"account", id, account->type_name(), std::to_string(account->terms()),
         account->owner()});
    for (const Transaction& entry : account->history()) {
      add({"transaction", id, to_string(entry.type),
           std::to_string(entry.cents), std::to_string(entry.time),
           std::to_string(entry.balance_after)});
    }
  }
  add({"end", std::to_string(lines)});
  return text;
}

// Waits until the operating system has put a file or directory on the disk.
// The standard library has no function for this, so it uses the Unix calls.
void sync_to_disk(const std::filesystem::path& path) {
  const int fd = ::open(path.c_str(), O_RDONLY);
  const bool synced = fd != -1 && ::fsync(fd) == 0;
  if (fd != -1) {
    ::close(fd);
  }
  if (!synced) {
    throw StorageError("could not flush " + path.string() + " to disk");
  }
}

void write_file(const std::filesystem::path& path, const std::string& text) {
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  file << text;
  file.close();  // the last bytes are written here, so check afterwards
  if (!file) {
    throw StorageError("could not write " + path.string());
  }
  sync_to_disk(path);
}

}  // namespace

Bank Storage::load() const {
  std::error_code error;
  const bool exists = std::filesystem::exists(path_, error);
  if (error) {
    // For example no permission. Treating this as "no file yet" would start an
    // empty bank and later save it over the real one.
    throw StorageError("could not open " + path_.string() + ": " +
                       error.message());
  }
  if (!exists) {
    return Bank();
  }

  std::ifstream file(path_, std::ios::binary);
  if (!file) {
    throw StorageError("could not open " + path_.string());
  }
  Loader loader;
  std::string line;
  int line_number = 0;
  try {
    while (std::getline(file, line)) {
      ++line_number;
      loader.add_line(line);
    }
    if (file.bad()) {
      throw StorageError("could not read the rest of the file");
    }
    return loader.finish();
  } catch (const std::runtime_error& problem) {
    // Either a StorageError from here or a BankError from an account that
    // refused what the file says.
    throw StorageError(path_.string() + ", line " +
                       std::to_string(line_number) + ": " + problem.what());
  }
}

void Storage::save(const Bank& bank) const {
  std::filesystem::path temporary = path_;
  temporary += ".tmp";
  try {
    write_file(temporary, to_text(bank));
    // Renaming replaces the old file in one step: whenever the program or the
    // machine stops, the file is either the complete old one or the complete
    // new one. That needs the new content on disk first, hence the sync above.
    std::filesystem::rename(temporary, path_);
  } catch (const std::runtime_error& problem) {
    std::error_code ignored;  // the first problem is the one worth reporting
    std::filesystem::remove(temporary, ignored);
    throw StorageError(problem.what());
  }
  // The rename itself is stored in the directory.
  const std::filesystem::path directory = path_.parent_path();
  sync_to_disk(directory.empty() ? "." : directory);
}
