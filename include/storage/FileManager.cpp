#include "storage/FileManager.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

#include "logistics/Economics.h"
#include "logistics/InputValidation.h"

namespace {

namespace fs = std::filesystem;

const char* const kVehiclesHeader = "vehicle_id,capacity,fuel_units,status,active_shipment_id";
const char* const kResourcesHeader = "resource_name,unit_weight,book_unit_cost,stock_quantity,reserved_quantity";
const char* const kMarketHeader = "planet_id,resource_name,buy_price,sell_price";
const char* const kShipmentsHeader =
    "shipment_id,source_id,destination_id,vehicle_id,status,dispatch_time,arrival_time,"
    "expected_arrival_time,planned_travel_minutes,planned_fuel_units,planned_route_version,"
    "actual_route_version,planned_route,actual_route,purchase_cost,selling_revenue,"
    "transport_cost,actual_route_cost,other_expenses,expected_net_profit";
const char* const kShipmentItemsHeader =
    "shipment_id,resource_name,quantity,unit_weight,book_unit_cost,market_unit_value";
const char* const kTransactionsHeader =
    "transaction_id,shipment_id,type,amount,timestamp_minutes,description";

// Splits one CSV line honouring double-quoted fields and "" escapes.
ValidationResult parseCsvLine(const std::string& line, std::vector<std::string>& fields) {
    fields.clear();
    std::string current;
    bool inQuotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current.push_back('"');
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                current.push_back(c);
            }
        } else if (c == '"') {
            if (!current.empty()) {
                return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "csv",
                                              "quote may only start a field");
            }
            inQuotes = true;
        } else if (c == ',') {
            fields.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (inQuotes) {
        return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "csv", "unterminated quoted field");
    }
    fields.push_back(current);
    return ValidationResult::ok();
}

ValidationResult fileError(const std::string& file, int line, const ValidationResult& inner) {
    ValidationResult result = inner;
    result.field = file + ":" + std::to_string(line) + " " + inner.field;
    result.reason = "line " + std::to_string(line) + " of " + file + ": " + inner.reason;
    return result;
}

ValidationResult formatError(const std::string& file, int line, const std::string& reason) {
    return ValidationResult::fail(ValidationErrorCode::InvalidFormat, file + ":" + std::to_string(line),
                                  "line " + std::to_string(line) + " of " + file + ": " + reason);
}

// Reads a whole CSV file, checks the header, and returns the data rows (line numbers are 1-based file lines).
ValidationResult readCsv(const fs::path& path, const std::string& expectedHeader,
                         std::vector<std::pair<int, std::vector<std::string>>>& rows) {
    std::ifstream in(path);
    if (!in) {
        return ValidationResult::fail(ValidationErrorCode::PersistenceError, path.filename().string(),
                                      "cannot open " + path.string());
    }
    std::string name = path.filename().string();
    std::string line;
    int lineNumber = 0;
    bool headerSeen = false;
    while (std::getline(in, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!headerSeen) {
            if (line != expectedHeader) {
                return formatError(name, lineNumber, "header must be: " + expectedHeader);
            }
            headerSeen = true;
            continue;
        }
        if (line.empty()) continue;
        std::vector<std::string> fields;
        ValidationResult parsed = parseCsvLine(line, fields);
        if (!parsed.valid) return fileError(name, lineNumber, parsed);
        rows.push_back({lineNumber, fields});
    }
    if (!headerSeen) return formatError(name, 1, "file is empty; header row missing");
    return ValidationResult::ok();
}

ValidationResult expectFields(const std::string& file, int line, const std::vector<std::string>& fields,
                              std::size_t count) {
    if (fields.size() != count) {
        return formatError(file, line, "expected " + std::to_string(count) + " fields, found " +
                                           std::to_string(fields.size()));
    }
    return ValidationResult::ok();
}

ValidationResult parseInteger(const std::string& text, long long& out) {
    if (!InputValidation::parseInt64(text, out)) {
        return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "number",
                                      "'" + text + "' is not an integer");
    }
    return ValidationResult::ok();
}

ValidationResult parseIntField(const std::string& text, int& out) {
    long long value = 0;
    ValidationResult check = parseInteger(text, value);
    if (!check.valid) return check;
    if (value < INT32_MIN || value > INT32_MAX) {
        return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "number",
                                      "'" + text + "' is out of range");
    }
    out = static_cast<int>(value);
    return ValidationResult::ok();
}

// Route format: planet IDs separated by ';' (empty string = no route recorded).
std::string joinRoute(const DoublyLinkedList<int>& route) {
    std::string text;
    route.traverseForward([&](int planet) {
        if (!text.empty()) text.push_back(';');
        text += std::to_string(planet);
    });
    return text;
}

ValidationResult parseRoute(const std::string& text, DoublyLinkedList<int>& out) {
    out.clear();
    if (text.empty()) return ValidationResult::ok();
    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t end = text.find(';', start);
        if (end == std::string::npos) end = text.size();
        int planet = 0;
        ValidationResult check = parseIntField(text.substr(start, end - start), planet);
        if (!check.valid) return check;
        if (planet <= 0) {
            return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "route", "planet IDs must be positive");
        }
        out.pushBack(planet);
        start = end + 1;
    }
    return ValidationResult::ok();
}

// Financial columns stored per shipment; validated against cargo after items load.
struct StoredFinancials {
    int shipmentID;
    long long purchaseCost;
    long long sellingRevenue;
    std::string fileName;
    int line;
};

// File line of a stored record, or 0 when it is not in the map (defensive only).
int storedLine(const std::vector<std::pair<int, int>>& locations, int id) {
    for (const auto& entry : locations) {
        if (entry.first == id) return entry.second;
    }
    return 0;
}

// Statuses in which a shipment is expected to hold a vehicle.
bool isActiveShipmentLifecycle(ShipmentStatus status) {
    return status == ShipmentStatus::Assigned || status == ShipmentStatus::Dispatched ||
           status == ShipmentStatus::InTransit;
}

// Cross-file invariants between shipments.csv and vehicles.csv:
//  - every vehicle's nonzero active_shipment_id names an existing shipment;
//  - every shipment's nonzero vehicle_id names an existing vehicle;
//  - an active shipment and its vehicle reference each other;
//  - the vehicle status matches the shipment lifecycle (Assigned <-> Assigned,
//    Dispatched/InTransit <-> InTransit);
//  - a vehicle therefore serves at most one active shipment (checked from both
//    directions, so two active shipments cannot share one vehicle).
// Terminal shipments keep their historical vehicle reference, which may legally
// point to a vehicle that has since been released or reassigned.
ValidationResult validateShipmentVehicleLinks(
    const LogisticsState& state, const std::vector<std::pair<int, int>>& vehicleLines,
    const std::vector<std::pair<int, int>>& shipmentLines) {
    ValidationResult failure = ValidationResult::ok();

    // Pass 1: every reference must name an existing record. Each side reports
    // the dangling reference against the file that holds it.
    state.shipments.forEach([&](const Shipment& shipment) {
        if (!failure.valid || shipment.vehicleID == 0) return;
        if (state.vehicles.findVehicle(shipment.vehicleID) != nullptr) return;
        failure = fileError(
            FileManager::kShipmentsFile, storedLine(shipmentLines, shipment.shipmentID),
            ValidationResult::fail(ValidationErrorCode::UnknownVehicle, "vehicleID",
                                   "shipment S-" + std::to_string(shipment.shipmentID) +
                                       " references vehicle V-" + std::to_string(shipment.vehicleID) +
                                       " which does not exist"));
    });
    if (!failure.valid) return failure;

    state.vehicles.forEach([&](const Vehicle& vehicle) {
        if (!failure.valid || vehicle.activeShipmentID == 0) return;
        if (state.shipments.findShipment(vehicle.activeShipmentID) != nullptr) return;
        failure = fileError(
            FileManager::kVehiclesFile, storedLine(vehicleLines, vehicle.vehicleID),
            ValidationResult::fail(ValidationErrorCode::NotFound, "activeShipmentID",
                                   "vehicle V-" + std::to_string(vehicle.vehicleID) +
                                       " records active shipment S-" +
                                       std::to_string(vehicle.activeShipmentID) +
                                       " which does not exist"));
    });
    if (!failure.valid) return failure;

    // Pass 2: references, statuses and lifecycles must agree in both directions.
    state.vehicles.forEach([&](const Vehicle& vehicle) {
        if (!failure.valid || vehicle.activeShipmentID == 0) return;
        const int vehicleLine = storedLine(vehicleLines, vehicle.vehicleID);
        const std::string vehicleTag = "vehicle V-" + std::to_string(vehicle.vehicleID);
        const Shipment* shipment = state.shipments.findShipment(vehicle.activeShipmentID);
        if (shipment == nullptr) return;  // unreachable after pass 1
        if (shipment->vehicleID != vehicle.vehicleID) {
            failure = fileError(FileManager::kVehiclesFile, vehicleLine,
                                ValidationResult::fail(
                                    ValidationErrorCode::PersistenceError, "activeShipmentID",
                                    vehicleTag + " records active shipment S-" +
                                        std::to_string(shipment->shipmentID) +
                                        " but that shipment references vehicle V-" +
                                        std::to_string(shipment->vehicleID)));
            return;
        }
        if (!isActiveShipmentLifecycle(shipment->status)) {
            failure = fileError(
                FileManager::kVehiclesFile, vehicleLine,
                ValidationResult::fail(ValidationErrorCode::InvalidStatus, "activeShipmentID",
                                       vehicleTag + " is " +
                                           FileManager::vehicleStatusToken(vehicle.status) +
                                           " but shipment S-" +
                                           std::to_string(shipment->shipmentID) + " is " +
                                           FileManager::shipmentStatusToken(shipment->status)));
        }
    });
    if (!failure.valid) return failure;

    state.shipments.forEach([&](const Shipment& shipment) {
        if (!failure.valid) return;
        const int shipmentLine = storedLine(shipmentLines, shipment.shipmentID);
        const std::string shipmentTag = "shipment S-" + std::to_string(shipment.shipmentID);
        if (shipment.vehicleID == 0) {
            if (isActiveShipmentLifecycle(shipment.status)) {
                failure = fileError(
                    FileManager::kShipmentsFile, shipmentLine,
                    ValidationResult::fail(
                        ValidationErrorCode::InvalidStatus, "vehicleID",
                        shipmentTag + " is " +
                            FileManager::shipmentStatusToken(shipment.status) +
                            " but has no vehicle reference"));
            }
            return;
        }
        const Vehicle* vehicle = state.vehicles.findVehicle(shipment.vehicleID);
        if (vehicle == nullptr) return;  // unreachable after pass 1
        if (!isActiveShipmentLifecycle(shipment.status)) return;  // history reference only
        const std::string vehicleTag = "vehicle V-" + std::to_string(vehicle->vehicleID);
        if (vehicle->activeShipmentID != shipment.shipmentID) {
            failure = fileError(FileManager::kShipmentsFile, shipmentLine,
                                ValidationResult::fail(
                                    ValidationErrorCode::PersistenceError, "vehicleID",
                                    shipmentTag + " is " +
                                        FileManager::shipmentStatusToken(shipment.status) +
                                        " but " + vehicleTag + " records active shipment S-" +
                                        std::to_string(vehicle->activeShipmentID)));
            return;
        }
        const VehicleStatus expected = shipment.status == ShipmentStatus::Assigned
                                           ? VehicleStatus::Assigned
                                           : VehicleStatus::InTransit;
        if (vehicle->status != expected) {
            failure = fileError(
                FileManager::kShipmentsFile, shipmentLine,
                ValidationResult::fail(ValidationErrorCode::InvalidStatus, "status",
                                       shipmentTag + " is " +
                                           FileManager::shipmentStatusToken(shipment.status) +
                                           " but " + vehicleTag + " is " +
                                           FileManager::vehicleStatusToken(vehicle->status)));
        }
    });
    return failure;
}

// Sorted-insert helper so serialization does not depend on hash-table layout.
template <typename T, typename Less>
void insertSorted(DoublyLinkedList<T>& list, const T& value, Less less) {
    std::size_t index = 0;
    while (index < list.size() && less(*list.at(index), value)) ++index;
    list.insertAt(index, value);
}

std::string line(const std::vector<std::string>& fields) {
    std::string text;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) text.push_back(',');
        text += FileManager::csvEscape(fields[i]);
    }
    text.push_back('\n');
    return text;
}

ValidationResult writeFile(const fs::path& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return ValidationResult::fail(ValidationErrorCode::PersistenceError, path.filename().string(),
                                      "cannot write " + path.string());
    }
    out << content;
    out.flush();
    if (!out) {
        return ValidationResult::fail(ValidationErrorCode::PersistenceError, path.filename().string(),
                                      "write failed for " + path.string());
    }
    return ValidationResult::ok();
}

}  // namespace

std::string FileManager::shipmentStatusToken(ShipmentStatus status) {
    switch (status) {
        case ShipmentStatus::Created: return "Created";
        case ShipmentStatus::Assigned: return "Assigned";
        case ShipmentStatus::Dispatched: return "Dispatched";
        case ShipmentStatus::InTransit: return "InTransit";
        case ShipmentStatus::Arrived: return "Arrived";
        case ShipmentStatus::Delivered: return "Delivered";
        case ShipmentStatus::Cancelled: return "Cancelled";
    }
    return "Created";
}

ValidationResult FileManager::parseShipmentStatus(const std::string& token, ShipmentStatus& out) {
    static const ShipmentStatus all[] = {ShipmentStatus::Created, ShipmentStatus::Assigned,
                                         ShipmentStatus::Dispatched, ShipmentStatus::InTransit,
                                         ShipmentStatus::Arrived, ShipmentStatus::Delivered,
                                         ShipmentStatus::Cancelled};
    for (ShipmentStatus status : all) {
        if (shipmentStatusToken(status) == token) {
            out = status;
            return ValidationResult::ok();
        }
    }
    return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "status", "unknown shipment status '" + token + "'");
}

std::string FileManager::vehicleStatusToken(VehicleStatus status) {
    switch (status) {
        case VehicleStatus::Available: return "Available";
        case VehicleStatus::Assigned: return "Assigned";
        case VehicleStatus::InTransit: return "InTransit";
    }
    return "Available";
}

ValidationResult FileManager::parseVehicleStatus(const std::string& token, VehicleStatus& out) {
    if (token == "Available") out = VehicleStatus::Available;
    else if (token == "Assigned") out = VehicleStatus::Assigned;
    else if (token == "InTransit") out = VehicleStatus::InTransit;
    else return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "status", "unknown vehicle status '" + token + "'");
    return ValidationResult::ok();
}

std::string FileManager::transactionTypeToken(TransactionType type) {
    switch (type) {
        case TransactionType::Purchase: return "Purchase";
        case TransactionType::Sale: return "Sale";
        case TransactionType::TransportExpense: return "TransportExpense";
        case TransactionType::RerouteExpense: return "RerouteExpense";
        case TransactionType::OtherExpense: return "OtherExpense";
    }
    return "OtherExpense";
}

ValidationResult FileManager::parseTransactionType(const std::string& token, TransactionType& out) {
    if (token == "Purchase") out = TransactionType::Purchase;
    else if (token == "Sale") out = TransactionType::Sale;
    else if (token == "TransportExpense") out = TransactionType::TransportExpense;
    else if (token == "RerouteExpense") out = TransactionType::RerouteExpense;
    else if (token == "OtherExpense") out = TransactionType::OtherExpense;
    else return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "type", "unknown transaction type '" + token + "'");
    return ValidationResult::ok();
}

std::string FileManager::csvEscape(const std::string& field) {
    bool needsQuotes = field.find_first_of(",\"\r\n") != std::string::npos;
    if (!needsQuotes) return field;
    std::string escaped = "\"";
    for (char c : field) {
        if (c == '"') escaped += "\"\"";
        else if (c == '\r' || c == '\n') escaped.push_back(' ');  // rows stay single-line
        else escaped.push_back(c);
    }
    escaped.push_back('"');
    return escaped;
}

std::string FileManager::serializeVehicles(const VehicleManager& vehicles) {
    DoublyLinkedList<Vehicle> sorted;
    vehicles.forEach([&](const Vehicle& vehicle) {
        insertSorted(sorted, vehicle, [](const Vehicle& a, const Vehicle& b) { return a.vehicleID < b.vehicleID; });
    });
    std::string text = std::string(kVehiclesHeader) + "\n";
    sorted.traverseForward([&](const Vehicle& vehicle) {
        text += line({std::to_string(vehicle.vehicleID), std::to_string(vehicle.capacity),
                      std::to_string(vehicle.fuelUnits), vehicleStatusToken(vehicle.status),
                      std::to_string(vehicle.activeShipmentID)});
    });
    return text;
}

std::string FileManager::serializeResources(const Inventory& inventory) {
    DoublyLinkedList<ResourceRecord> sorted;
    inventory.forEach([&](const ResourceRecord& record) {
        insertSorted(sorted, record, [](const ResourceRecord& a, const ResourceRecord& b) { return a.name < b.name; });
    });
    std::string text = std::string(kResourcesHeader) + "\n";
    sorted.traverseForward([&](const ResourceRecord& record) {
        text += line({record.name, std::to_string(record.unitWeight), std::to_string(record.bookUnitCost),
                      std::to_string(record.stockQuantity), std::to_string(record.reservedQuantity)});
    });
    return text;
}

std::string FileManager::serializeMarket(const Marketplace& market) {
    DoublyLinkedList<MarketQuote> sorted;
    DoublyLinkedList<MarketQuote> all = market.allQuotes();
    all.traverseForward([&](const MarketQuote& quote) {
        insertSorted(sorted, quote, [](const MarketQuote& a, const MarketQuote& b) {
            return a.planetID != b.planetID ? a.planetID < b.planetID : a.resourceName < b.resourceName;
        });
    });
    std::string text = std::string(kMarketHeader) + "\n";
    sorted.traverseForward([&](const MarketQuote& quote) {
        text += line({std::to_string(quote.planetID), quote.resourceName, std::to_string(quote.buyPrice),
                      std::to_string(quote.sellPrice)});
    });
    return text;
}

std::string FileManager::serializeShipments(const ShipmentManager& shipments) {
    std::string text = std::string(kShipmentsHeader) + "\n";
    shipments.allShipmentIDs().traverseForward([&](int id) {
        const Shipment* s = shipments.findShipment(id);
        text += line({std::to_string(s->shipmentID), std::to_string(s->sourceID),
                      std::to_string(s->destinationID), std::to_string(s->vehicleID),
                      shipmentStatusToken(s->status), std::to_string(s->dispatchTimeMinutes),
                      std::to_string(s->arrivalTimeMinutes), std::to_string(s->expectedArrivalTimeMinutes),
                      std::to_string(s->plannedTravelMinutes), std::to_string(s->plannedFuelUnits),
                      std::to_string(s->plannedRouteVersion), std::to_string(s->actualRouteVersion),
                      joinRoute(s->plannedRoute), joinRoute(s->actualRoute),
                      std::to_string(s->purchaseCost), std::to_string(s->sellingRevenue),
                      std::to_string(s->transportCost), std::to_string(s->actualRouteCost),
                      std::to_string(s->otherExpenses), std::to_string(s->expectedNetProfit)});
    });
    return text;
}

std::string FileManager::serializeShipmentItems(const ShipmentManager& shipments) {
    std::string text = std::string(kShipmentItemsHeader) + "\n";
    shipments.allShipmentIDs().traverseForward([&](int id) {
        const Shipment* s = shipments.findShipment(id);
        s->cargoItems.traverseForward([&](const CargoItem& item) {
            text += line({std::to_string(id), item.resourceName, std::to_string(item.quantity),
                          std::to_string(item.unitWeight), std::to_string(item.bookUnitCost),
                          std::to_string(item.marketUnitValue)});
        });
    });
    return text;
}

std::string FileManager::serializeTransactions(const TransactionManager& ledger) {
    std::string text = std::string(kTransactionsHeader) + "\n";
    ledger.recordingOrder().traverseForward([&](int id) {
        const Transaction* t = ledger.find(id);
        text += line({std::to_string(t->transactionID), std::to_string(t->shipmentID),
                      transactionTypeToken(t->type), std::to_string(t->amount),
                      std::to_string(t->timestampMinutes), t->description});
    });
    return text;
}

std::string FileManager::serializeState(const LogisticsState& state) {
    return "== " + std::string(kVehiclesFile) + " ==\n" + serializeVehicles(state.vehicles) +
           "== " + kResourcesFile + " ==\n" + serializeResources(state.inventory) +
           "== " + kMarketFile + " ==\n" + serializeMarket(state.market) +
           "== " + kShipmentsFile + " ==\n" + serializeShipments(state.shipments) +
           "== " + kShipmentItemsFile + " ==\n" + serializeShipmentItems(state.shipments) +
           "== " + kTransactionsFile + " ==\n" + serializeTransactions(state.ledger);
}

ValidationResult FileManager::saveState(const std::string& directory, const LogisticsState& state) {
    std::error_code ec;
    fs::create_directories(directory, ec);
    if (ec) {
        return ValidationResult::fail(ValidationErrorCode::PersistenceError, "directory",
                                      "cannot create directory " + directory + ": " + ec.message());
    }
    fs::path dir(directory);
    ValidationResult result = writeFile(dir / kVehiclesFile, serializeVehicles(state.vehicles));
    if (!result.valid) return result;
    result = writeFile(dir / kResourcesFile, serializeResources(state.inventory));
    if (!result.valid) return result;
    result = writeFile(dir / kMarketFile, serializeMarket(state.market));
    if (!result.valid) return result;
    result = writeFile(dir / kShipmentsFile, serializeShipments(state.shipments));
    if (!result.valid) return result;
    result = writeFile(dir / kShipmentItemsFile, serializeShipmentItems(state.shipments));
    if (!result.valid) return result;
    return writeFile(dir / kTransactionsFile, serializeTransactions(state.ledger));
}

ValidationResult FileManager::loadState(const std::string& directory, const IWorldLookup* world,
                                        LogisticsState& outState) {
    fs::path dir(directory);
    LogisticsState loaded(world);

    // Vehicles
    std::vector<std::pair<int, std::vector<std::string>>> rows;
    std::vector<std::pair<int, int>> vehicleLines;   // vehicle ID -> line in vehicles.csv
    std::vector<std::pair<int, int>> shipmentLines;  // shipment ID -> line in shipments.csv
    ValidationResult result = readCsv(dir / kVehiclesFile, kVehiclesHeader, rows);
    if (!result.valid) return result;
    for (const auto& row : rows) {
        const std::string name = kVehiclesFile;
        result = expectFields(name, row.first, row.second, 5);
        if (!result.valid) return result;
        Vehicle vehicle;
        long long fuel = 0;
        VehicleStatus status = VehicleStatus::Available;
        if (!(result = parseIntField(row.second[0], vehicle.vehicleID)).valid ||
            !(result = parseIntField(row.second[1], vehicle.capacity)).valid ||
            !(result = parseInteger(row.second[2], fuel)).valid ||
            !(result = parseVehicleStatus(row.second[3], status)).valid ||
            !(result = parseIntField(row.second[4], vehicle.activeShipmentID)).valid) {
            return fileError(name, row.first, result);
        }
        vehicle.fuelUnits = fuel;
        vehicle.status = status;
        result = loaded.vehicles.restoreVehicle(vehicle);
        if (!result.valid) return fileError(name, row.first, result);
        vehicleLines.push_back({vehicle.vehicleID, row.first});
    }

    // Resources
    rows.clear();
    result = readCsv(dir / kResourcesFile, kResourcesHeader, rows);
    if (!result.valid) return result;
    for (const auto& row : rows) {
        const std::string name = kResourcesFile;
        result = expectFields(name, row.first, row.second, 5);
        if (!result.valid) return result;
        ResourceRecord record;
        record.name = row.second[0];
        if (!(result = parseInteger(row.second[1], record.unitWeight)).valid ||
            !(result = parseInteger(row.second[2], record.bookUnitCost)).valid ||
            !(result = parseIntField(row.second[3], record.stockQuantity)).valid ||
            !(result = parseIntField(row.second[4], record.reservedQuantity)).valid) {
            return fileError(name, row.first, result);
        }
        result = loaded.inventory.restoreRecord(record);
        if (!result.valid) return fileError(name, row.first, result);
    }

    // Market quotes
    rows.clear();
    result = readCsv(dir / kMarketFile, kMarketHeader, rows);
    if (!result.valid) return result;
    for (const auto& row : rows) {
        const std::string name = kMarketFile;
        result = expectFields(name, row.first, row.second, 4);
        if (!result.valid) return result;
        MarketQuote quote;
        quote.resourceName = row.second[1];
        if (!(result = parseIntField(row.second[0], quote.planetID)).valid ||
            !(result = parseInteger(row.second[2], quote.buyPrice)).valid ||
            !(result = parseInteger(row.second[3], quote.sellPrice)).valid) {
            return fileError(name, row.first, result);
        }
        result = loaded.market.setQuote(quote);
        if (!result.valid) return fileError(name, row.first, result);
    }

    // Shipments
    rows.clear();
    std::vector<StoredFinancials> storedFinancials;
    result = readCsv(dir / kShipmentsFile, kShipmentsHeader, rows);
    if (!result.valid) return result;
    for (const auto& row : rows) {
        const std::string name = kShipmentsFile;
        result = expectFields(name, row.first, row.second, 20);
        if (!result.valid) return result;
        Shipment shipment;
        ShipmentStatus status = ShipmentStatus::Created;
        long long fuel = 0, purchase = 0, revenue = 0, transport = 0, actualRouteCost = 0, other = 0, expected = 0;
        const std::vector<std::string>& f = row.second;
        if (!(result = parseIntField(f[0], shipment.shipmentID)).valid ||
            !(result = parseIntField(f[1], shipment.sourceID)).valid ||
            !(result = parseIntField(f[2], shipment.destinationID)).valid ||
            !(result = parseIntField(f[3], shipment.vehicleID)).valid ||
            !(result = parseShipmentStatus(f[4], status)).valid ||
            !(result = parseIntField(f[5], shipment.dispatchTimeMinutes)).valid ||
            !(result = parseIntField(f[6], shipment.arrivalTimeMinutes)).valid ||
            !(result = parseIntField(f[7], shipment.expectedArrivalTimeMinutes)).valid ||
            !(result = parseIntField(f[8], shipment.plannedTravelMinutes)).valid ||
            !(result = parseInteger(f[9], fuel)).valid ||
            !(result = parseIntField(f[10], shipment.plannedRouteVersion)).valid ||
            !(result = parseIntField(f[11], shipment.actualRouteVersion)).valid ||
            !(result = parseRoute(f[12], shipment.plannedRoute)).valid ||
            !(result = parseRoute(f[13], shipment.actualRoute)).valid ||
            !(result = parseInteger(f[14], purchase)).valid ||
            !(result = parseInteger(f[15], revenue)).valid ||
            !(result = parseInteger(f[16], transport)).valid ||
            !(result = parseInteger(f[17], actualRouteCost)).valid ||
            !(result = parseInteger(f[18], other)).valid ||
            !(result = parseInteger(f[19], expected)).valid) {
            return fileError(name, row.first, result);
        }
        shipment.status = status;
        shipment.plannedFuelUnits = fuel;
        shipment.transportCost = transport;
        shipment.actualRouteCost = actualRouteCost;
        shipment.otherExpenses = other;
        shipment.expectedNetProfit = expected;
        result = loaded.shipments.restoreShipment(shipment);
        if (!result.valid) return fileError(name, row.first, result);
        shipmentLines.push_back({shipment.shipmentID, row.first});
        storedFinancials.push_back(StoredFinancials{shipment.shipmentID, purchase, revenue, name, row.first});
    }

    // Shipment cargo items (attached to already-loaded shipments).
    rows.clear();
    result = readCsv(dir / kShipmentItemsFile, kShipmentItemsHeader, rows);
    if (!result.valid) return result;
    for (const auto& row : rows) {
        const std::string name = kShipmentItemsFile;
        result = expectFields(name, row.first, row.second, 6);
        if (!result.valid) return result;
        int shipmentID = 0;
        CargoItem item;
        item.resourceName = row.second[1];
        if (!(result = parseIntField(row.second[0], shipmentID)).valid ||
            !(result = parseIntField(row.second[2], item.quantity)).valid ||
            !(result = parseInteger(row.second[3], item.unitWeight)).valid ||
            !(result = parseInteger(row.second[4], item.bookUnitCost)).valid ||
            !(result = parseInteger(row.second[5], item.marketUnitValue)).valid) {
            return fileError(name, row.first, result);
        }
        Shipment* owner = loaded.shipments.findShipment(shipmentID);
        if (owner == nullptr) {
            return formatError(name, row.first, "cargo item references unknown shipment " + std::to_string(shipmentID));
        }
        result = InputValidation::validateQuantity(item.quantity);
        if (!result.valid) return fileError(name, row.first, result);
        owner->cargoItems.pushBack(item);
    }

    // Financial totals are derived from cargo; the stored purchase/revenue columns must agree.
    for (const StoredFinancials& stored : storedFinancials) {
        Shipment* owner = loaded.shipments.findShipment(stored.shipmentID);
        FinancialSummary summary;
        result = Economics::summarize(owner->cargoItems, owner->transportCost, owner->otherExpenses, summary);
        if (!result.valid) return fileError(stored.fileName, stored.line, result);
        if (summary.purchaseCost != stored.purchaseCost || summary.sellingRevenue != stored.sellingRevenue) {
            return formatError(stored.fileName, stored.line,
                               "stored purchase_cost/selling_revenue do not match the shipment's cargo");
        }
        result = loaded.shipments.setFinancials(stored.shipmentID, summary);
        if (!result.valid) return fileError(stored.fileName, stored.line, result);
    }

    // Transactions
    rows.clear();
    result = readCsv(dir / kTransactionsFile, kTransactionsHeader, rows);
    if (!result.valid) return result;
    for (const auto& row : rows) {
        const std::string name = kTransactionsFile;
        result = expectFields(name, row.first, row.second, 6);
        if (!result.valid) return result;
        Transaction transaction;
        transaction.description = row.second[5];
        if (!(result = parseIntField(row.second[0], transaction.transactionID)).valid ||
            !(result = parseIntField(row.second[1], transaction.shipmentID)).valid ||
            !(result = parseTransactionType(row.second[2], transaction.type)).valid ||
            !(result = parseInteger(row.second[3], transaction.amount)).valid ||
            !(result = parseIntField(row.second[4], transaction.timestampMinutes)).valid) {
            return fileError(name, row.first, result);
        }
        if (loaded.shipments.findShipment(transaction.shipmentID) == nullptr) {
            return fileError(name, row.first,
                             ValidationResult::fail(
                                 ValidationErrorCode::NotFound, "shipmentID",
                                 "transaction T-" + std::to_string(transaction.transactionID) +
                                     " references shipment S-" +
                                     std::to_string(transaction.shipmentID) +
                                     " which does not exist"));
        }
        result = loaded.ledger.restore(transaction);
        if (!result.valid) return fileError(name, row.first, result);
    }

    // Cross-file invariant: shipment vehicle references, vehicle active-shipment
    // references, vehicle status and shipment lifecycle must all agree.
    result = validateShipmentVehicleLinks(loaded, vehicleLines, shipmentLines);
    if (!result.valid) return result;

    // Cross-file invariant: reserved stock must equal cargo of shipments that still hold it
    // (every status from Created through Arrived; Delivered and Cancelled hold nothing).
    bool reconciled = true;
    loaded.inventory.forEach([&](const ResourceRecord& record) {
        if (!reconciled) return;
        long long held = 0;
        loaded.shipments.forEach([&](const Shipment& shipment) {
            bool holds = shipment.status != ShipmentStatus::Delivered &&
                         shipment.status != ShipmentStatus::Cancelled;
            if (!holds) return;
            shipment.cargoItems.traverseForward([&](const CargoItem& item) {
                if (item.resourceName == record.name) held += item.quantity;
            });
        });
        if (held != record.reservedQuantity) reconciled = false;
    });
    if (!reconciled) {
        return ValidationResult::fail(ValidationErrorCode::PersistenceError, "reservedQuantity",
                                      "resources.csv reserved quantities do not match shipment cargo");
    }

    outState = std::move(loaded);
    return ValidationResult::ok();
}
