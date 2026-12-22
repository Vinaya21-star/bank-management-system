#include <iostream>
#include <memory>

#include "bank.hpp"
#include "current_account.hpp"
#include "savings_account.hpp"

int main() {
  Bank bank;
  const int savings = bank.open(
      std::make_unique<SavingsAccount>(bank.next_id(), "Sam"));
  const int current = bank.open(
      std::make_unique<CurrentAccount>(bank.next_id(), "Lee", 1000));

  bank.deposit(savings, 2000);
  bank.transfer(savings, current, 500);

  std::cout << "Savings balance: " << bank.find(savings).balance() << " cents\n"
            << "Current balance: " << bank.find(current).balance() << " cents\n";
}
