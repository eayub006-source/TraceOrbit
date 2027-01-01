#include "logistics/VehicleManager.h"

#include "logistics/InputValidation.h"

ValidationResult VehicleManager::addVehicle(const Vehicle& vehicle) {
    ValidationResult check = InputValidation::validatePositiveID("vehicleID", vehicle.vehicleID);
    if (!check.valid) return check;
    check = InputValidation::validatePositiveID("capacity", vehicle.capacity);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("fuelUnits", vehicle.fuelUnits);
    if (!check.valid) return check;
    if (vehicle.status != VehicleStatus::Available || vehicle.activeShipmentID != 0) {
        return ValidationResult::fail(ValidationErrorCode::InvalidStatus, "status",
                                      "a new vehicle must be Available with no active shipment");
    }
    if (vehicles_.contains(vehicle.vehicleID)) {
        return ValidationResult::fail(ValidationErrorCode::DuplicateRecord, "vehicleID",
                                      "vehicle " + std::to_string(vehicle.vehicleID) + " already exists");
    }
    vehicles_.insert(vehicle.vehicleID, vehicle);
    return ValidationResult::ok();
}

ValidationResult VehicleManager::restoreVehicle(const Vehicle& vehicle) {
    ValidationResult check = InputValidation::validatePositiveID("vehicleID", vehicle.vehicleID);
    if (!check.valid) return check;
    check = InputValidation::validatePositiveID("capacity", vehicle.capacity);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("fuelUnits", vehicle.fuelUnits);
    if (!check.valid) return check;
    bool busy = vehicle.status != VehicleStatus::Available;
    if (busy != (vehicle.activeShipmentID != 0)) {
        return ValidationResult::fail(ValidationErrorCode::InvalidStatus, "status",
                                      "vehicle status and active shipment disagree");
    }
    if (vehicles_.contains(vehicle.vehicleID)) {
        return ValidationResult::fail(ValidationErrorCode::DuplicateRecord, "vehicleID",
                                      "vehicle " + std::to_string(vehicle.vehicleID) + " already exists");
    }
    vehicles_.insert(vehicle.vehicleID, vehicle);
    return ValidationResult::ok();
}

const Vehicle* VehicleManager::findVehicle(int vehicleID) const {
    return vehicles_.search(vehicleID);
}

ValidationResult VehicleManager::assignShipment(int vehicleID, int shipmentID) {
    Vehicle* vehicle = vehicles_.search(vehicleID);
    if (vehicle == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownVehicle, "vehicleID",
                                      "vehicle " + std::to_string(vehicleID) + " does not exist");
    }
    if (!vehicle->isAvailable()) {
        return ValidationResult::fail(ValidationErrorCode::UnavailableVehicle, "vehicleID",
                                      "vehicle " + std::to_string(vehicleID) +
                                          " is not available (already serving shipment " +
                                          std::to_string(vehicle->activeShipmentID) + ")");
    }
    vehicle->status = VehicleStatus::Assigned;
    vehicle->activeShipmentID = shipmentID;
    return ValidationResult::ok();
}

ValidationResult VehicleManager::beginTransit(int vehicleID, int shipmentID) {
    Vehicle* vehicle = vehicles_.search(vehicleID);
    if (vehicle == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownVehicle, "vehicleID",
                                      "vehicle " + std::to_string(vehicleID) + " does not exist");
    }
    if (vehicle->status != VehicleStatus::Assigned || vehicle->activeShipmentID != shipmentID) {
        return ValidationResult::fail(ValidationErrorCode::InvalidStatus, "vehicleID",
                                      "vehicle is not assigned to shipment " + std::to_string(shipmentID));
    }
    vehicle->status = VehicleStatus::InTransit;
    return ValidationResult::ok();
}

ValidationResult VehicleManager::releaseVehicle(int vehicleID, int shipmentID) {
    Vehicle* vehicle = vehicles_.search(vehicleID);
    if (vehicle == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownVehicle, "vehicleID",
                                      "vehicle " + std::to_string(vehicleID) + " does not exist");
    }
    if (vehicle->activeShipmentID != shipmentID || vehicle->status == VehicleStatus::Available) {
        return ValidationResult::fail(ValidationErrorCode::InvalidStatus, "vehicleID",
                                      "vehicle is not serving shipment " + std::to_string(shipmentID));
    }
    vehicle->status = VehicleStatus::Available;
    vehicle->activeShipmentID = 0;
    return ValidationResult::ok();
}

ValidationResult VehicleManager::validateCapacity(int vehicleID, long long cargoWeight) const {
    const Vehicle* vehicle = vehicles_.search(vehicleID);
    if (vehicle == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownVehicle, "vehicleID",
                                      "vehicle " + std::to_string(vehicleID) + " does not exist");
    }
    return InputValidation::validateCargoWeight(cargoWeight, vehicle->capacity);
}

ValidationResult VehicleManager::consumeFuel(int vehicleID, long long fuelUnits) {
    ValidationResult check = InputValidation::validateNonNegative("fuelUnits", fuelUnits);
    if (!check.valid) return check;
    Vehicle* vehicle = vehicles_.search(vehicleID);
    if (vehicle == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownVehicle, "vehicleID",
                                      "vehicle " + std::to_string(vehicleID) + " does not exist");
    }
    if (vehicle->fuelUnits < fuelUnits) {
        return ValidationResult::fail(ValidationErrorCode::InsufficientFuel, "fuelUnits",
                                      "vehicle has " + std::to_string(vehicle->fuelUnits) +
                                          " fuel units, route needs " + std::to_string(fuelUnits));
    }
    vehicle->fuelUnits -= fuelUnits;
    return ValidationResult::ok();
}

ValidationResult VehicleManager::refuel(int vehicleID, long long fuelUnits) {
    ValidationResult check = InputValidation::validateNonNegative("fuelUnits", fuelUnits);
    if (!check.valid) return check;
    Vehicle* vehicle = vehicles_.search(vehicleID);
    if (vehicle == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownVehicle, "vehicleID",
                                      "vehicle " + std::to_string(vehicleID) + " does not exist");
    }
    long long total = 0;
    if (!InputValidation::checkedAdd(vehicle->fuelUnits, fuelUnits, total)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "fuelUnits",
                                      "fuel total overflows");
    }
    vehicle->fuelUnits = total;
    return ValidationResult::ok();
}
