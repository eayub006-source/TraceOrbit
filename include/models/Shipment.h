#pragma once

// Shipment record (Eshal Ayub's module).
// Uses stable integer IDs only — no raw pointers to records owned by other
// modules. Cargo line items and the actual traversed route are stored with the
// shipment using the custom DoublyLinkedList.

#include "data_structures/DoublyLinkedList.h"
#include "models/CargoItem.h"

// Status vocabulary aligned with Momna's invalid-sequence rule
// (Created -> Assigned -> Dispatched -> InTransit -> Arrived/Delivered,
// plus Cancelled). Final token set is subject to Stage 2 interface freeze (D8).
enum class ShipmentStatus {
    Created,
    Assigned,
    Dispatched,
    InTransit,
    Arrived,
    Delivered,
    Cancelled
};

inline bool isTerminalShipmentStatus(ShipmentStatus status) {
    return status == ShipmentStatus::Delivered || status == ShipmentStatus::Cancelled;
}

struct Shipment {
    int shipmentID = 0;
    int sourceID = 0;
    int destinationID = 0;
    int vehicleID = 0;                  // 0 while unassigned
    ShipmentStatus status = ShipmentStatus::Created;

    int dispatchTimeMinutes = 0;        // 0 before dispatch
    int arrivalTimeMinutes = 0;         // 0 before arrival
    int expectedArrivalTimeMinutes = 0; // dispatchTime + planned travel time
    int plannedTravelMinutes = 0;       // from the routing result at creation
    long long plannedFuelUnits = 0;     // from the routing result at creation

    int plannedRouteVersion = 0;
    int actualRouteVersion = 0;

    DoublyLinkedList<int> plannedRoute;      // planet IDs of the planned path
    DoublyLinkedList<int> actualRoute;       // planet IDs actually traversed
    DoublyLinkedList<CargoItem> cargoItems;  // cargo line items

    // Historical financial snapshot (credits).
    long long purchaseCost = 0;
    long long sellingRevenue = 0;
    long long transportCost = 0;        // planned route cost captured at creation (immutable)
    long long actualRouteCost = 0;      // cost of the route currently in use (updated on reroute)
    long long otherExpenses = 0;        // accumulated route-related expense from reroutes
    long long grossProfit = 0;
    long long netProfit = 0;
    long long expectedNetProfit = 0;    // immutable forecast captured at dispatch
    double profitMargin = 0.0;          // percent; 0 when sellingRevenue == 0
};
