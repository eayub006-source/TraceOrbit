#include "logistics/Inventory.h"

#include "logistics/InputValidation.h"

ValidationResult Inventory::registerResource(const std::string& name, long long unitWeight,
                                             long long bookUnitCost) {
    ValidationResult check = InputValidation::validateResourceName(name);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("unitWeight", unitWeight);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("bookUnitCost", bookUnitCost);
    if (!check.valid) return check;
    if (records_.contains(name)) {
        return ValidationResult::fail(ValidationErrorCode::DuplicateResource, "resourceName",
                                      "resource '" + name + "' is already registered");
    }
    ResourceRecord record;
    record.name = name;
    record.unitWeight = unitWeight;
    record.bookUnitCost = bookUnitCost;
    records_.insert(name, record);
    return ValidationResult::ok();
}

ValidationResult Inventory::addStock(const std::string& name, long long quantity) {
    ValidationResult check = InputValidation::validateQuantity(quantity);
    if (!check.valid) return check;
    ResourceRecord* record = records_.search(name);
    if (record == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownResource, "resourceName",
                                      "resource '" + name + "' is not registered");
    }
    if (static_cast<long long>(record->stockQuantity) + quantity > 2147483647LL) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "quantity",
                                      "stock would exceed the supported maximum");
    }
    record->stockQuantity += static_cast<int>(quantity);
    return ValidationResult::ok();
}

ValidationResult Inventory::restoreRecord(const ResourceRecord& record) {
    ValidationResult check = InputValidation::validateResourceName(record.name);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("unitWeight", record.unitWeight);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("bookUnitCost", record.bookUnitCost);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("stockQuantity", record.stockQuantity);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("reservedQuantity", record.reservedQuantity);
    if (!check.valid) return check;
    if (record.reservedQuantity > record.stockQuantity) {
        return ValidationResult::fail(ValidationErrorCode::InsufficientStock, "reservedQuantity",
                                      "reserved quantity exceeds stock for '" + record.name + "'");
    }
    if (records_.contains(record.name)) {
        return ValidationResult::fail(ValidationErrorCode::DuplicateResource, "resourceName",
                                      "resource '" + record.name + "' is already registered");
    }
    records_.insert(record.name, record);
    return ValidationResult::ok();
}

const ResourceRecord* Inventory::findResource(const std::string& name) const {
    return records_.search(name);
}

int Inventory::availableQuantity(const std::string& name) const {
    const ResourceRecord* record = records_.search(name);
    return record != nullptr ? record->availableQuantity() : 0;
}

ValidationResult Inventory::allocate(const std::string& name, long long quantity,
                                     long long marketUnitValue, CargoItem& outItem) {
    ValidationResult check = InputValidation::validateQuantity(quantity);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("marketUnitValue", marketUnitValue);
    if (!check.valid) return check;
    ResourceRecord* record = records_.search(name);
    if (record == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownResource, "resourceName",
                                      "resource '" + name + "' is not registered");
    }
    if (static_cast<long long>(record->availableQuantity()) < quantity) {
        return ValidationResult::fail(ValidationErrorCode::InsufficientStock, "quantity",
                                      "only " + std::to_string(record->availableQuantity()) +
                                          " units of '" + name + "' are available");
    }
    record->reservedQuantity += static_cast<int>(quantity);
    outItem.resourceName = name;
    outItem.quantity = static_cast<int>(quantity);
    outItem.unitWeight = record->unitWeight;
    outItem.bookUnitCost = record->bookUnitCost;
    outItem.marketUnitValue = marketUnitValue;
    return ValidationResult::ok();
}

ValidationResult Inventory::releaseAllocation(const CargoItem& item) {
    ResourceRecord* record = records_.search(item.resourceName);
    if (record == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownResource, "resourceName",
                                      "resource '" + item.resourceName + "' is not registered");
    }
    if (item.quantity <= 0 || item.quantity > record->reservedQuantity) {
        return ValidationResult::fail(ValidationErrorCode::InsufficientStock, "quantity",
                                      "cannot release more than is reserved");
    }
    record->reservedQuantity -= item.quantity;
    return ValidationResult::ok();
}

ValidationResult Inventory::consumeAllocation(const CargoItem& item) {
    ResourceRecord* record = records_.search(item.resourceName);
    if (record == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownResource, "resourceName",
                                      "resource '" + item.resourceName + "' is not registered");
    }
    if (item.quantity <= 0 || item.quantity > record->reservedQuantity) {
        return ValidationResult::fail(ValidationErrorCode::InsufficientStock, "quantity",
                                      "cannot consume more than is reserved");
    }
    record->reservedQuantity -= item.quantity;
    record->stockQuantity -= item.quantity;
    return ValidationResult::ok();
}
