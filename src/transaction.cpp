#include "transaction.hpp"

#include <chrono>

std::string to_string(TransactionType type) {
  switch (type) {
    case TransactionType::Deposit:
      return "deposit";
    case TransactionType::Withdrawal:
      return "withdrawal";
    case TransactionType::TransferIn:
      return "transfer in";
    case TransactionType::TransferOut:
      return "transfer out";
    case TransactionType::Interest:
      return "interest";
  }
  return "unknown";
}

std::optional<TransactionType> transaction_type_from(const std::string& name) {
  for (TransactionType type :
       {TransactionType::Deposit, TransactionType::Withdrawal,
        TransactionType::TransferIn, TransactionType::TransferOut,
        TransactionType::Interest}) {
    if (to_string(type) == name) {
      return type;
    }
  }
  return std::nullopt;
}

std::int64_t unix_now() {
  const auto since_1970 = std::chrono::system_clock::now().time_since_epoch();
  return std::chrono::duration_cast<std::chrono::seconds>(since_1970).count();
}
