#include "logistics/LogisticsService.h"

#include <climits>

#include "logistics/Economics.h"
#include "logistics/InputValidation.h"
#include "logistics/RouteContract.h"

namespace {

ValidationResult notFound(int shipmentID) {
    return ValidationResult::fail(ValidationErrorCode::NotFound, "shipmentID",
                                  "shipment S-" + std::to_string(shipmentID) + " does not exist");
}

ValidationResult invalidTransition(int shipmentID, const std::string& expectation) {
    return ValidationResult::fail(ValidationErrorCode::InvalidTransition, "status",
                                  "shipment S-" + std::to_string(shipmentID) + ": " + expectation);
}

}  // namespace

LogisticsService::LogisticsService(const IRouteProvider* routes, const IWorldLookup* world,
                                   IRelationshipSink* relationships)
    : routes_(routes), world_(world), relationships_(relationships), state_(world) {}

template <typename Command>
ValidationResult LogisticsService::runCommand(Command command) {
    LogisticsState before = state_;
    ValidationResult result = command();
    if (!result.valid) {
        state_ = before;  // atomic: a rejected command leaves no trace
        return result;
    }
    undoStack_.push(before);
    redoStack_.clear();
    return result;
}

ValidationResult LogisticsService::linkEntities(const EntityRef& from, const EntityRef& to,
                                                RelationshipType type) {
    // Without a relationship graph the links are simply not recorded; the shipment
    // module remains fully usable on its own.
    if (relationships_ == nullptr) return ValidationResult::ok();
    if (!relationships_->addRelationship(from, to, type)) {
        return ValidationResult::fail(ValidationErrorCode::NotConnected, "relationship",
                                      "relationship graph rejected the link");
    }
    return ValidationResult::ok();
}

ValidationResult LogisticsService::registerResource(const std::string& name, long long unitWeight,
                                                    long long bookUnitCost) {
    return runCommand([&]() { return state_.inventory.registerResource(name, unitWeight, bookUnitCost); });
}

ValidationResult LogisticsService::stockResource(const std::string& name, long long quantity) {
    return runCommand([&]() { return state_.inventory.addStock(name, quantity); });
}

ValidationResult LogisticsService::addVehicle(const Vehicle& vehicle) {
    return runCommand([&]() { return state_.vehicles.addVehicle(vehicle); });
}

ValidationResult LogisticsService::refuelVehicle(int vehicleID, long long fuelUnits) {
    return runCommand([&]() { return state_.vehicles.refuel(vehicleID, fuelUnits); });
}

ValidationResult LogisticsService::setMarketQuote(const MarketQuote& quote) {
    return runCommand([&]() { return state_.market.setQuote(quote); });
}

ValidationResult LogisticsService::createShipment(int shipmentID, int sourceID, int destinationID,
                                                  const DoublyLinkedList<CargoRequest>& cargo,
                                                  OptimizationMode mode) {
    return runCommand([&]() -> ValidationResult {
        ValidationResult check = state_.shipments.validateNewShipment(shipmentID, sourceID, destinationID);
        if (!check.valid) return check;
        if (cargo.empty()) {
            return ValidationResult::fail(ValidationErrorCode::EmptyCargo, "cargo",
                                          "a shipment must carry at least one cargo item");
        }
        if (routes_ == nullptr) {
            return ValidationResult::fail(ValidationErrorCode::NotConnected, "routing",
                                          "routing module is not connected");
        }

        RouteResult route = routes_->findRoute(sourceID, destinationID, mode);
        check = RouteContract::validate(route, sourceID, destinationID);
        if (!check.valid) return check;

        Shipment shipment;
        shipment.shipmentID = shipmentID;
        shipment.sourceID = sourceID;
        shipment.destinationID = destinationID;
        shipment.status = ShipmentStatus::Created;
        shipment.plannedRouteVersion = route.networkVersion;
        shipment.actualRouteVersion = route.networkVersion;
        for (int i = 0; i < route.pathLength; ++i) shipment.plannedRoute.pushBack(route.path[i]);
        shipment.plannedTravelMinutes = static_cast<int>(route.totalTimeMinutes);
        shipment.plannedFuelUnits = route.totalFuel;

        bool cargoOk = true;
        cargo.traverseForward([&](const CargoRequest& request) {
            if (!cargoOk) return;
            if (state_.inventory.findResource(request.resourceName) == nullptr) {
                check = ValidationResult::fail(ValidationErrorCode::UnknownResource, "resourceName",
                                               "resource '" + request.resourceName + "' is not registered");
                cargoOk = false;
                return;
            }
            const MarketQuote* quote = state_.market.findQuote(destinationID, request.resourceName);
            if (quote == nullptr) {
                check = ValidationResult::fail(ValidationErrorCode::MissingQuote, "marketUnitValue",
                                               "no market quote for '" + request.resourceName +
                                                   "' at destination planet " + std::to_string(destinationID));
                cargoOk = false;
                return;
            }
            CargoItem item;
            check = state_.inventory.allocate(request.resourceName, request.quantity, quote->sellPrice, item);
            if (!check.valid) {
                cargoOk = false;
                return;
            }
            shipment.cargoItems.pushBack(item);
        });
        if (!cargoOk) return check;

        FinancialSummary summary;
        check = Economics::summarize(shipment.cargoItems, route.totalCost, 0, summary);
        if (!check.valid) return check;
        shipment.purchaseCost = summary.purchaseCost;
        shipment.sellingRevenue = summary.sellingRevenue;
        shipment.transportCost = summary.transportCost;
        shipment.actualRouteCost = summary.transportCost;
        shipment.otherExpenses = summary.otherExpenses;
        shipment.grossProfit = summary.grossProfit;
        shipment.netProfit = summary.netProfit;
        shipment.profitMargin = summary.profitMargin;
        shipment.expectedNetProfit = summary.netProfit;

        return state_.shipments.createShipment(shipment);
    });
}

ValidationResult LogisticsService::assignVehicle(int shipmentID, int vehicleID) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        if (!ShipmentManager::canTransition(shipment->status, ShipmentStatus::Assigned)) {
            return invalidTransition(shipmentID, "only Created shipments can receive a vehicle");
        }
        long long cargoWeight = 0;
        ValidationResult check = Economics::cargoWeight(shipment->cargoItems, cargoWeight);
        if (!check.valid) return check;
        check = state_.vehicles.validateCapacity(vehicleID, cargoWeight);
        if (!check.valid) return check;
        check = state_.vehicles.assignShipment(vehicleID, shipmentID);
        if (!check.valid) return check;
        check = state_.shipments.assignVehicle(shipmentID, vehicleID);
        if (!check.valid) return check;
        return linkEntities(EntityRef{EntityType::Shipment, shipmentID},
                            EntityRef{EntityType::Vehicle, vehicleID}, RelationshipType::ASSIGNED_TO);
    });
}

ValidationResult LogisticsService::dispatchShipment(int shipmentID, int timeMinutes) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        if (!ShipmentManager::canTransition(shipment->status, ShipmentStatus::Dispatched)) {
            return invalidTransition(shipmentID, "only Assigned shipments can be dispatched");
        }
        const int vehicleID = shipment->vehicleID;
        const long long fuelNeeded = shipment->plannedFuelUnits;
        const DoublyLinkedList<int> plannedRoute = shipment->plannedRoute;
        const int routeVersion = shipment->plannedRouteVersion;
        const long long purchaseCost = shipment->purchaseCost;
        const long long transportCost = shipment->transportCost;

        ValidationResult check = state_.shipments.dispatch(shipmentID, timeMinutes);
        if (!check.valid) return check;
        check = state_.vehicles.consumeFuel(vehicleID, fuelNeeded);
        if (!check.valid) return check;
        check = state_.vehicles.beginTransit(vehicleID, shipmentID);
        if (!check.valid) return check;

        const Shipment* dispatched = state_.shipments.findShipment(shipmentID);
        check = state_.shipments.setActualRoute(shipmentID, plannedRoute, routeVersion,
                                                dispatched->expectedArrivalTimeMinutes);
        if (!check.valid) return check;

        int ignoredID = 0;
        check = state_.ledger.record(TransactionType::Purchase, shipmentID, purchaseCost, timeMinutes,
                                     "cargo purchase at origin", ignoredID);
        if (!check.valid) return check;
        check = state_.ledger.record(TransactionType::TransportExpense, shipmentID, transportCost,
                                     timeMinutes, "planned route transport cost", ignoredID);
        if (!check.valid) return check;

        return linkEntities(EntityRef{EntityType::Shipment, shipmentID},
                            EntityRef{EntityType::Planet, dispatched->sourceID},
                            RelationshipType::ORIGINATED_AT);
    });
}

ValidationResult LogisticsService::markInTransit(int shipmentID) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        if (!ShipmentManager::canTransition(shipment->status, ShipmentStatus::InTransit)) {
            return invalidTransition(shipmentID, "only Dispatched shipments can enter transit");
        }
        return state_.shipments.transition(shipmentID, ShipmentStatus::InTransit);
    });
}

ValidationResult LogisticsService::markArrived(int shipmentID, int timeMinutes) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        const int vehicleID = shipment->vehicleID;
        ValidationResult check = state_.shipments.markArrived(shipmentID, timeMinutes);
        if (!check.valid) return check;
        // The vehicle is released only on arrival (or cancellation).
        return state_.vehicles.releaseVehicle(vehicleID, shipmentID);
    });
}

ValidationResult LogisticsService::markDelivered(int shipmentID) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        if (!ShipmentManager::canTransition(shipment->status, ShipmentStatus::Delivered)) {
            return invalidTransition(shipmentID, "only Arrived shipments can be delivered");
        }
        const long long revenue = shipment->sellingRevenue;
        const int arrivalTime = shipment->arrivalTimeMinutes;
        bool consumed = true;
        ValidationResult check = ValidationResult::ok();
        shipment->cargoItems.traverseForward([&](const CargoItem& item) {
            if (!consumed) return;
            check = state_.inventory.consumeAllocation(item);
            if (!check.valid) consumed = false;
        });
        if (!consumed) return check;
        check = state_.shipments.transition(shipmentID, ShipmentStatus::Delivered);
        if (!check.valid) return check;
        int ignoredID = 0;
        return state_.ledger.record(TransactionType::Sale, shipmentID, revenue, arrivalTime,
                                    "cargo sold at destination", ignoredID);
    });
}

ValidationResult LogisticsService::cancelShipment(int shipmentID) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        if (!ShipmentManager::canTransition(shipment->status, ShipmentStatus::Cancelled)) {
            return invalidTransition(shipmentID, "only Created or Assigned shipments can be cancelled");
        }
        const bool hasVehicle = shipment->vehicleID != 0;
        const int vehicleID = shipment->vehicleID;
        bool released = true;
        ValidationResult check = ValidationResult::ok();
        shipment->cargoItems.traverseForward([&](const CargoItem& item) {
            if (!released) return;
            check = state_.inventory.releaseAllocation(item);
            if (!check.valid) released = false;
        });
        if (!released) return check;
        if (hasVehicle) {
            check = state_.vehicles.releaseVehicle(vehicleID, shipmentID);
            if (!check.valid) return check;
        }
        return state_.shipments.transition(shipmentID, ShipmentStatus::Cancelled);
    });
}

ValidationResult LogisticsService::deleteShipment(int shipmentID) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        if (shipment->status == ShipmentStatus::Created) {
            bool released = true;
            ValidationResult check = ValidationResult::ok();
            shipment->cargoItems.traverseForward([&](const CargoItem& item) {
                if (!released) return;
                check = state_.inventory.releaseAllocation(item);
                if (!check.valid) released = false;
            });
            if (!released) return check;
        }
        return state_.shipments.removeShipment(shipmentID);
    });
}

ValidationResult LogisticsService::rerouteShipment(int shipmentID, int currentPlanetID,
                                                   OptimizationMode mode, int timeMinutes) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        if (shipment->status != ShipmentStatus::Dispatched && shipment->status != ShipmentStatus::InTransit) {
            return invalidTransition(shipmentID, "only dispatched or in-transit shipments can be rerouted");
        }
        ValidationResult check = InputValidation::validatePositiveID("currentPlanetID", currentPlanetID);
        if (!check.valid) return check;
        if (world_ == nullptr || !world_->planetExists(currentPlanetID)) {
            return ValidationResult::fail(ValidationErrorCode::UnknownPlanet, "currentPlanetID",
                                          "planet " + std::to_string(currentPlanetID) + " is not known");
        }
        check = InputValidation::validateTimeMinutes("timeMinutes", timeMinutes);
        if (!check.valid) return check;
        if (routes_ == nullptr) {
            return ValidationResult::fail(ValidationErrorCode::NotConnected, "routing",
                                          "routing module is not connected");
        }

        const int destinationID = shipment->destinationID;
        // Baseline for the incremental expense is the route the shipment is
        // actually on right now (updated by every previous reroute), not the
        // originally planned route.
        const long long previousRouteCost = shipment->actualRouteCost;
        const long long previousOtherExpenses = shipment->otherExpenses;

        RouteResult route = routes_->findRoute(currentPlanetID, destinationID, mode);
        check = RouteContract::validate(route, currentPlanetID, destinationID, "currentPlanetID",
                                        "destinationID");
        if (!check.valid) return check;

        long long expense = 0;
        check = Economics::additionalRouteExpense(route.totalCost, previousRouteCost, expense);
        if (!check.valid) return check;

        // Accumulated route delta: positive = extra cost, negative = genuine saving.
        long long accumulatedExpense = 0;
        if (!InputValidation::checkedAdd(previousOtherExpenses, expense, accumulatedExpense)) {
            return ValidationResult::fail(ValidationErrorCode::Overflow, "otherExpenses",
                                          "accumulated reroute expenses overflow");
        }

        // Checked long long arithmetic before narrowing to int; the sum must stay
        // in [0, INT_MAX] or the reroute is rejected before any state changes.
        long long expectedArrival = 0;
        if (!InputValidation::checkedAdd(static_cast<long long>(timeMinutes), route.totalTimeMinutes,
                                         expectedArrival)) {
            return ValidationResult::fail(ValidationErrorCode::Overflow, "expectedArrivalTimeMinutes",
                                          "expected arrival time overflows");
        }
        if (expectedArrival < 0 || expectedArrival > INT_MAX) {
            return ValidationResult::fail(ValidationErrorCode::InvalidTime, "expectedArrivalTimeMinutes",
                                          "expected arrival time must be between 0 and INT_MAX minutes");
        }

        // Build the replacement financials before mutating anything, so a rejected
        // reroute leaves shipment state and undo/redo history untouched.
        FinancialSummary summary;
        check = Economics::summarize(shipment->cargoItems, shipment->transportCost, accumulatedExpense, summary);
        if (!check.valid) return check;

        DoublyLinkedList<int> newRoute;
        for (int i = 0; i < route.pathLength; ++i) newRoute.pushBack(route.path[i]);

        // Pre-check the ledger so an exhausted ID space does not fail mid-command.
        if (!state_.ledger.canRecord()) {
            return ValidationResult::fail(ValidationErrorCode::Overflow, "transactionID",
                                          "no transaction ID remains: the ledger already holds the "
                                          "maximum transaction ID (INT_MAX)");
        }

        check = state_.shipments.setActualRoute(shipmentID, newRoute, route.networkVersion,
                                                static_cast<int>(expectedArrival));
        if (!check.valid) return check;

        Shipment* updated = state_.shipments.findShipment(shipmentID);
        updated->actualRouteCost = route.totalCost;
        check = state_.shipments.setFinancials(shipmentID, summary);
        if (!check.valid) return check;

        if (expense != 0) {
            int ignoredID = 0;
            check = state_.ledger.record(TransactionType::RerouteExpense, shipmentID, expense, timeMinutes,
                                         "reroute from planet " + std::to_string(currentPlanetID), ignoredID);
            if (!check.valid) return check;
        }
        return ValidationResult::ok();
    });
}

ValidationResult LogisticsService::refreshFinancials(int shipmentID) {
    return runCommand([&]() -> ValidationResult {
        const Shipment* shipment = state_.shipments.findShipment(shipmentID);
        if (shipment == nullptr) return notFound(shipmentID);
        FinancialSummary summary;
        ValidationResult check = Economics::summarize(shipment->cargoItems, shipment->transportCost,
                                                      shipment->otherExpenses, summary);
        if (!check.valid) return check;
        return state_.shipments.setFinancials(shipmentID, summary);
    });
}

ValidationResult LogisticsService::undo() {
    if (undoStack_.isEmpty()) {
        return ValidationResult::fail(ValidationErrorCode::NotFound, "history", "nothing to undo");
    }
    LogisticsState previous;
    undoStack_.pop(previous);
    redoStack_.push(state_);
    state_ = previous;
    return ValidationResult::ok();
}

ValidationResult LogisticsService::redo() {
    if (redoStack_.isEmpty()) {
        return ValidationResult::fail(ValidationErrorCode::NotFound, "history", "nothing to redo");
    }
    LogisticsState next;
    redoStack_.pop(next);
    undoStack_.push(state_);
    state_ = next;
    return ValidationResult::ok();
}

ValidationResult LogisticsService::recommendTrades(const std::string& resourceName, long long quantity,
                                                   long long vehicleCapacity, OptimizationMode mode,
                                                   int topK,
                                                   DoublyLinkedList<TradeRecommendation>& outRanked) const {
    TradeOptimizer optimizer(routes_, &state_.market, &state_.inventory);
    return optimizer.recommend(resourceName, quantity, vehicleCapacity, mode, topK, outRanked);
}

ValidationResult LogisticsService::replaceState(const LogisticsState& next) {
    state_ = next;
    undoStack_.clear();
    redoStack_.clear();
    return ValidationResult::ok();
}
