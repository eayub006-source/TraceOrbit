#pragma once

// Append-only financial ledger (Eshal guide §2/§3/§6).
// Transactions are never edited or deleted; corrections are new records.
// Amounts are non-negative, except RerouteExpense, which may be negative when a
// reroute is cheaper than the previously planned route (a saving).
//
// Integer limits:
//  - Transaction IDs are positive `int` values. When a transaction with ID
//    INT_MAX is restored (or recorded), no further ID can be allocated: the
//    manager enters an exhausted state in which `record` fails with
//    ValidationErrorCode::Overflow on field "transactionID" and the ledger is
//    left unchanged. `canRecord()` reports this up front so callers can reject
//    a multi-step command before mutating anything. `nextTransactionID()`
//    keeps returning the next free ID; when exhausted it returns INT_MAX, which
//    is already in use and therefore no longer allocatable.
//  - Per-type totals are kept in `long long`. `record` and `restore` reject a
//    transaction whose amount would overflow (or underflow) the total for its
//    type, so a stored ledger can always be summed exactly. `totalByType`
//    still uses checked arithmetic defensively and saturates at LLONG_MAX /
//    LLONG_MIN, a state unreachable through the public API.

#include <cstddef>
#include <string>

#include "data_structures/DoublyLinkedList.h"
#include "data_structures/HashTable.h"
#include "logistics/ValidationResult.h"
#include "models/Transaction.h"

class TransactionManager {
public:
    TransactionManager() = default;

    // Records a transaction with the next free ID and returns it via outID.
    // Rejects with Overflow on "transactionID" when no ID remains, and on
    // "amount" when the per-type total would overflow.
    ValidationResult record(TransactionType type, int shipmentID, long long amount,
                            int timestampMinutes, const std::string& description, int& outID);

    // Restores a transaction read from storage, keeping its original ID.
    // Restoring ID INT_MAX is valid and marks the ID space as exhausted.
    ValidationResult restore(const Transaction& transaction);

    const Transaction* find(int transactionID) const;

    // IDs of transactions for one shipment, in recording order.
    DoublyLinkedList<int> transactionIDsForShipment(int shipmentID) const;
    // IDs of every transaction, in recording order.
    const DoublyLinkedList<int>& recordingOrder() const noexcept { return order_; }

    long long totalByType(TransactionType type) const;

    // True while a further transaction ID can be allocated. When false,
    // `record` fails with Overflow on "transactionID".
    bool canRecord() const noexcept { return !idSpaceExhausted_; }

    std::size_t size() const noexcept { return records_.size(); }
    int nextTransactionID() const noexcept { return nextID_; }
    void clear() noexcept;

private:
    static ValidationResult validate(const Transaction& transaction);
    // Current total for one type; false when the sum itself overflows.
    bool sumByType(TransactionType type, long long& outTotal) const;

    HashTable<int, Transaction> records_;
    DoublyLinkedList<int> order_;
    int nextID_ = 1;
    // Set once a transaction with ID INT_MAX has been stored.
    bool idSpaceExhausted_ = false;
};
