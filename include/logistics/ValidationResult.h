#pragma once

// Field-specific validation result for Eshal's module (guide §3:
// "Return ValidationResult with field-specific reason").

#include <string>

enum class ValidationErrorCode {
    None,
    InvalidShipmentID,
    DuplicateShipmentID,
    UnknownPlanet,
    UnknownVehicle,
    UnavailableVehicle,
    UnknownResource,
    NonPositiveQuantity,
    OverweightCargo,
    NegativeValue,
    InvalidStatus,
    InvalidTime,
    NotFound,
    RouteUnavailable,
    PersistenceError,
    DuplicateRecord,
    DuplicateResource,
    InvalidName,
    InsufficientStock,
    MissingQuote,
    InsufficientFuel,
    InvalidTransition,
    NotConnected,
    Overflow,
    InvalidFormat,
    EmptyCargo,
    InvalidRoute,
    InvalidCount  // a count or limit argument (e.g. topK) is out of range
};

struct ValidationResult {
    bool valid = true;
    ValidationErrorCode code = ValidationErrorCode::None;
    std::string field;
    std::string reason;

    static ValidationResult ok() { return ValidationResult{}; }

    static ValidationResult fail(ValidationErrorCode errorCode,
                                 const std::string& errorField,
                                 const std::string& errorReason) {
        ValidationResult result;
        result.valid = false;
        result.code = errorCode;
        result.field = errorField;
        result.reason = errorReason;
        return result;
    }
};
