#include "logistics/InputValidation.h"

#include <cerrno>
#include <climits>
#include <cstdlib>

namespace InputValidation {

namespace {
constexpr std::size_t kMaxResourceNameLength = 64;
}

bool parseInt64(const std::string& text, long long& out) {
    if (text.empty()) return false;
    std::size_t pos = 0;
    if (text[0] == '-' || text[0] == '+') pos = 1;
    if (pos >= text.size()) return false;
    for (std::size_t i = pos; i < text.size(); ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
    }
    errno = 0;
    char* end = nullptr;
    long long value = std::strtoll(text.c_str(), &end, 10);
    if (errno == ERANGE || end == nullptr || *end != '\0') return false;
    out = value;
    return true;
}

ValidationResult parseShipmentID(const std::string& text, int& outID) {
    std::string digits = text;
    if (digits.size() > 2 && (digits[0] == 'S' || digits[0] == 's') && digits[1] == '-') {
        digits = digits.substr(2);
    }
    if (digits.empty() || digits[0] == '+' || digits[0] == '-') {
        return ValidationResult::fail(ValidationErrorCode::InvalidShipmentID, "shipmentID",
                                      "shipment ID must look like S-101 or 101");
    }
    long long value = 0;
    if (!parseInt64(digits, value) || value <= 0 || value > INT_MAX) {
        return ValidationResult::fail(ValidationErrorCode::InvalidShipmentID, "shipmentID",
                                      "shipment ID must be a positive integer");
    }
    outID = static_cast<int>(value);
    return ValidationResult::ok();
}

ValidationResult validatePositiveID(const std::string& field, long long id) {
    if (id <= 0 || id > INT_MAX) {
        return ValidationResult::fail(ValidationErrorCode::InvalidShipmentID, field,
                                      field + " must be a positive integer");
    }
    return ValidationResult::ok();
}

ValidationResult validateResourceName(const std::string& name) {
    if (name.empty()) {
        return ValidationResult::fail(ValidationErrorCode::InvalidName, "resourceName",
                                      "resource name must not be empty");
    }
    if (name.front() == ' ' || name.back() == ' ') {
        return ValidationResult::fail(ValidationErrorCode::InvalidName, "resourceName",
                                      "resource name must not start or end with a space");
    }
    if (name.size() > kMaxResourceNameLength) {
        return ValidationResult::fail(ValidationErrorCode::InvalidName, "resourceName",
                                      "resource name must be at most 64 characters");
    }
    return ValidationResult::ok();
}

ValidationResult validateQuantity(long long quantity) {
    if (quantity <= 0) {
        return ValidationResult::fail(ValidationErrorCode::NonPositiveQuantity, "quantity",
                                      "quantity must be greater than zero");
    }
    if (quantity > INT_MAX) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "quantity",
                                      "quantity exceeds the supported maximum");
    }
    return ValidationResult::ok();
}

ValidationResult validateNonNegative(const std::string& field, long long value) {
    if (value < 0) {
        return ValidationResult::fail(ValidationErrorCode::NegativeValue, field,
                                      field + " must not be negative");
    }
    return ValidationResult::ok();
}

ValidationResult validateTimeMinutes(const std::string& field, long long minutes) {
    if (minutes < 0 || minutes > INT_MAX) {
        return ValidationResult::fail(ValidationErrorCode::InvalidTime, field,
                                      field + " must be between 0 and INT_MAX minutes");
    }
    return ValidationResult::ok();
}

ValidationResult validateCargoWeight(long long cargoWeight, long long vehicleCapacity) {
    if (cargoWeight < 0) {
        return ValidationResult::fail(ValidationErrorCode::NegativeValue, "cargoWeight",
                                      "cargo weight must not be negative");
    }
    if (cargoWeight > vehicleCapacity) {
        return ValidationResult::fail(ValidationErrorCode::OverweightCargo, "cargoWeight",
                                      "cargo weight " + std::to_string(cargoWeight) +
                                          " exceeds vehicle capacity " +
                                          std::to_string(vehicleCapacity));
    }
    return ValidationResult::ok();
}

bool checkedMultiply(long long a, long long b, long long& out) {
    if (a != 0 && b != 0) {
        if (a > 0 ? (b > 0 ? a > LLONG_MAX / b : b < LLONG_MIN / a)
                  : (b > 0 ? a < LLONG_MIN / b : a != 0 && b < LLONG_MAX / a)) {
            return false;
        }
    }
    out = a * b;
    return true;
}

bool checkedAdd(long long a, long long b, long long& out) {
    if ((b > 0 && a > LLONG_MAX - b) || (b < 0 && a < LLONG_MIN - b)) return false;
    out = a + b;
    return true;
}

}  // namespace InputValidation
