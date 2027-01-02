#pragma once

// Vehicle registry and availability (Eshal guide §2/§3).
// Lifecycle: Available -> Assigned (shipment assigned) -> InTransit (dispatched)
//            -> Available (arrival or cancellation only).
// Vehicles are keyed by stable integer ID in a custom HashTable.

#include <cstddef>

#include "data_structures/HashTable.h"
#include "logistics/ValidationResult.h"
#include "models/Vehicle.h"

class VehicleManager {
public:
    VehicleManager() = default;

    ValidationResult addVehicle(const Vehicle& vehicle);
    // Restores a vehicle in any status (used by persistence); validates status consistency.
    ValidationResult restoreVehicle(const Vehicle& vehicle);
    const Vehicle* findVehicle(int vehicleID) const;

    ValidationResult assignShipment(int vehicleID, int shipmentID);
    ValidationResult beginTransit(int vehicleID, int shipmentID);
    // Only called on arrival or cancellation of the given shipment.
    ValidationResult releaseVehicle(int vehicleID, int shipmentID);

    ValidationResult validateCapacity(int vehicleID, long long cargoWeight) const;
    ValidationResult consumeFuel(int vehicleID, long long fuelUnits);
    ValidationResult refuel(int vehicleID, long long fuelUnits);

    std::size_t size() const noexcept { return vehicles_.size(); }
    void clear() noexcept { vehicles_.clear(); }

    template <typename Fn>
    void forEach(Fn fn) const {
        vehicles_.forEach([&fn](int, const Vehicle& vehicle) { fn(vehicle); });
    }

private:
    HashTable<int, Vehicle> vehicles_;
};
