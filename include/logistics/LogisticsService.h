#pragma once

// Application-facing shipment, cargo and economics operations (Eshal guide §2/§3).
//
// Every mutating command is atomic: a failed command restores the previous state
// exactly and does not create an undo entry. A successful command pushes a snapshot
// onto the undo stack and clears the redo stack. Undo/redo restore snapshots
// exactly; tracking history owned by Momna's module is never touched here.

#include <string>

#include "data_structures/DoublyLinkedList.h"
#include "data_structures/Stack.h"
#include "logistics/IntegrationSeams.h"
#include "logistics/LogisticsState.h"
#include "logistics/TradeOptimizer.h"
#include "logistics/ValidationResult.h"
#include "models/Vehicle.h"

struct CargoRequest {
    std::string resourceName;
    long long quantity = 0;
};

class LogisticsService {
public:
    // `routes` and `world` are required for shipment operations; `relationships`
    // is optional. Pointers are not owned.
    LogisticsService(const IRouteProvider* routes, const IWorldLookup* world,
                     IRelationshipSink* relationships = nullptr);

    // Master data (undoable).
    ValidationResult registerResource(const std::string& name, long long unitWeight,
                                      long long bookUnitCost);
    ValidationResult stockResource(const std::string& name, long long quantity);
    ValidationResult addVehicle(const Vehicle& vehicle);
    ValidationResult refuelVehicle(int vehicleID, long long fuelUnits);
    ValidationResult setMarketQuote(const MarketQuote& quote);

    // Shipment lifecycle (undoable).
    ValidationResult createShipment(int shipmentID, int sourceID, int destinationID,
                                    const DoublyLinkedList<CargoRequest>& cargo,
                                    OptimizationMode mode);
    ValidationResult assignVehicle(int shipmentID, int vehicleID);
    ValidationResult dispatchShipment(int shipmentID, int timeMinutes);
    ValidationResult markInTransit(int shipmentID);
    ValidationResult markArrived(int shipmentID, int timeMinutes);
    ValidationResult markDelivered(int shipmentID);
    ValidationResult cancelShipment(int shipmentID);
    ValidationResult deleteShipment(int shipmentID);
    // Re-plans an in-progress shipment from `currentPlanetID` to its destination.
    ValidationResult rerouteShipment(int shipmentID, int currentPlanetID, OptimizationMode mode,
                                     int timeMinutes);

    // History.
    ValidationResult undo();
    ValidationResult redo();
    bool canUndo() const noexcept { return !undoStack_.isEmpty(); }
    bool canRedo() const noexcept { return !redoStack_.isEmpty(); }

    // Read-only recommendation (not undoable).
    ValidationResult recommendTrades(const std::string& resourceName, long long quantity,
                                     long long vehicleCapacity, OptimizationMode mode, int topK,
                                     DoublyLinkedList<TradeRecommendation>& outRanked) const;

    // Recomputes and stores financial totals for a shipment.
    ValidationResult refreshFinancials(int shipmentID);

    const LogisticsState& state() const noexcept { return state_; }
    // Replaces the whole state (used by persistence) and clears undo/redo history.
    ValidationResult replaceState(const LogisticsState& next);

private:
    template <typename Command>
    ValidationResult runCommand(Command command);

    ValidationResult linkEntities(const EntityRef& from, const EntityRef& to, RelationshipType type);

    const IRouteProvider* routes_;
    const IWorldLookup* world_;
    IRelationshipSink* relationships_;
    LogisticsState state_;
    Stack<LogisticsState> undoStack_;
    Stack<LogisticsState> redoStack_;
};
