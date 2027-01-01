#pragma once

// Shipment records, identity and lifecycle (Eshal guide §2/§3).
//
// Lifecycle (enforced by canTransition):
//   Created -> Assigned -> Dispatched -> InTransit -> Arrived -> Delivered
//   Created | Assigned -> Cancelled         (cancellation is allowed only before dispatch)
// Delivered and Cancelled are terminal.
//
// This class owns shipment records only. Cross-module work (route lookup, cargo
// allocation, vehicle assignment) is orchestrated by LogisticsService.

#include <cstddef>

#include "data_structures/DoublyLinkedList.h"
#include "data_structures/HashTable.h"
#include "logistics/Economics.h"
#include "logistics/ValidationResult.h"
#include "models/Shipment.h"

class IWorldLookup;

class ShipmentManager {
public:
    explicit ShipmentManager(const IWorldLookup* world = nullptr) : world_(world) {}

    // Checks ID, duplicate and planet rules without inserting anything.
    ValidationResult validateNewShipment(int shipmentID, int sourceID, int destinationID) const;

    // Inserts a shipment in Created status. Validates identity and planets.
    ValidationResult createShipment(const Shipment& shipment);

    // Restores a shipment read from storage in any lifecycle status. Validates
    // identity, planets and vehicle/status consistency.
    ValidationResult restoreShipment(const Shipment& shipment);

    // Removes a shipment that was never dispatched (Created or Cancelled only).
    ValidationResult removeShipment(int shipmentID);

    Shipment* findShipment(int shipmentID);
    const Shipment* findShipment(int shipmentID) const;

    static bool canTransition(ShipmentStatus from, ShipmentStatus to);
    ValidationResult transition(int shipmentID, ShipmentStatus to);

    ValidationResult assignVehicle(int shipmentID, int vehicleID);
    ValidationResult dispatch(int shipmentID, int dispatchTimeMinutes);
    ValidationResult markArrived(int shipmentID, int arrivalTimeMinutes);
    ValidationResult setActualRoute(int shipmentID, const DoublyLinkedList<int>& route,
                                    int routeVersion, int expectedArrivalTimeMinutes);
    ValidationResult setFinancials(int shipmentID, const FinancialSummary& summary);

    // Sorted ascending by shipment ID.
    DoublyLinkedList<int> activeShipmentIDs() const;     // non-terminal statuses
    DoublyLinkedList<int> historyShipmentIDs() const;    // Arrived, Delivered, Cancelled
    // Dispatched or InTransit shipments whose expected arrival is before `nowMinutes`.
    DoublyLinkedList<int> delayedShipmentIDs(int nowMinutes) const;
    DoublyLinkedList<int> allShipmentIDs() const;

    std::size_t size() const noexcept { return shipments_.size(); }
    void clear() noexcept { shipments_.clear(); }

    template <typename Fn>
    void forEach(Fn fn) const {
        shipments_.forEach([&fn](int, const Shipment& shipment) { fn(shipment); });
    }

private:
    DoublyLinkedList<int> collectIDs(bool (*predicate)(const Shipment&, int), int argument) const;

    const IWorldLookup* world_;
    HashTable<int, Shipment> shipments_;
};
