#pragma once

// Append-only financial ledger (Eshal guide §2/§3/§6).
// Transactions are never edited or deleted; corrections are new records.
// Amounts are non-negative, except RerouteExpense, which may be negative when a
// reroute is cheaper than the previously planned route (a saving).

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
    ValidationResult record(TransactionType type, int shipmentID, long long amount,
                            int timestampMinutes, const std::string& description, int& outID);

    // Restores a transaction read from storage, keeping its original ID.
    ValidationResult restore(const Transaction& transaction);

    const Transaction* find(int transactionID) const;

    // IDs of transactions for one shipment, in recording order.
    DoublyLinkedList<int> transactionIDsForShipment(int shipmentID) const;
    // IDs of every transaction, in recording order.
    const DoublyLinkedList<int>& recordingOrder() const noexcept { return order_; }

    long long totalByType(TransactionType type) const;

    std::size_t size() const noexcept { return records_.size(); }
    int nextTransactionID() const noexcept { return nextID_; }
    void clear() noexcept;

private:
    static ValidationResult validate(const Transaction& transaction);

    HashTable<int, Transaction> records_;
    DoublyLinkedList<int> order_;
    int nextID_ = 1;
};
