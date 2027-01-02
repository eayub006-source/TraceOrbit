#pragma once

// Field-specific input validation shared by Eshal's logistics services.
// Every function returns a ValidationResult naming the offending field.

#include <string>

#include "logistics/ValidationResult.h"

namespace InputValidation {

// Accepts "S-101" or "101"; rejects empty text, signs, non-digits, zero and
// values above INT_MAX. Writes the numeric ID to `outID` on success.
ValidationResult parseShipmentID(const std::string& text, int& outID);

// Entity IDs (planets, vehicles, transactions) must be strictly positive.
ValidationResult validatePositiveID(const std::string& field, long long id);

// Resource names must be non-empty, without leading/trailing spaces, and at
// most 64 characters.
ValidationResult validateResourceName(const std::string& name);

// Quantities must be strictly positive.
ValidationResult validateQuantity(long long quantity);

// Prices, weights, fuel, fees and other monetary/physical amounts: >= 0.
ValidationResult validateNonNegative(const std::string& field, long long value);

// Simulation timestamps in minutes: >= 0.
ValidationResult validateTimeMinutes(const std::string& field, long long minutes);

// Cargo weight must not exceed vehicle capacity (400 fits, 401 is rejected for 400).
ValidationResult validateCargoWeight(long long cargoWeight, long long vehicleCapacity);

// Strict decimal integer parser (optional leading '-'); rejects empty text,
// trailing garbage and overflow.
bool parseInt64(const std::string& text, long long& out);

// Overflow-checked arithmetic for financial totals.
bool checkedMultiply(long long a, long long b, long long& out);
bool checkedAdd(long long a, long long b, long long& out);

}  // namespace InputValidation
