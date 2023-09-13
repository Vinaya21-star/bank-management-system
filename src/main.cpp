#include <iostream>

#include "bank.hpp"
#include "menu.hpp"
#include "storage.hpp"
#include "storage_error.hpp"

// Usage: bank [data file]
int main(int argc, char* argv[]) {
  if (argc > 2) {
    std::cerr << "Usage: bank [data file]\n";
    return 2;
  }
  const Storage storage(argc == 2 ? argv[1] : "bank.txt");
  try {
    Bank bank = storage.load();
    return Menu(bank, storage, std::cin, std::cout).run() ? 0 : 1;
  } catch (const StorageError& error) {
    // Stop here instead of starting with an empty or partial bank, because the
    // first save would overwrite what can still be repaired.
    std::cerr << "The data file could not be loaded and was not changed.\n"
              << error.what() << "\n";
    return 1;
  }
}
