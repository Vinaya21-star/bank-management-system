# Bank Accounts

An in-memory C++ exercise in classes and ownership. It models savings and current accounts, deposits, withdrawals, and transfers.

## Run it

Use a C++20 compiler and CMake 3.20 or newer. The first build fetches GoogleTest.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

```bash
./build/bank_demo
```

The demo deposits 2,000 cents and transfers 500. It prints balances of 1,500 and 500 cents.

## How it works

Start with [main.cpp](src/main.cpp) for the example and [bank.cpp](src/bank.cpp) for transfer logic. Accounts share an interface, while each account type decides how much can be withdrawn. Money is stored as whole cents, and a transfer checks both accounts before changing either balance.

## Try changing it

Try transferring more than the sender can withdraw. Check that the operation fails and both balances stay the same.

## Scope

The example uses test accounts and loses its state when the program exits.
