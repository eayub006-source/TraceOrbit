#include "logistics/TransactionManager.h"

#include <climits>

#include "logistics/InputValidation.h"

namespace {

ValidationResult noIDRemaining() {
    return ValidationResult::fail(ValidationErrorCode::Overflow, "transactionID",
                                  "no transaction ID remains: the ledger already holds the "
                                  "maximum transaction ID (INT_MAX)");
}

}  // namespace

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

bool TransactionManager::sumByType(TransactionType type, long long& outTotal) const {
    long long total = 0;
    bool ok = true;
    order_.traverseForward([&](int id) {
        if (!ok) return;
        const Transaction* transaction = records_.search(id);
        if (transaction == nullptr || transaction->type != type) return;
        long long next = 0;
        if (!InputValidation::checkedAdd(total, transaction->amount, next)) {
            ok = false;
            return;
        }
        total = next;
    });
    if (!ok) return false;
    outTotal = total;
    return true;
}

ValidationResult TransactionManager::record(TransactionType type, int shipmentID, long long amount,
                                            int timestampMinutes, const std::string& description,
                                            int& outID) {
    if (idSpaceExhausted_) return noIDRemaining();

    Transaction transaction;
    transaction.transactionID = nextID_;
    transaction.shipmentID = shipmentID;
    transaction.type = type;
    transaction.amount = amount;
    transaction.timestampMinutes = timestampMinutes;
    transaction.description = description;
    ValidationResult check = validate(transaction);
    if (!check.valid) return check;
    if (records_.contains(transaction.transactionID)) {
        return ValidationResult::fail(ValidationErrorCode::DuplicateRecord, "transactionID",
                                      "transaction " + std::to_string(transaction.transactionID) +
                                          " already exists");
    }

    // The per-type total must stay representable so stored ledgers always sum exactly.
    long long existingTotal = 0;
    if (!sumByType(type, existingTotal)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "amount",
                                      "total for this transaction type overflows");
    }
    long long newTotal = 0;
    if (!InputValidation::checkedAdd(existingTotal, transaction.amount, newTotal)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "amount",
                                      "recording this amount would overflow the total for its "
                                      "transaction type");
    }

    records_.insert(transaction.transactionID, transaction);
    order_.pushBack(transaction.transactionID);
    outID = transaction.transactionID;
    if (transaction.transactionID == INT_MAX) {
        // INT_MAX is the last allocatable ID: keep nextID_ there and mark the
        // space exhausted so the next record() is rejected instead of overflowing.
        idSpaceExhausted_ = true;
        nextID_ = INT_MAX;
    } else {
        nextID_ = transaction.transactionID + 1;
    }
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

    // A restored ledger must stay exactly summable; reject amounts that would
    // overflow (or underflow) the total for their type.
    long long existingTotal = 0;
    if (!sumByType(transaction.type, existingTotal)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "amount",
                                      "total for this transaction type overflows");
    }
    long long newTotal = 0;
    if (!InputValidation::checkedAdd(existingTotal, transaction.amount, newTotal)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "amount",
                                      "restoring this amount would overflow the total for its "
                                      "transaction type");
    }

    records_.insert(transaction.transactionID, transaction);
    order_.pushBack(transaction.transactionID);
    if (transaction.transactionID >= nextID_) {
        if (transaction.transactionID == INT_MAX) {
            // Restoring INT_MAX is valid, but it leaves no ID to allocate next;
            // compute the successor in long long so the boundary never overflows.
            idSpaceExhausted_ = true;
            nextID_ = INT_MAX;
        } else {
            nextID_ = transaction.transactionID + 1;
        }
    }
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
    // record() and restore() guarantee the exact total fits in long long, so this
    // loop never overflows for any ledger built through the public API. The
    // checked addition and saturation are a defensive guard only.
    long long total = 0;
    order_.traverseForward([&](int id) {
        const Transaction* transaction = records_.search(id);
        if (transaction == nullptr || transaction->type != type) return;
        long long next = 0;
        if (!InputValidation::checkedAdd(total, transaction->amount, next)) {
            next = transaction->amount > 0 ? LLONG_MAX : LLONG_MIN;
        }
        total = next;
    });
    return total;
}

void TransactionManager::clear() noexcept {
    records_.clear();
    order_.clear();
    nextID_ = 1;
    idSpaceExhausted_ = false;
}
