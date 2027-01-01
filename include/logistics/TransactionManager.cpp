#include "logistics/TransactionManager.h"

#include "logistics/InputValidation.h"

ValidationResult TransactionManager::validate(const Transaction& transaction) {
    ValidationResult check = InputValidation::validatePositiveID("transactionID", transaction.transactionID);
    if (!check.valid) return check;
    check = InputValidation::validatePositiveID("shipmentID", transaction.shipmentID);
    if (!check.valid) return check;
    check = InputValidation::validateTimeMinutes("timestampMinutes", transaction.timestampMinutes);
    if (!check.valid) return check;
    if (transaction.type == TransactionType::RerouteExpense) return ValidationResult::ok();
    return InputValidation::validateNonNegative("amount", transaction.amount);
}

ValidationResult TransactionManager::record(TransactionType type, int shipmentID, long long amount,
                                            int timestampMinutes, const std::string& description,
                                            int& outID) {
    Transaction transaction;
    transaction.transactionID = nextID_;
    transaction.shipmentID = shipmentID;
    transaction.type = type;
    transaction.amount = amount;
    transaction.timestampMinutes = timestampMinutes;
    transaction.description = description;
    ValidationResult check = validate(transaction);
    if (!check.valid) return check;
    records_.insert(transaction.transactionID, transaction);
    order_.pushBack(transaction.transactionID);
    outID = transaction.transactionID;
    ++nextID_;
    return ValidationResult::ok();
}

ValidationResult TransactionManager::restore(const Transaction& transaction) {
    ValidationResult check = validate(transaction);
    if (!check.valid) return check;
    if (records_.contains(transaction.transactionID)) {
        return ValidationResult::fail(ValidationErrorCode::DuplicateRecord, "transactionID",
                                      "transaction " + std::to_string(transaction.transactionID) +
                                          " already exists");
    }
    records_.insert(transaction.transactionID, transaction);
    order_.pushBack(transaction.transactionID);
    if (transaction.transactionID >= nextID_) nextID_ = transaction.transactionID + 1;
    return ValidationResult::ok();
}

const Transaction* TransactionManager::find(int transactionID) const {
    return records_.search(transactionID);
}

DoublyLinkedList<int> TransactionManager::transactionIDsForShipment(int shipmentID) const {
    DoublyLinkedList<int> ids;
    order_.traverseForward([&](int id) {
        const Transaction* transaction = records_.search(id);
        if (transaction != nullptr && transaction->shipmentID == shipmentID) ids.pushBack(id);
    });
    return ids;
}

long long TransactionManager::totalByType(TransactionType type) const {
    long long total = 0;
    order_.traverseForward([&](int id) {
        const Transaction* transaction = records_.search(id);
        if (transaction != nullptr && transaction->type == type) total += transaction->amount;
    });
    return total;
}

void TransactionManager::clear() noexcept {
    records_.clear();
    order_.clear();
    nextID_ = 1;
}
