#include "Application.h"

#include <climits>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <sstream>

#include "logistics/InputValidation.h"
#include "storage/FileManager.h"

namespace fs = std::filesystem;

namespace {

ValidationResult parseLongArg(const std::string& text, const std::string& field, long long& out) {
    if (!InputValidation::parseInt64(text, out)) {
        return ValidationResult::fail(ValidationErrorCode::InvalidFormat, field,
                                      field + " must be an integer, got '" + text + "'");
    }
    return ValidationResult::ok();
}

ValidationResult parseIntArg(const std::string& text, const std::string& field, int& out) {
    long long value = 0;
    ValidationResult check = parseLongArg(text, field, value);
    if (!check.valid) return check;
    if (value < INT_MIN || value > INT_MAX) {
        return ValidationResult::fail(ValidationErrorCode::InvalidFormat, field,
                                      field + " is out of range");
    }
    out = static_cast<int>(value);
    return ValidationResult::ok();
}

ValidationResult parseModeToken(const std::string& token, OptimizationMode& out) {
    if (token == "fuel") out = OptimizationMode::MinimumFuel;
    else if (token == "time") out = OptimizationMode::MinimumTime;
    else if (token == "cost") out = OptimizationMode::MinimumCost;
    else if (token == "stops") out = OptimizationMode::MinimumStops;
    else {
        return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "mode",
                                      "mode must be fuel, time, cost or stops");
    }
    return ValidationResult::ok();
}

// "Iron:10,Copper:4" -> cargo requests. Quantities are validated by the service.
ValidationResult parseCargo(const std::string& text, DoublyLinkedList<CargoRequest>& out) {
    out.clear();
    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t end = text.find(',', start);
        if (end == std::string::npos) end = text.size();
        std::string part = text.substr(start, end - start);
        std::size_t colon = part.rfind(':');
        if (colon == std::string::npos) {
            return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "cargo",
                                          "cargo entries must look like Resource:Quantity");
        }
        CargoRequest request;
        request.resourceName = part.substr(0, colon);
        long long quantity = 0;
        ValidationResult check = parseLongArg(part.substr(colon + 1), "quantity", quantity);
        if (!check.valid) return check;
        request.quantity = quantity;
        out.pushBack(request);
        start = end + 1;
    }
    if (out.empty()) {
        return ValidationResult::fail(ValidationErrorCode::EmptyCargo, "cargo", "no cargo given");
    }
    return ValidationResult::ok();
}

ValidationResult parseShipmentArg(const std::string& text, int& out) {
    return InputValidation::parseShipmentID(text, out);
}

void report(std::ostream& out, const ValidationResult& result, const std::string& success) {
    if (result.valid) out << "OK: " << success << "\n";
    else out << "ERROR [" << result.field << "]: " << result.reason << "\n";
}

const char* statusName(ShipmentStatus status) {
    switch (status) {
        case ShipmentStatus::Created: return "Created";
        case ShipmentStatus::Assigned: return "Assigned";
        case ShipmentStatus::Dispatched: return "Dispatched";
        case ShipmentStatus::InTransit: return "InTransit";
        case ShipmentStatus::Arrived: return "Arrived";
        case ShipmentStatus::Delivered: return "Delivered";
        case ShipmentStatus::Cancelled: return "Cancelled";
    }
    return "Unknown";
}

void printShipment(std::ostream& out, const Shipment& s) {
    out << "S-" << s.shipmentID << " status=" << statusName(s.status) << " from=" << s.sourceID
        << " to=" << s.destinationID << " vehicle=" << s.vehicleID
        << " expectedArrival=" << s.expectedArrivalTimeMinutes
        << "\n   purchase=" << s.purchaseCost << " revenue=" << s.sellingRevenue
        << " transport=" << s.transportCost << " other=" << s.otherExpenses
        << " net=" << s.netProfit << " expectedNet=" << s.expectedNetProfit << "\n";
}

void printIDList(std::ostream& out, const DoublyLinkedList<int>& ids, const LogisticsState& state) {
    if (ids.empty()) {
        out << "(none)\n";
        return;
    }
    ids.traverseForward([&](int id) {
        const Shipment* shipment = state.shipments.findShipment(id);
        if (shipment != nullptr) printShipment(out, *shipment);
    });
}

}  // namespace

Application::Application(std::string dataDirectory)
    : dataDirectory_(std::move(dataDirectory)),
      initialized_(false),
      planets_(),
      routes_(),
      service_(&routes_, &planets_, nullptr) {}

Application::~Application() { shutdown(); }

ValidationResult Application::loadPlanets() {
    fs::path file = fs::path(dataDirectory_) / "planets.csv";
    if (!fs::exists(file)) return ValidationResult::ok();  // no planets file: none are known yet
    std::ifstream in(file);
    if (!in) {
        return ValidationResult::fail(ValidationErrorCode::PersistenceError, "planets.csv",
                                      "cannot open " + file.string());
    }
    std::string line;
    int lineNumber = 0;
    while (std::getline(in, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        long long planetID = 0;
        std::string firstColumn = line.substr(0, line.find(','));
        if (!InputValidation::parseInt64(firstColumn, planetID)) {
            if (lineNumber == 1) continue;  // header row
            return ValidationResult::fail(ValidationErrorCode::InvalidFormat, "planets.csv",
                                          "line " + std::to_string(lineNumber) + ": planet ID is not an integer");
        }
        ValidationResult check = InputValidation::validatePositiveID("planetID", planetID);
        if (!check.valid) return check;
        planets_.add(static_cast<int>(planetID));
    }
    return ValidationResult::ok();
}

ValidationResult Application::loadSavedState() {
    if (!fs::exists(fs::path(dataDirectory_) / FileManager::kVehiclesFile)) {
        return ValidationResult::ok();  // nothing saved yet: start empty
    }
    LogisticsState loaded(&planets_);
    ValidationResult result = FileManager::loadState(dataDirectory_, &planets_, loaded);
    if (!result.valid) return result;
    return service_.replaceState(loaded);
}

ValidationResult Application::initialize() {
    if (initialized_) return ValidationResult::ok();
    ValidationResult result = loadPlanets();
    if (!result.valid) return result;
    result = loadSavedState();
    if (!result.valid) return result;
    initialized_ = true;
    return ValidationResult::ok();
}

void Application::shutdown() {
    initialized_ = false;
}

int Application::run(std::istream& in, std::ostream& out) {
    if (!initialized_) {
        out << "ERROR: application is not initialized\n";
        return 1;
    }
    out << "TraceOrbit shipment & economics console. Type 'help' for commands.\n";
    std::string text;
    while (std::getline(in, text)) {
        std::istringstream tokens(text);
        std::vector<std::string> words;
        std::string word;
        while (tokens >> word) words.push_back(word);
        if (words.empty()) continue;
        if (words[0] == "quit" || words[0] == "exit") break;
        dispatchCommand(words, out);
    }
    return 0;
}

bool Application::dispatchCommand(const std::vector<std::string>& words, std::ostream& out) {
    const std::string& command = words[0];
    const std::size_t argc = words.size() - 1;  // number of arguments after the command word
    ValidationResult result = ValidationResult::ok();
    long long n1 = 0, n2 = 0;
    int id = 0, id2 = 0;

    if (command == "help") {
        out << "resource NAME UNIT_WEIGHT BOOK_COST | stock NAME QTY | vehicle ID CAPACITY FUEL\n"
               "refuel VEHICLE FUEL | quote PLANET NAME BUY SELL | status\n"
               "create S-ID SRC DST Res:Qty[,Res:Qty] [fuel|time|cost|stops]\n"
               "assign S-ID VEHICLE | dispatch S-ID TIME | transit S-ID | arrive S-ID TIME\n"
               "deliver S-ID | cancel S-ID | delete S-ID | reroute S-ID FROM_PLANET TIME [mode]\n"
               "show S-ID | list [all|active|history|delayed NOW]\n"
               "recommend NAME QTY CAPACITY TOPK [mode] | undo | redo | save DIR | load DIR | quit\n";
        return true;
    }
    if (command == "status" && argc == 0) {
        const LogisticsState& state = service_.state();
        out << "shipments=" << state.shipments.size() << " vehicles=" << state.vehicles.size()
            << " resources=" << state.inventory.size() << " quotes=" << state.market.size()
            << " transactions=" << state.ledger.size() << " undo=" << (service_.canUndo() ? "yes" : "no")
            << " redo=" << (service_.canRedo() ? "yes" : "no") << "\n";
        return true;
    }

    if (command == "resource" && argc == 3) {
        result = parseLongArg(words[2], "unitWeight", n1);
        if (result.valid) result = parseLongArg(words[3], "bookUnitCost", n2);
        if (result.valid) result = service_.registerResource(words[1], n1, n2);
        report(out, result, "resource " + words[1] + " registered");
        return result.valid;
    }
    if (command == "stock" && argc == 2) {
        result = parseLongArg(words[2], "quantity", n1);
        if (result.valid) result = service_.stockResource(words[1], n1);
        report(out, result, "stock added");
        return result.valid;
    }
    if (command == "vehicle" && argc == 3) {
        Vehicle vehicle;
        result = parseIntArg(words[1], "vehicleID", vehicle.vehicleID);
        if (result.valid) result = parseIntArg(words[2], "capacity", vehicle.capacity);
        if (result.valid) result = parseLongArg(words[3], "fuelUnits", vehicle.fuelUnits);
        if (result.valid) result = service_.addVehicle(vehicle);
        report(out, result, "vehicle added");
        return result.valid;
    }
    if (command == "refuel" && argc == 2) {
        result = parseIntArg(words[1], "vehicleID", id);
        if (result.valid) result = parseLongArg(words[2], "fuelUnits", n1);
        if (result.valid) result = service_.refuelVehicle(id, n1);
        report(out, result, "vehicle refuelled");
        return result.valid;
    }
    if (command == "quote" && argc == 4) {
        MarketQuote quote;
        result = parseIntArg(words[1], "planetID", quote.planetID);
        quote.resourceName = words[2];
        if (result.valid) result = parseLongArg(words[3], "buyPrice", quote.buyPrice);
        if (result.valid) result = parseLongArg(words[4], "sellPrice", quote.sellPrice);
        if (result.valid) result = service_.setMarketQuote(quote);
        report(out, result, "quote saved");
        return result.valid;
    }
    if (command == "create" && (argc == 4 || argc == 5)) {
        OptimizationMode mode = OptimizationMode::MinimumFuel;
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = parseIntArg(words[2], "sourceID", id2);
        int destinationID = 0;
        if (result.valid) result = parseIntArg(words[3], "destinationID", destinationID);
        DoublyLinkedList<CargoRequest> cargo;
        if (result.valid) result = parseCargo(words[4], cargo);
        if (result.valid && argc == 5) result = parseModeToken(words[5], mode);
        if (result.valid) result = service_.createShipment(id, id2, destinationID, cargo, mode);
        report(out, result, "shipment S-" + std::to_string(id) + " created");
        return result.valid;
    }
    if (command == "assign" && argc == 2) {
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = parseIntArg(words[2], "vehicleID", id2);
        if (result.valid) result = service_.assignVehicle(id, id2);
        report(out, result, "vehicle assigned");
        return result.valid;
    }
    if (command == "dispatch" && argc == 2) {
        int dispatchTimeMinutes = 0;
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = parseIntArg(words[2], "dispatchTimeMinutes", dispatchTimeMinutes);
        if (result.valid) result = service_.dispatchShipment(id, dispatchTimeMinutes);
        report(out, result, "shipment dispatched");
        return result.valid;
    }
    if (command == "transit" && argc == 1) {
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = service_.markInTransit(id);
        report(out, result, "shipment in transit");
        return result.valid;
    }
    if (command == "arrive" && argc == 2) {
        int arrivalTimeMinutes = 0;
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = parseIntArg(words[2], "arrivalTimeMinutes", arrivalTimeMinutes);
        if (result.valid) result = service_.markArrived(id, arrivalTimeMinutes);
        report(out, result, "shipment arrived; vehicle released");
        return result.valid;
    }
    if (command == "deliver" && argc == 1) {
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = service_.markDelivered(id);
        report(out, result, "shipment delivered; cargo consumed");
        return result.valid;
    }
    if (command == "cancel" && argc == 1) {
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = service_.cancelShipment(id);
        report(out, result, "shipment cancelled; reservations released");
        return result.valid;
    }
    if (command == "delete" && argc == 1) {
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = service_.deleteShipment(id);
        report(out, result, "shipment deleted");
        return result.valid;
    }
    if (command == "reroute" && (argc == 3 || argc == 4)) {
        OptimizationMode mode = OptimizationMode::MinimumFuel;
        int rerouteTimeMinutes = 0;
        result = parseShipmentArg(words[1], id);
        if (result.valid) result = parseIntArg(words[2], "currentPlanetID", id2);
        if (result.valid) result = parseIntArg(words[3], "timeMinutes", rerouteTimeMinutes);
        if (result.valid && argc == 4) result = parseModeToken(words[4], mode);
        if (result.valid) result = service_.rerouteShipment(id, id2, mode, rerouteTimeMinutes);
        report(out, result, "shipment rerouted");
        return result.valid;
    }
    if (command == "show" && argc == 1) {
        result = parseShipmentArg(words[1], id);
        if (!result.valid) {
            report(out, result, "");
            return false;
        }
        const Shipment* shipment = service_.state().shipments.findShipment(id);
        if (shipment == nullptr) {
            out << "ERROR [shipmentID]: shipment S-" << id << " does not exist\n";
            return false;
        }
        printShipment(out, *shipment);
        return true;
    }
    if (command == "list" && (argc == 0 || argc == 1 || argc == 2)) {
        const LogisticsState& state = service_.state();
        std::string view = argc == 0 ? "all" : words[1];
        if (view == "all") printIDList(out, state.shipments.allShipmentIDs(), state);
        else if (view == "active") printIDList(out, state.shipments.activeShipmentIDs(), state);
        else if (view == "history") printIDList(out, state.shipments.historyShipmentIDs(), state);
        else if (view == "delayed" && argc == 2) {
            result = parseIntArg(words[2], "nowMinutes", id);
            if (!result.valid) {
                report(out, result, "");
                return false;
            }
            printIDList(out, state.shipments.delayedShipmentIDs(id), state);
        } else {
            out << "ERROR [list]: use all, active, history or delayed NOW\n";
            return false;
        }
        return true;
    }
    if (command == "recommend" && (argc == 4 || argc == 5)) {
        OptimizationMode mode = OptimizationMode::MinimumFuel;
        result = parseLongArg(words[2], "quantity", n1);
        if (result.valid) result = parseLongArg(words[3], "vehicleCapacity", n2);
        if (result.valid) result = parseIntArg(words[4], "topK", id);
        if (result.valid && argc == 5) result = parseModeToken(words[5], mode);
        DoublyLinkedList<TradeRecommendation> ranked;
        if (result.valid) result = service_.recommendTrades(words[1], n1, n2, mode, id, ranked);
        if (!result.valid) {
            report(out, result, "");
            return false;
        }
        if (ranked.empty()) out << "No feasible trades.\n";
        int rank = 1;
        ranked.traverseForward([&](const TradeRecommendation& trade) {
            out << rank++ << ". " << trade.resourceName << " x" << trade.quantity << " planet "
                << trade.originPlanetID << " -> " << trade.destinationPlanetID
                << " expectedNetProfit=" << trade.expectedNetProfit << "\n";
        });
        return true;
    }
    if (command == "undo" && argc == 0) {
        result = service_.undo();
        report(out, result, "undone");
        return result.valid;
    }
    if (command == "redo" && argc == 0) {
        result = service_.redo();
        report(out, result, "redone");
        return result.valid;
    }
    if (command == "save" && argc == 1) {
        result = FileManager::saveState(words[1], service_.state());
        report(out, result, "state saved to " + words[1]);
        return result.valid;
    }
    if (command == "load" && argc == 1) {
        LogisticsState loaded(&planets_);
        result = FileManager::loadState(words[1], &planets_, loaded);
        if (result.valid) result = service_.replaceState(loaded);
        report(out, result, "state loaded from " + words[1] + " (undo history cleared)");
        return result.valid;
    }

    out << "ERROR [command]: unknown or malformed command '" << command << "' (type 'help')\n";
    return false;
}
