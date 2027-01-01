#include "logistics/ShipmentManager.h"

#include <string>

#include "logistics/IntegrationSeams.h"
#include "logistics/InputValidation.h"

namespace {

bool isActiveStatus(const Shipment& shipment, int) {
    return !isTerminalShipmentStatus(shipment.status);
}

bool isHistoryStatus(const Shipment& shipment, int) {
    return shipment.status == ShipmentStatus::Arrived || shipment.status == ShipmentStatus::Delivered ||
           shipment.status == ShipmentStatus::Cancelled;
}

bool isDelayed(const Shipment& shipment, int nowMinutes) {
    return (shipment.status == ShipmentStatus::Dispatched ||
            shipment.status == ShipmentStatus::InTransit) &&
           shipment.expectedArrivalTimeMinutes < nowMinutes;
}

bool matchAll(const Shipment&, int) { return true; }

ValidationResult unknownShipment(int shipmentID) {
    return ValidationResult::fail(ValidationErrorCode::NotFound, "shipmentID",
                                  "shipment S-" + std::to_string(shipmentID) + " does not exist");
}

}  // namespace

ValidationResult ShipmentManager::validateNewShipment(int shipmentID, int sourceID,
                                                      int destinationID) const {
    ValidationResult check = InputValidation::validatePositiveID("shipmentID", shipmentID);
    if (!check.valid) {
        return ValidationResult::fail(ValidationErrorCode::InvalidShipmentID, "shipmentID",
                                      "shipment ID must be a positive integer");
    }
    if (shipments_.contains(shipmentID)) {
        return ValidationResult::fail(ValidationErrorCode::DuplicateShipmentID, "shipmentID",
                                      "shipment S-" + std::to_string(shipmentID) + " already exists");
    }
    if (world_ == nullptr || !world_->planetExists(sourceID)) {
        return ValidationResult::fail(ValidationErrorCode::UnknownPlanet, "sourceID",
                                      "source planet " + std::to_string(sourceID) + " is not known");
    }
    if (world_ == nullptr || !world_->planetExists(destinationID)) {
        return ValidationResult::fail(ValidationErrorCode::UnknownPlanet, "destinationID",
                                      "destination planet " + std::to_string(destinationID) +
                                          " is not known");
    }
    if (sourceID == destinationID) {
        return ValidationResult::fail(ValidationErrorCode::InvalidRoute, "destinationID",
                                      "source and destination must differ");
    }
    return ValidationResult::ok();
}

ValidationResult ShipmentManager::createShipment(const Shipment& shipment) {
    if (shipment.status != ShipmentStatus::Created || shipment.vehicleID != 0) {
        return ValidationResult::fail(ValidationErrorCode::InvalidStatus, "status",
                                      "a new shipment must be Created without a vehicle");
    }
    ValidationResult check = validateNewShipment(shipment.shipmentID, shipment.sourceID,
                                                 shipment.destinationID);
    if (!check.valid) return check;
    shipments_.insert(shipment.shipmentID, shipment);
    return ValidationResult::ok();
}

ValidationResult ShipmentManager::restoreShipment(const Shipment& shipment) {
    ValidationResult check = validateNewShipment(shipment.shipmentID, shipment.sourceID,
                                                 shipment.destinationID);
    if (!check.valid) return check;
    bool hasVehicle = shipment.vehicleID != 0;
    bool needsVehicle = shipment.status != ShipmentStatus::Created &&
                        shipment.status != ShipmentStatus::Cancelled;
    if (hasVehicle && shipment.status == ShipmentStatus::Created) {
        return ValidationResult::fail(ValidationErrorCode::InvalidStatus, "vehicleID",
                                      "a Created shipment cannot reference a vehicle");
    }
    if (!hasVehicle && needsVehicle) {
        return ValidationResult::fail(ValidationErrorCode::InvalidStatus, "vehicleID",
                                      "shipment S-" + std::to_string(shipment.shipmentID) +
                                          " must reference a vehicle in its current status");
    }
    check = InputValidation::validateTimeMinutes("dispatchTimeMinutes", shipment.dispatchTimeMinutes);
    if (!check.valid) return check;
    check = InputValidation::validateTimeMinutes("arrivalTimeMinutes", shipment.arrivalTimeMinutes);
    if (!check.valid) return check;
    check = InputValidation::validateTimeMinutes("expectedArrivalTimeMinutes",
                                                 shipment.expectedArrivalTimeMinutes);
    if (!check.valid) return check;
    shipments_.insert(shipment.shipmentID, shipment);
    return ValidationResult::ok();
}

ValidationResult ShipmentManager::removeShipment(int shipmentID) {
    Shipment* shipment = shipments_.search(shipmentID);
    if (shipment == nullptr) return unknownShipment(shipmentID);
    if (shipment->status != ShipmentStatus::Created && shipment->status != ShipmentStatus::Cancelled) {
        return ValidationResult::fail(ValidationErrorCode::InvalidTransition, "status",
                                      "only Created or Cancelled shipments can be deleted; "
                                      "dispatched and completed shipments are history");
    }
    shipments_.remove(shipmentID);
    return ValidationResult::ok();
}

Shipment* ShipmentManager::findShipment(int shipmentID) { return shipments_.search(shipmentID); }

const Shipment* ShipmentManager::findShipment(int shipmentID) const {
    return shipments_.search(shipmentID);
}

bool ShipmentManager::canTransition(ShipmentStatus from, ShipmentStatus to) {
    switch (from) {
        case ShipmentStatus::Created:
            return to == ShipmentStatus::Assigned || to == ShipmentStatus::Cancelled;
        case ShipmentStatus::Assigned:
            return to == ShipmentStatus::Dispatched || to == ShipmentStatus::Cancelled;
        case ShipmentStatus::Dispatched:
            return to == ShipmentStatus::InTransit;
        case ShipmentStatus::InTransit:
            return to == ShipmentStatus::Arrived;
        case ShipmentStatus::Arrived:
            return to == ShipmentStatus::Delivered;
        case ShipmentStatus::Delivered:
        case ShipmentStatus::Cancelled:
            return false;
    }
    return false;
}

ValidationResult ShipmentManager::transition(int shipmentID, ShipmentStatus to) {
    Shipment* shipment = shipments_.search(shipmentID);
    if (shipment == nullptr) return unknownShipment(shipmentID);
    if (!canTransition(shipment->status, to)) {
        return ValidationResult::fail(ValidationErrorCode::InvalidTransition, "status",
                                      "shipment S-" + std::to_string(shipmentID) +
                                          " cannot move to the requested status from its current status");
    }
    shipment->status = to;
    return ValidationResult::ok();
}

ValidationResult ShipmentManager::assignVehicle(int shipmentID, int vehicleID) {
    Shipment* shipment = shipments_.search(shipmentID);
    if (shipment == nullptr) return unknownShipment(shipmentID);
    ValidationResult check = InputValidation::validatePositiveID("vehicleID", vehicleID);
    if (!check.valid) return check;
    if (!canTransition(shipment->status, ShipmentStatus::Assigned)) {
        return ValidationResult::fail(ValidationErrorCode::InvalidTransition, "status",
                                      "only Created shipments can receive a vehicle");
    }
    shipment->vehicleID = vehicleID;
    shipment->status = ShipmentStatus::Assigned;
    return ValidationResult::ok();
}

ValidationResult ShipmentManager::dispatch(int shipmentID, int dispatchTimeMinutes) {
    Shipment* shipment = shipments_.search(shipmentID);
    if (shipment == nullptr) return unknownShipment(shipmentID);
    ValidationResult check = InputValidation::validateTimeMinutes("dispatchTimeMinutes", dispatchTimeMinutes);
    if (!check.valid) return check;
    if (!canTransition(shipment->status, ShipmentStatus::Dispatched)) {
        return ValidationResult::fail(ValidationErrorCode::InvalidTransition, "status",
                                      "only Assigned shipments can be dispatched");
    }
    long long expected = static_cast<long long>(dispatchTimeMinutes) + shipment->plannedTravelMinutes;
    if (expected > 2147483647LL) {
        return ValidationResult::fail(ValidationErrorCode::InvalidTime, "expectedArrivalTimeMinutes",
                                      "expected arrival overflows");
    }
    shipment->status = ShipmentStatus::Dispatched;
    shipment->dispatchTimeMinutes = dispatchTimeMinutes;
    shipment->expectedArrivalTimeMinutes = static_cast<int>(expected);
    return ValidationResult::ok();
}

ValidationResult ShipmentManager::markArrived(int shipmentID, int arrivalTimeMinutes) {
    Shipment* shipment = shipments_.search(shipmentID);
    if (shipment == nullptr) return unknownShipment(shipmentID);
    ValidationResult check = InputValidation::validateTimeMinutes("arrivalTimeMinutes", arrivalTimeMinutes);
    if (!check.valid) return check;
    if (!canTransition(shipment->status, ShipmentStatus::Arrived)) {
        return ValidationResult::fail(ValidationErrorCode::InvalidTransition, "status",
                                      "only InTransit shipments can arrive");
    }
    if (arrivalTimeMinutes < shipment->dispatchTimeMinutes) {
        return ValidationResult::fail(ValidationErrorCode::InvalidTime, "arrivalTimeMinutes",
                                      "arrival cannot precede dispatch");
    }
    shipment->status = ShipmentStatus::Arrived;
    shipment->arrivalTimeMinutes = arrivalTimeMinutes;
    return ValidationResult::ok();
}

ValidationResult ShipmentManager::setActualRoute(int shipmentID, const DoublyLinkedList<int>& route,
                                                 int routeVersion, int expectedArrivalTimeMinutes) {
    Shipment* shipment = shipments_.search(shipmentID);
    if (shipment == nullptr) return unknownShipment(shipmentID);
    ValidationResult check = InputValidation::validateTimeMinutes("expectedArrivalTimeMinutes",
                                                                  expectedArrivalTimeMinutes);
    if (!check.valid) return check;
    if (route.empty()) {
        return ValidationResult::fail(ValidationErrorCode::RouteUnavailable, "route",
                                      "actual route must contain at least one planet");
    }
    shipment->actualRoute = route;
    shipment->actualRouteVersion = routeVersion;
    shipment->expectedArrivalTimeMinutes = expectedArrivalTimeMinutes;
    return ValidationResult::ok();
}

ValidationResult ShipmentManager::setFinancials(int shipmentID, const FinancialSummary& summary) {
    Shipment* shipment = shipments_.search(shipmentID);
    if (shipment == nullptr) return unknownShipment(shipmentID);
    shipment->purchaseCost = summary.purchaseCost;
    shipment->sellingRevenue = summary.sellingRevenue;
    shipment->transportCost = summary.transportCost;
    shipment->otherExpenses = summary.otherExpenses;
    shipment->grossProfit = summary.grossProfit;
    shipment->netProfit = summary.netProfit;
    shipment->profitMargin = summary.profitMargin;
    return ValidationResult::ok();
}

DoublyLinkedList<int> ShipmentManager::collectIDs(bool (*predicate)(const Shipment&, int),
                                                  int argument) const {
    // Sorted insertion keeps output deterministic regardless of hash-table order.
    DoublyLinkedList<int> sorted;
    shipments_.forEach([&](int id, const Shipment& shipment) {
        if (!predicate(shipment, argument)) return;
        std::size_t index = 0;
        while (index < sorted.size() && *sorted.at(index) < id) ++index;
        sorted.insertAt(index, id);
    });
    return sorted;
}

DoublyLinkedList<int> ShipmentManager::activeShipmentIDs() const {
    return collectIDs(isActiveStatus, 0);
}

DoublyLinkedList<int> ShipmentManager::historyShipmentIDs() const {
    return collectIDs(isHistoryStatus, 0);
}

DoublyLinkedList<int> ShipmentManager::delayedShipmentIDs(int nowMinutes) const {
    return collectIDs(isDelayed, nowMinutes);
}

DoublyLinkedList<int> ShipmentManager::allShipmentIDs() const {
    return collectIDs(matchAll, 0);
}
