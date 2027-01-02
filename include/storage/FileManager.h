#pragma once

// CSV persistence for shipments, cargo items, inventory, vehicles, market quotes and
// the transaction ledger (Eshal guide §2/§7/§8).
//
// Files (one header row each, comma-separated, text fields quoted when needed):
//   vehicles.csv, resources.csv, market_quotes.csv, shipments.csv,
//   shipment_items.csv, transactions.csv
//
// The column names below are PROVISIONAL: the exact schema is TBD until the upstream
// proposal/PRD (decision D9) is supplied. They are defined once here so they can be
// renamed in a single place after ratification.
//
// Serialization is deterministic: records are written sorted by their keys, so a
// saved state can be compared byte-for-byte after undo/redo or a reload.

#include <string>

#include "logistics/LogisticsState.h"
#include "logistics/ValidationResult.h"

class FileManager {
public:
    static constexpr const char* kVehiclesFile = "vehicles.csv";
    static constexpr const char* kResourcesFile = "resources.csv";
    static constexpr const char* kMarketFile = "market_quotes.csv";
    static constexpr const char* kShipmentsFile = "shipments.csv";
    static constexpr const char* kShipmentItemsFile = "shipment_items.csv";
    static constexpr const char* kTransactionsFile = "transactions.csv";

    // Token helpers (stable spelling used in CSV files).
    static std::string shipmentStatusToken(ShipmentStatus status);
    static ValidationResult parseShipmentStatus(const std::string& token, ShipmentStatus& out);
    static std::string vehicleStatusToken(VehicleStatus status);
    static ValidationResult parseVehicleStatus(const std::string& token, VehicleStatus& out);
    static std::string transactionTypeToken(TransactionType type);
    static ValidationResult parseTransactionType(const std::string& token, TransactionType& out);

    // Quotes a field when it contains a comma, quote or line break.
    static std::string csvEscape(const std::string& field);

    // Pure serialization (used by saveState and by tests for exact comparison).
    static std::string serializeVehicles(const VehicleManager& vehicles);
    static std::string serializeResources(const Inventory& inventory);
    static std::string serializeMarket(const Marketplace& market);
    static std::string serializeShipments(const ShipmentManager& shipments);
    static std::string serializeShipmentItems(const ShipmentManager& shipments);
    static std::string serializeTransactions(const TransactionManager& ledger);
    // All six files concatenated with "== <name> ==" separators.
    static std::string serializeState(const LogisticsState& state);

    // Writes all six files into `directory` (created if missing).
    static ValidationResult saveState(const std::string& directory, const LogisticsState& state);
    // Reads all six files from `directory` into `outState`, built with `world` for
    // planet validation. Nothing is written to `outState` unless every file is valid.
    static ValidationResult loadState(const std::string& directory, const IWorldLookup* world,
                                      LogisticsState& outState);
};
