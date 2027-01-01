#pragma once

// Vehicle record (Eshal Ayub's module).
// Lifecycle: Available -> Assigned -> InTransit -> Available
// A vehicle has at most one active shipment; it is released only when arrival
// or cancellation has been recorded (Eshal guide §3).

enum class VehicleStatus { Available, Assigned, InTransit };

struct Vehicle {
    int vehicleID = 0;          // stable ID, e.g. V-05 -> 5
    int capacity = 0;           // maximum cargo weight, e.g. 400
    long long fuelUnits = 0;    // current fuel units (non-negative)
    VehicleStatus status = VehicleStatus::Available;
    int activeShipmentID = 0;   // 0 when no active shipment

    bool isAvailable() const {
        return status == VehicleStatus::Available && activeShipmentID == 0;
    }
};
