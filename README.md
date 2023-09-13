# Bank management system

A command-line program that opens savings and current accounts, moves money
between them and shows each account's history. Everything is saved to a text
file after every change and loaded again at the next start.

## Build, run and test

Needs a C++20 compiler with `std::format` (GCC 13 or newer), CMake 3.20 and
Linux, macOS or WSL2. The first build downloads GoogleTest.

```bash
cmake -B build -DASAN=ON && cmake --build build
ctest --test-dir build --output-on-failure
./build/bank my-bank.txt      # the default file is bank.txt
```

## Design

| Part | Responsibility |
|---|---|
| `Account` | Balance, history, and the rules every account shares |
| `SavingsAccount`, `CurrentAccount` | Interest; overdraft limit |
| `Bank` | Owns the accounts, runs transfers and month end |
| `Storage`, `record` | The data file; one encoded line in it |
| `Menu`, `money` | All input and output; amounts as text |

- **Money is whole cents in `std::int64_t`.** Deposits and interest that would
  overflow are refused before anything changes.
- **`Bank` knows only the `Account` interface** and never prints. The menu hands
  it a finished account. `tests/third_account_type_test.cpp` adds a third type
  without touching `Bank`; loading one from the file takes one more case in
  `make_account` in `storage.cpp`.
- **Transfers check both accounts first**, so once money moves neither side can
  refuse.
- **Interest** is balance x yearly rate / 12, rounded to the nearest cent with
  half a cent rounded up. "Run month end" pays it each time it is chosen.
- **Only accounts at exactly zero can be closed.** Closing removes the account
  and its history. Its number is never used again.

### The data file

Each line is one record ending in a checksum. Commas, line breaks and
backslashes in names are escaped, so any name fits on one line:

```
account,1,savings,250,Rao\c Asha,60d4d5cd
transaction,1,deposit,100000,1797907373,100000,2b07338f
```

A save writes `<file>.tmp`, syncs it to disk and renames it over the old file,
so an interrupted save leaves the complete old version.

**A damaged file is refused as a whole.** The program names the line, exits with
code 1 and doesn't change the file. Skipping the line would lose money without
anyone noticing, and the next save would make that permanent. Loading replays
every transaction through `deposit` and `withdraw`, so a balance that doesn't
follow from its history is refused too, as are missing or repeated lines. A
missing file means a first run and gives an empty bank.

## Results

All 83 tests pass with no compiler warnings, both in a normal build and with
AddressSanitizer and UndefinedBehaviorSanitizer (GCC 16.2.1, Linux). They
include 1,000 random transfers that keep the total unchanged, a save cut off
half way through the write, and a data file with every single byte changed in
turn. There is no benchmark, because the project has no speed goal.

## Known limits

- One user at a time. Two programs on the same file would overwrite each
  other's changes; that would need a file lock, and a mutex in `Bank` for
  threads.
- A damaged file has to be repaired or restored from your own copy by hand.
- Every save rewrites the whole file, which gets slower as the history grows.
- The checksum catches accidents, not somebody editing the file on purpose.
- Running out of memory in the middle of a transfer isn't handled.
- Only tested on Linux. Power loss itself was not tested, only a process that
  dies during a save.
