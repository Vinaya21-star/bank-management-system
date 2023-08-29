#pragma once

#include <cstdint>

enum class TransactionType {
  Deposit,
  Withdrawal,
  TransferIn,
  TransferOut,
  Interest,
};

// True for the types that add money to an account.
constexpr bool is_incoming(TransactionType type) {
  return type == TransactionType::Deposit ||
         type == TransactionType::TransferIn ||
         type == TransactionType::Interest;
}

// One line of an account's history.
struct Transaction {
  TransactionType type;
  std::int64_t cents;          // always positive; the type gives the direction
  std::int64_t time;           // seconds since 1970-01-01 UTC
  std::int64_t balance_after;  // in cents

  bool operator==(const Transaction&) const = default;
};

// The current time in the form that Transaction stores.
std::int64_t unix_now();
