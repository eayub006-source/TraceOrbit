// Eshal Ayub's module tests: shipment lifecycle, cargo & inventory, vehicles,
// economics, custom data structures, trade optimization, persistence and the
// console application. Self-contained (no GoogleTest) so it runs on a clean checkout.

#include <algorithm>
#include <chrono>
#include <climits>
#include <random>
#include <stdexcept>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "Application.h"
#include "data_structures/DoublyLinkedList.h"
#include "data_structures/HashTable.h"
#include "data_structures/Stack.h"
#include "logistics/Economics.h"
#include "logistics/InputValidation.h"
#include "logistics/Inventory.h"
#include "logistics/LogisticsService.h"
#include "logistics/Marketplace.h"
#include "logistics/ProfitMaxHeap.h"
#include "logistics/ShipmentManager.h"
#include "logistics/TradeOptimizer.h"
#include "logistics/TransactionManager.h"
#include "logistics/VehicleManager.h"
#include "storage/FileManager.h"

namespace fs = std::filesystem;

// ----------------------------------------------------------------------------
// Minimal test harness
// ----------------------------------------------------------------------------
namespace {

int gChecks = 0;
int gFailures = 0;

void reportFailure(const char* file, int line, const std::string& message) {
    ++gFailures;
    std::cerr << file << ":" << line << ": " << message << "\n";
}

template <typename A, typename B>
void checkEqual(const A& actual, const B& expected, const char* expr, const char* file, int line) {
    ++gChecks;
    if (!(actual == expected)) {
        reportFailure(file, line, std::string("CHECK_EQ failed: ") + expr);
    }
}

void checkTrue(bool condition, const char* expr, const char* file, int line) {
    ++gChecks;
    if (!condition) reportFailure(file, line, std::string("CHECK failed: ") + expr);
}

#define CHECK(cond) checkTrue(static_cast<bool>(cond), #cond, __FILE__, __LINE__)
#define CHECK_EQ(a, b) checkEqual((a), (b), #a " == " #b, __FILE__, __LINE__)
// Expects a ValidationResult to be rejected with a given code and field.
#define CHECK_FAILS(result, expectedCode, expectedField)                                        \
    do {                                                                                        \
        ValidationResult _r = (result);                                                         \
        ++gChecks;                                                                              \
        if (_r.valid || _r.code != (expectedCode) || _r.field != (expectedField)) {             \
            std::ostringstream _os;                                                             \
            _os << "expected rejection " #expectedCode "/" #expectedField " from " #result       \
                << " (valid=" << _r.valid << ", code=" << static_cast<int>(_r.code)             \
                << ", field=" << _r.field << ", reason=" << _r.reason << ")";                   \
            reportFailure(__FILE__, __LINE__, _os.str());                                       \
        }                                                                                       \
    } while (0)
#define CHECK_OK(result)                                                                        \
    do {                                                                                        \
        ValidationResult _r = (result);                                                         \
        ++gChecks;                                                                              \
        if (!_r.valid) {                                                                        \
            reportFailure(__FILE__, __LINE__, std::string("expected OK from " #result ": ") +   \
                                                  _r.field + " - " + _r.reason);                \
        }                                                                                       \
    } while (0)

using TestFn = void (*)();
struct TestCase {
    const char* name;
    TestFn fn;
};
std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}
struct Registrar {
    Registrar(const char* name, TestFn fn) { registry().push_back({name, fn}); }
};
#define TEST(name)                                   \
    static void name();                              \
    static Registrar registrar_##name(#name, name);  \
    static void name()

// ----------------------------------------------------------------------------
// Fakes for the integration seams (routing and planet existence).
// ----------------------------------------------------------------------------
class FakeWorld : public IWorldLookup {
public:
    explicit FakeWorld(std::vector<int> planets) : planets_(std::move(planets)) {}
    bool planetExists(int planetID) const override {
        for (int planet : planets_) {
            if (planet == planetID) return true;
        }
        return false;
    }

private:
    std::vector<int> planets_;
};

struct RouteEntry {
    int source;
    int destination;
    RouteResult result;
};

class FakeRoutes : public IRouteProvider {
public:
    void add(int source, int destination, std::vector<int> path, long long fuel, long long minutes,
             long long cost, int version = 1) {
        RouteEntry entry{source, destination, RouteResult{}};
        entry.result.reachable = true;
        entry.result.pathLength = static_cast<int>(path.size());
        for (std::size_t i = 0; i < path.size(); ++i) entry.result.path[i] = path[i];
        entry.result.totalFuel = fuel;
        entry.result.totalTimeMinutes = minutes;
        entry.result.totalCost = cost;
        entry.result.networkVersion = version;
        entries_.push_back(entry);
    }

    RouteResult findRoute(int source, int destination, OptimizationMode) const override {
        for (const RouteEntry& entry : entries_) {
            if (entry.source == source && entry.destination == destination) return entry.result;
        }
        RouteResult unreachable{};
        unreachable.reachable = false;
        return unreachable;
    }

private:
    std::vector<RouteEntry> entries_;
};

// Planets used by the acceptance scenarios: Earth=1, Moon=2, Mars=4, Nova=5.
FakeWorld makeWorld() { return FakeWorld({1, 2, 3, 4, 5}); }

DoublyLinkedList<CargoRequest> cargoOf(std::initializer_list<std::pair<std::string, long long>> items) {
    DoublyLinkedList<CargoRequest> cargo;
    for (const auto& item : items) {
        CargoRequest request;
        request.resourceName = item.first;
        request.quantity = item.second;
        cargo.pushBack(request);
    }
    return cargo;
}

// Standard scenario: Iron (weight 5, book cost 65) sold at Mars for 200 per unit.
// Earth->Mars route: fuel 80, 120 minutes, transport cost 200.
// PRD economics: revenue 2000 - purchase 650 - transport 200 = expected net profit 1150.
struct Scenario {
    FakeWorld world = makeWorld();
    FakeRoutes routes;
    LogisticsService service{&routes, &world, nullptr};

    Scenario() {
        routes.add(1, 4, {1, 4}, 80, 120, 200);
        routes.add(2, 4, {2, 5, 4}, 60, 100, 350);  // Moon -> Mars reroute (expensive)
        CHECK_OK(service.registerResource("Iron", 5, 65));
        CHECK_OK(service.registerResource("Ore", 401, 1));
        CHECK_OK(service.registerResource("Brick", 400, 1));
        CHECK_OK(service.stockResource("Iron", 100));
        CHECK_OK(service.stockResource("Ore", 5));
        CHECK_OK(service.stockResource("Brick", 5));
        Vehicle v5;
        v5.vehicleID = 5;
        v5.capacity = 400;
        v5.fuelUnits = 500;
        CHECK_OK(service.addVehicle(v5));
        MarketQuote buyAtEarth{1, "Iron", 65, 0};
        MarketQuote sellAtMars{4, "Iron", 0, 200};
        CHECK_OK(service.setMarketQuote(buyAtEarth));
        CHECK_OK(service.setMarketQuote(sellAtMars));
        MarketQuote oreMars{4, "Ore", 1, 10};
        MarketQuote brickMars{4, "Brick", 1, 10};
        CHECK_OK(service.setMarketQuote(oreMars));
        CHECK_OK(service.setMarketQuote(brickMars));
    }
};

// Builds a temporary directory unique to this process.
fs::path makeTempDir(const std::string& name) {
    const long long stamp = static_cast<long long>(std::chrono::steady_clock::now().time_since_epoch().count());
    fs::path dir = fs::temp_directory_path() / ("traceorbit_eshal_" + name + "_" + std::to_string(stamp));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}


// ============================================================================
// Custom data structures
// ============================================================================

TEST(HashTable_InsertSearchUpdateRemove) {
    HashTable<std::string, int> table;
    CHECK(table.insert("Iron", 1));
    CHECK(table.insert("Copper", 2));
    CHECK_EQ(table.size(), static_cast<std::size_t>(2));
    CHECK(table.search("Iron") != nullptr);
    CHECK_EQ(*table.search("Iron"), 1);
    CHECK(table.update("Iron", 9));
    CHECK_EQ(*table.search("Iron"), 9);
    CHECK(table.remove("Copper"));
    CHECK(table.search("Copper") == nullptr);
    CHECK(table.contains("Iron"));
    CHECK(!table.contains("Copper"));
}

TEST(HashTable_DuplicateAndMissingKeys) {
    HashTable<std::string, int> table;
    CHECK(table.insert("Ore", 1));
    CHECK(!table.insert("Ore", 2));          // duplicate rejected, original kept
    CHECK_EQ(*table.search("Ore"), 1);
    CHECK(!table.update("Missing", 5));      // update requires existing key
    CHECK(!table.remove("Missing"));         // removing a missing key is a no-op
    CHECK(table.search("Missing") == nullptr);
    CHECK(table.insertOrUpdate("Ore", 7) == false);
    CHECK_EQ(*table.search("Ore"), 7);
    CHECK(table.insertOrUpdate("Gold", 3) == true);
    CHECK_EQ(table.size(), static_cast<std::size_t>(2));
}

// Returns `count` distinct keys that hash to the same bucket of `table`.
std::vector<std::string> collidingKeys(const HashTable<std::string, int>& table, std::size_t count) {
    std::vector<std::string> keys;
    const std::string seed = "planet-route-0";
    const std::size_t target = table.hashFunction(seed);
    for (int i = 0; keys.size() < count && i < 100000; ++i) {
        std::string candidate = "route-" + std::to_string(i);
        if (table.hashFunction(candidate) == target) keys.push_back(candidate);
    }
    return keys;
}

TEST(HashTable_DeliberateCollisionRemoveHeadMiddleTail) {
    // Three keys forced into one bucket (16 buckets, load factor stays below 0.75 so
    // no rehash occurs). Insertion prepends, so the chain is k3 (head) -> k2 -> k1 (tail).
    HashTable<std::string, int> probe(16);
    const std::vector<std::string> keys = collidingKeys(probe, 3);
    CHECK_EQ(keys.size(), static_cast<std::size_t>(3));
    const std::string a = keys[0], b = keys[1], c = keys[2];
    {
        HashTable<std::string, int> table(16);
        table.insert(a, 1);
        table.insert(b, 2);
        table.insert(c, 3);
        CHECK_EQ(table.bucketCount(), static_cast<std::size_t>(16));
        CHECK_EQ(table.hashFunction(a), table.hashFunction(c));
        CHECK_EQ(table.chainLength(a), static_cast<std::size_t>(3));
        CHECK_EQ(table.collisionCount(), static_cast<std::size_t>(2));
        CHECK(table.remove(c));  // head
        CHECK(table.search(a) != nullptr && table.search(b) != nullptr);
        CHECK(table.search(c) == nullptr);
        CHECK_EQ(table.chainLength(a), static_cast<std::size_t>(2));
    }
    {
        HashTable<std::string, int> table(16);
        table.insert(a, 1);
        table.insert(b, 2);
        table.insert(c, 3);
        CHECK(table.remove(b));  // middle
        CHECK(table.search(a) != nullptr && table.search(c) != nullptr);
        CHECK(table.search(b) == nullptr);
        CHECK_EQ(table.chainLength(a), static_cast<std::size_t>(2));
    }
    {
        HashTable<std::string, int> table(16);
        table.insert(a, 1);
        table.insert(b, 2);
        table.insert(c, 3);
        CHECK(table.remove(a));  // tail
        CHECK(table.search(b) != nullptr && table.search(c) != nullptr);
        CHECK(table.search(a) == nullptr);
        CHECK(!table.remove(a));
    }
}

TEST(HashTable_RehashKeepsEveryKeyReachable) {
    HashTable<std::string, int> table(4);
    const int count = 500;
    for (int i = 0; i < count; ++i) CHECK(table.insert("key" + std::to_string(i), i));
    CHECK(table.bucketCount() > 4);
    CHECK(table.getLoadFactor() <= 0.75);
    for (int i = 0; i < count; ++i) {
        const int* value = table.search("key" + std::to_string(i));
        CHECK(value != nullptr && *value == i);
    }
    table.rehash(7);
    CHECK_EQ(table.bucketCount(), static_cast<std::size_t>(7));
    for (int i = 0; i < count; ++i) CHECK(table.search("key" + std::to_string(i)) != nullptr);
    CHECK_EQ(table.size(), static_cast<std::size_t>(count));
}

TEST(HashTable_ClearCopyAndEmptyBehaviour) {
    HashTable<int, int> empty;
    CHECK(empty.empty());
    CHECK(empty.search(42) == nullptr);
    CHECK(!empty.remove(42));
    CHECK_EQ(empty.getLoadFactor(), 0.0);

    HashTable<int, int> table;
    table.insert(1, 10);
    table.insert(2, 20);
    HashTable<int, int> copy(table);
    CHECK_EQ(*copy.search(2), 20);
    table.clear();
    CHECK(table.empty());
    CHECK_EQ(*copy.search(1), 10);  // deep copy unaffected by clear
    HashTable<int, int> assigned;
    assigned = copy;
    CHECK_EQ(assigned.size(), static_cast<std::size_t>(2));
}

TEST(DoublyLinkedList_ForwardAndBackwardTraversal) {
    DoublyLinkedList<int> list;
    list.pushBack(2);
    list.pushBack(3);
    list.pushFront(1);
    std::vector<int> forward;
    list.traverseForward([&](int v) { forward.push_back(v); });
    CHECK(forward == (std::vector<int>{1, 2, 3}));
    std::vector<int> backward;
    list.traverseBackward([&](int v) { backward.push_back(v); });
    CHECK(backward == (std::vector<int>{3, 2, 1}));
    CHECK_EQ(*list.front(), 1);
    CHECK_EQ(*list.back(), 3);
    CHECK(list.insertAt(1, 9));
    CHECK_EQ(*list.at(1), 9);
    CHECK_EQ(*list.at(2), 2);
}

TEST(DoublyLinkedList_RemoveHeadMiddleTailAndEdgeCases) {
    DoublyLinkedList<int> list;
    CHECK(list.front() == nullptr);
    CHECK(!list.remove(1));
    CHECK(!list.removeAt(0));
    CHECK(list.insertAt(0, 5));     // insert into empty list
    CHECK(!list.insertAt(3, 7));    // out of range
    list.pushBack(6);
    list.pushBack(7);               // 5, 6, 7
    CHECK(list.remove(5));          // head
    CHECK_EQ(*list.front(), 6);
    CHECK(list.remove(7));          // tail
    CHECK_EQ(*list.back(), 6);
    CHECK(list.insertAt(1, 8));
    CHECK(list.insertAt(1, 9));     // middle: 6, 9, 8
    CHECK(list.remove(9));          // middle
    CHECK(list.removeAt(1));
    CHECK_EQ(list.size(), static_cast<std::size_t>(1));
    CHECK(list.find(6) != nullptr);
    CHECK(list.find(99) == nullptr);
    CHECK(list.remove(6));
    CHECK(list.empty());
    CHECK(list.back() == nullptr);
}

TEST(DoublyLinkedList_CopyMoveAndClear) {
    DoublyLinkedList<std::string> list;
    list.pushBack("alpha");
    list.pushBack("beta");
    DoublyLinkedList<std::string> copy(list);
    copy.pushBack("gamma");
    CHECK_EQ(list.size(), static_cast<std::size_t>(2));
    CHECK_EQ(copy.size(), static_cast<std::size_t>(3));
    DoublyLinkedList<std::string> moved(std::move(copy));
    CHECK_EQ(moved.size(), static_cast<std::size_t>(3));
    CHECK_EQ(copy.size(), static_cast<std::size_t>(0));  // moved-from list is empty
    list = moved;
    CHECK_EQ(*list.back(), std::string("gamma"));
    list.clear();
    CHECK(list.empty());
}

TEST(Stack_PushPopPeekGrowAndEmpty) {
    Stack<int> stack(1);
    int value = 0;
    CHECK(stack.isEmpty());
    CHECK(!stack.pop(value));
    CHECK(!stack.peek(value));
    for (int i = 1; i <= 50; ++i) stack.push(i);  // forces several growths
    CHECK_EQ(stack.size(), static_cast<std::size_t>(50));
    CHECK(stack.peek(value));
    CHECK_EQ(value, 50);
    CHECK(stack.pop(value));
    CHECK_EQ(value, 50);
    stack.clear();
    CHECK(stack.isEmpty());
}

TEST(ProfitMaxHeap_InsertExtractBuildAndTieBreak) {
    ProfitMaxHeap<TradeRecommendation, TradePrecedes> heap;
    TradeRecommendation empty;
    CHECK(!heap.extractMax(empty));
    CHECK(heap.isEmpty());

    const long long profits[] = {40, 10, 90, 70, 20, 90, 5};
    for (std::size_t i = 0; i < 7; ++i) {
        TradeRecommendation trade;
        trade.expectedNetProfit = profits[i];
        trade.originPlanetID = static_cast<int>(10 + i);
        trade.destinationPlanetID = 1;
        heap.insert(trade);
    }
    CHECK_EQ(heap.size(), static_cast<std::size_t>(7));
    TradeRecommendation top;
    CHECK(heap.peekMax(top));
    CHECK_EQ(top.expectedNetProfit, 90LL);
    // Tie on 90: lower origin planet ID (index 2 -> origin 12) must come first.
    CHECK(heap.extractMax(top));
    CHECK_EQ(top.originPlanetID, 12);
    CHECK(heap.extractMax(top));
    CHECK_EQ(top.originPlanetID, 15);
    long long previous = 1000000;
    while (heap.extractMax(top)) {
        CHECK(top.expectedNetProfit <= previous);
        previous = top.expectedNetProfit;
    }
    CHECK(heap.isEmpty());

    TradeRecommendation batch[5];
    for (int i = 0; i < 5; ++i) batch[i].expectedNetProfit = (i * 37) % 11;
    ProfitMaxHeap<TradeRecommendation, TradePrecedes> built(1);
    built.buildHeap(batch, 5);
    CHECK_EQ(built.size(), static_cast<std::size_t>(5));
    CHECK(built.extractMax(top));
    CHECK_EQ(top.expectedNetProfit, 8LL);
}

// ============================================================================
// Validation and economics
// ============================================================================

TEST(InputValidation_ShipmentIdentifiers) {
    int id = 0;
    CHECK_OK(InputValidation::parseShipmentID("S-101", id));
    CHECK_EQ(id, 101);
    CHECK_OK(InputValidation::parseShipmentID("107", id));
    CHECK_EQ(id, 107);
    CHECK_FAILS(InputValidation::parseShipmentID("", id), ValidationErrorCode::InvalidShipmentID, "shipmentID");
    CHECK_FAILS(InputValidation::parseShipmentID("S-", id), ValidationErrorCode::InvalidShipmentID, "shipmentID");
    CHECK_FAILS(InputValidation::parseShipmentID("S-0", id), ValidationErrorCode::InvalidShipmentID, "shipmentID");
    CHECK_FAILS(InputValidation::parseShipmentID("-5", id), ValidationErrorCode::InvalidShipmentID, "shipmentID");
    CHECK_FAILS(InputValidation::parseShipmentID("S-12x", id), ValidationErrorCode::InvalidShipmentID, "shipmentID");
    CHECK_FAILS(InputValidation::parseShipmentID("S-99999999999", id), ValidationErrorCode::InvalidShipmentID, "shipmentID");
}

TEST(InputValidation_CargoWeightCapacityBoundary) {
    // V-05 capacity 400: 10 Iron x 5 = 50 fits; 401 is rejected; 400 is accepted.
    CHECK_OK(InputValidation::validateCargoWeight(50, 400));
    CHECK_OK(InputValidation::validateCargoWeight(400, 400));
    CHECK_FAILS(InputValidation::validateCargoWeight(401, 400), ValidationErrorCode::OverweightCargo, "cargoWeight");
    CHECK_FAILS(InputValidation::validateCargoWeight(-1, 400), ValidationErrorCode::NegativeValue, "cargoWeight");
    CHECK_OK(InputValidation::validateCargoWeight(0, 400));  // empty cargo weighs nothing
}

TEST(InputValidation_CheckedArithmetic) {
    long long out = 0;
    CHECK(InputValidation::checkedMultiply(3000000000LL, 3000000000LL / 1000, out));
    CHECK(!InputValidation::checkedMultiply(4000000000000000000LL, 4, out));
    CHECK(!InputValidation::checkedMultiply(-4000000000000000000LL, 4, out));
    CHECK(InputValidation::checkedAdd(1, 2, out));
    CHECK_EQ(out, 3LL);
    CHECK(!InputValidation::checkedAdd(9223372036854775807LL, 1, out));
    long long parsed = 0;
    CHECK(InputValidation::parseInt64("-42", parsed));
    CHECK_EQ(parsed, -42LL);
    CHECK(!InputValidation::parseInt64("4 2", parsed));
    CHECK(!InputValidation::parseInt64("", parsed));
}

TEST(Economics_PurchaseRevenueAndExpectedNetProfitMatchesPrd) {
    DoublyLinkedList<CargoItem> cargo;
    CargoItem iron;
    iron.resourceName = "Iron";
    iron.quantity = 10;
    iron.unitWeight = 5;
    iron.bookUnitCost = 65;
    iron.marketUnitValue = 200;
    cargo.pushBack(iron);

    long long purchase = 0, revenue = 0, weight = 0;
    CHECK_OK(Economics::cargoPurchaseCost(cargo, purchase));
    CHECK_OK(Economics::cargoSellingRevenue(cargo, revenue));
    CHECK_OK(Economics::cargoWeight(cargo, weight));
    CHECK_EQ(purchase, 650LL);
    CHECK_EQ(revenue, 2000LL);
    CHECK_EQ(weight, 50LL);

    long long transport = 0;
    CHECK_OK(Economics::transportationCost(80, 2, 40, transport));  // 80*2 + 40
    CHECK_EQ(transport, 200LL);

    FinancialSummary summary;
    CHECK_OK(Economics::summarize(cargo, 200, 0, summary));
    CHECK_EQ(summary.grossProfit, 1350LL);
    CHECK_EQ(summary.netProfit, 1150LL);  // PRD expected net profit
    CHECK(summary.marginDefined);
    CHECK(summary.profitMargin > 57.4 && summary.profitMargin < 57.6);

    // Reroute: previous planned route 200 -> new actual 350 adds +150 expense.
    long long expense = 0;
    CHECK_OK(Economics::additionalRouteExpense(350, 200, expense));
    CHECK_EQ(expense, 150LL);
    long long net = 0;
    CHECK_OK(Economics::netProfit(2000, 650, 200, expense, net));
    CHECK_EQ(net, 1000LL);  // PRD post-reroute net profit
    CHECK_OK(Economics::additionalRouteExpense(150, 200, expense));
    CHECK_EQ(expense, -50LL);  // cheaper reroute is a saving
}

TEST(Economics_InvalidFinancialInputsAreRejected) {
    long long out = 0;
    CHECK_FAILS(Economics::netProfit(-1, 0, 0, 0, out), ValidationErrorCode::NegativeValue, "sellingRevenue");
    CHECK_FAILS(Economics::netProfit(10, -1, 0, 0, out), ValidationErrorCode::NegativeValue, "purchaseCost");
    CHECK_FAILS(Economics::netProfit(10, 1, -1, 0, out), ValidationErrorCode::NegativeValue, "transportCost");
    // Negative otherExpenses is a legitimate reroute saving, but only up to the
    // planned transport cost: the effective transport expense cannot go negative.
    CHECK_FAILS(Economics::netProfit(10, 1, 1, -2, out), ValidationErrorCode::NegativeValue, "otherExpenses");
    long long savingNet = 0;
    CHECK_OK(Economics::netProfit(10, 1, 5, -2, savingNet));
    CHECK_EQ(savingNet, 6LL);  // 10 - 1 - (5 - 2)
    CHECK_FAILS(Economics::grossProfit(-5, 0, out), ValidationErrorCode::NegativeValue, "sellingRevenue");
    CHECK_FAILS(Economics::transportationCost(-1, 1, 0, out), ValidationErrorCode::NegativeValue, "fuelUnits");
    CHECK_FAILS(Economics::transportationCost(1, -1, 0, out), ValidationErrorCode::NegativeValue, "fuelPricePerUnit");
    CHECK_FAILS(Economics::transportationCost(4000000000000000000LL, 4, 0, out), ValidationErrorCode::Overflow, "transportCost");
    CHECK_FAILS(Economics::additionalRouteExpense(-1, 0, out), ValidationErrorCode::NegativeValue, "newActualRouteCost");

    DoublyLinkedList<CargoItem> badCargo;
    CargoItem zeroQuantity;
    zeroQuantity.resourceName = "Iron";
    zeroQuantity.quantity = 0;
    badCargo.pushBack(zeroQuantity);
    CHECK_FAILS(Economics::cargoPurchaseCost(badCargo, out), ValidationErrorCode::NonPositiveQuantity, "quantity");
}

TEST(Economics_MarginDefinedOnlyWhenRevenuePositive) {
    double margin = 123.0;
    bool defined = true;
    CHECK_OK(Economics::profitMargin(50, 0, margin, defined));
    CHECK(!defined);
    CHECK_EQ(margin, 0.0);
    CHECK_OK(Economics::profitMargin(-50, 200, margin, defined));
    CHECK(defined);
    CHECK(margin > -25.01 && margin < -24.99);  // loss-making shipments have negative margin
}

// ============================================================================
// Inventory, vehicles and marketplace
// ============================================================================

TEST(Inventory_AllocateReleaseAndConsume) {
    Inventory inventory;
    CHECK_OK(inventory.registerResource("Iron", 5, 65));
    CHECK_OK(inventory.addStock("Iron", 12));
    CHECK_EQ(inventory.availableQuantity("Iron"), 12);

    CargoItem item;
    CHECK_OK(inventory.allocate("Iron", 10, 200, item));
    CHECK_EQ(item.quantity, 10);
    CHECK_EQ(item.unitWeight, 5LL);
    CHECK_EQ(inventory.availableQuantity("Iron"), 2);
    CHECK_FAILS(inventory.allocate("Iron", 3, 200, item), ValidationErrorCode::InsufficientStock, "quantity");

    CHECK_OK(inventory.releaseAllocation(item));
    CHECK_EQ(inventory.availableQuantity("Iron"), 12);
    CHECK_OK(inventory.allocate("Iron", 10, 200, item));
    CHECK_OK(inventory.consumeAllocation(item));
    CHECK_EQ(inventory.findResource("Iron")->stockQuantity, 2);
    CHECK_EQ(inventory.findResource("Iron")->reservedQuantity, 0);
    CHECK_FAILS(inventory.consumeAllocation(item), ValidationErrorCode::InsufficientStock, "quantity");
}

TEST(Inventory_InvalidAndDuplicateInputs) {
    Inventory inventory;
    CHECK_OK(inventory.registerResource("Iron", 5, 65));
    CHECK_FAILS(inventory.registerResource("Iron", 5, 65), ValidationErrorCode::DuplicateResource, "resourceName");
    CHECK_FAILS(inventory.registerResource("", 5, 65), ValidationErrorCode::InvalidName, "resourceName");
    CHECK_FAILS(inventory.registerResource("Gold", -1, 65), ValidationErrorCode::NegativeValue, "unitWeight");
    CHECK_FAILS(inventory.addStock("Iron", 0), ValidationErrorCode::NonPositiveQuantity, "quantity");
    CHECK_FAILS(inventory.addStock("Copper", 4), ValidationErrorCode::UnknownResource, "resourceName");
    CargoItem item;
    CHECK_FAILS(inventory.allocate("Iron", 1, 10, item), ValidationErrorCode::InsufficientStock, "quantity");
    CHECK_FAILS(inventory.allocate("Copper", 1, 10, item), ValidationErrorCode::UnknownResource, "resourceName");
    CHECK_FAILS(inventory.allocate("Iron", 1, -1, item), ValidationErrorCode::NegativeValue, "marketUnitValue");
    CHECK_EQ(inventory.availableQuantity("Nothing"), 0);
}

TEST(VehicleManager_CapacityAvailabilityAndRelease) {
    VehicleManager vehicles;
    Vehicle v5;
    v5.vehicleID = 5;
    v5.capacity = 400;
    v5.fuelUnits = 100;
    CHECK_OK(vehicles.addVehicle(v5));
    CHECK_FAILS(vehicles.addVehicle(v5), ValidationErrorCode::DuplicateRecord, "vehicleID");

    // Capacity boundary: 400 accepted, 401 rejected.
    CHECK_OK(vehicles.validateCapacity(5, 400));
    CHECK_FAILS(vehicles.validateCapacity(5, 401), ValidationErrorCode::OverweightCargo, "cargoWeight");
    CHECK_FAILS(vehicles.validateCapacity(9, 10), ValidationErrorCode::UnknownVehicle, "vehicleID");

    CHECK_OK(vehicles.assignShipment(5, 101));
    CHECK_FAILS(vehicles.assignShipment(5, 107), ValidationErrorCode::UnavailableVehicle, "vehicleID");
    CHECK_OK(vehicles.beginTransit(5, 101));
    CHECK_FAILS(vehicles.releaseVehicle(5, 107), ValidationErrorCode::InvalidStatus, "vehicleID");
    CHECK_OK(vehicles.releaseVehicle(5, 101));
    CHECK(vehicles.findVehicle(5)->isAvailable());

    CHECK_OK(vehicles.consumeFuel(5, 60));
    CHECK_FAILS(vehicles.consumeFuel(5, 60), ValidationErrorCode::InsufficientFuel, "fuelUnits");
    CHECK_OK(vehicles.refuel(5, 60));
    CHECK_EQ(vehicles.findVehicle(5)->fuelUnits, 100LL);
    CHECK_FAILS(vehicles.refuel(5, -1), ValidationErrorCode::NegativeValue, "fuelUnits");
}

TEST(Marketplace_QuotesSetUpdateRemoveAndValidation) {
    FakeWorld world = makeWorld();
    Marketplace market(&world);
    MarketQuote quote{1, "Iron", 65, 0};
    CHECK_OK(market.setQuote(quote));
    quote.buyPrice = 70;
    CHECK_OK(market.setQuote(quote));  // update in place
    CHECK_EQ(market.findQuote(1, "Iron")->buyPrice, 70LL);
    CHECK_EQ(market.size(), static_cast<std::size_t>(1));
    MarketQuote unknownPlanet{99, "Iron", 1, 1};
    CHECK_FAILS(market.setQuote(unknownPlanet), ValidationErrorCode::UnknownPlanet, "planetID");
    MarketQuote negative{1, "Iron", -1, 1};
    CHECK_FAILS(market.setQuote(negative), ValidationErrorCode::NegativeValue, "buyPrice");
    MarketQuote badName{1, "", 1, 1};
    CHECK_FAILS(market.setQuote(badName), ValidationErrorCode::InvalidName, "resourceName");
    CHECK_FAILS(market.removeQuote(2, "Iron"), ValidationErrorCode::MissingQuote, "quote");
    CHECK_OK(market.removeQuote(1, "Iron"));
    CHECK(market.findQuote(1, "Iron") == nullptr);
    CHECK(market.quotesForResource("Iron").empty());
}

// ============================================================================
// Ledger and trade optimization
// ============================================================================

TEST(TransactionManager_RecordRestoreAndTotals) {
    TransactionManager ledger;
    int id = 0;
    CHECK_OK(ledger.record(TransactionType::Purchase, 101, 650, 10, "cargo, purchase", id));
    CHECK_EQ(id, 1);
    CHECK_OK(ledger.record(TransactionType::Sale, 101, 2000, 130, "sale", id));
    CHECK_OK(ledger.record(TransactionType::RerouteExpense, 101, 150, 60, "reroute", id));
    CHECK_OK(ledger.record(TransactionType::RerouteExpense, 101, -50, 70, "saving", id));
    CHECK_FAILS(ledger.record(TransactionType::Sale, 101, -1, 0, "", id), ValidationErrorCode::NegativeValue, "amount");
    CHECK_FAILS(ledger.record(TransactionType::Sale, 0, 1, 0, "", id), ValidationErrorCode::InvalidShipmentID, "shipmentID");
    CHECK_EQ(ledger.size(), static_cast<std::size_t>(4));
    CHECK_EQ(ledger.totalByType(TransactionType::RerouteExpense), 100LL);
    CHECK_EQ(ledger.transactionIDsForShipment(101).size(), static_cast<std::size_t>(4));
    CHECK(ledger.transactionIDsForShipment(999).empty());
    CHECK_EQ(ledger.find(1)->description, std::string("cargo, purchase"));

    Transaction restored;
    restored.transactionID = 10;
    restored.shipmentID = 101;
    restored.type = TransactionType::OtherExpense;
    restored.amount = 5;
    CHECK_OK(ledger.restore(restored));
    CHECK_EQ(ledger.nextTransactionID(), 11);
    CHECK_FAILS(ledger.restore(restored), ValidationErrorCode::DuplicateRecord, "transactionID");
    ledger.clear();
    CHECK(ledger.find(1) == nullptr);
    CHECK_EQ(ledger.nextTransactionID(), 1);
}

TEST(TradeOptimizer_RanksByExpectedNetProfitWithFilters) {
    FakeWorld world = makeWorld();
    FakeRoutes routes;
    routes.add(1, 4, {1, 4}, 80, 120, 200);   // Earth -> Mars, cost 200
    routes.add(2, 4, {2, 4}, 30, 40, 50);     // Moon -> Mars, cost 50
    routes.add(4, 1, {4, 1}, 80, 120, 200);   // Mars -> Earth
    Marketplace market(&world);
    Inventory inventory;
    CHECK_OK(inventory.registerResource("Iron", 5, 65));
    CHECK_OK(market.setQuote(MarketQuote{1, "Iron", 65, 0}));
    CHECK_OK(market.setQuote(MarketQuote{2, "Iron", 60, 0}));
    CHECK_OK(market.setQuote(MarketQuote{4, "Iron", 0, 200}));
    CHECK_OK(market.setQuote(MarketQuote{3, "Iron", 0, 300}));  // planet 3 has no route

    TradeOptimizer optimizer(&routes, &market, &inventory);
    TradeRecommendation trade;
    // Earth -> Mars, 10 units: 2000 - 650 - 200 = 1150 (PRD value).
    CHECK_OK(optimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade));
    CHECK_EQ(trade.expectedNetProfit, 1150LL);
    CHECK_FAILS(optimizer.evaluateTrade(1, 3, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::RouteUnavailable, "route");
    CHECK_FAILS(optimizer.evaluateTrade(1, 1, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::InvalidRoute, "destinationPlanetID");
    CHECK_FAILS(optimizer.evaluateTrade(1, 4, "Iron", 0, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::NonPositiveQuantity, "quantity");

    DoublyLinkedList<TradeRecommendation> ranked;
    CHECK_OK(optimizer.recommend("Iron", 10, 400, OptimizationMode::MinimumFuel, 10, ranked));
    // Candidates: 2->4 (2000-600-50 = 1350), 1->4 (2000-650-200 = 1150) and 4->1 (0-0-200 = -200).
    // Planet 3 has no route, so pairs touching it are excluded.
    CHECK_EQ(ranked.size(), static_cast<std::size_t>(3));
    CHECK_EQ(ranked.front()->originPlanetID, 2);
    CHECK_EQ(ranked.front()->expectedNetProfit, 1350LL);
    CHECK_EQ(ranked.back()->expectedNetProfit, -200LL);  // 4->1: no sale price at Earth, still feasible
    long long previous = 1000000000LL;
    ranked.traverseForward([&](const TradeRecommendation& candidate) {
        CHECK(candidate.expectedNetProfit <= previous);
        previous = candidate.expectedNetProfit;
    });

    DoublyLinkedList<TradeRecommendation> topOne;
    CHECK_OK(optimizer.recommend("Iron", 10, 400, OptimizationMode::MinimumFuel, 1, topOne));
    CHECK_EQ(topOne.size(), static_cast<std::size_t>(1));

    // Capacity filter: 10 units weigh 50; a 40-capacity vehicle can carry none of them.
    DoublyLinkedList<TradeRecommendation> none;
    CHECK_OK(optimizer.recommend("Iron", 10, 40, OptimizationMode::MinimumFuel, 5, none));
    CHECK(none.empty());

    CHECK_FAILS(optimizer.recommend("Iron", 10, 400, OptimizationMode::MinimumFuel, 0, none),
                ValidationErrorCode::InvalidCount, "topK");
}

// ============================================================================
// Shipment management
// ============================================================================

TEST(ShipmentManager_CreateLookupDuplicateAndInvalidIds) {
    FakeWorld world = makeWorld();
    ShipmentManager shipments(&world);
    Shipment s;
    s.shipmentID = 101;
    s.sourceID = 1;
    s.destinationID = 4;
    CHECK_OK(shipments.createShipment(s));
    CHECK(shipments.findShipment(101) != nullptr);
    CHECK_EQ(shipments.findShipment(101)->status, ShipmentStatus::Created);
    CHECK_FAILS(shipments.createShipment(s), ValidationErrorCode::DuplicateShipmentID, "shipmentID");

    Shipment zeroID = s;
    zeroID.shipmentID = 0;
    CHECK_FAILS(shipments.createShipment(zeroID), ValidationErrorCode::InvalidShipmentID, "shipmentID");
    Shipment negativeID = s;
    negativeID.shipmentID = -7;
    CHECK_FAILS(shipments.createShipment(negativeID), ValidationErrorCode::InvalidShipmentID, "shipmentID");
    Shipment unknownSource = s;
    unknownSource.shipmentID = 102;
    unknownSource.sourceID = 77;
    CHECK_FAILS(shipments.createShipment(unknownSource), ValidationErrorCode::UnknownPlanet, "sourceID");
    Shipment unknownDestination = s;
    unknownDestination.shipmentID = 103;
    unknownDestination.destinationID = 88;
    CHECK_FAILS(shipments.createShipment(unknownDestination), ValidationErrorCode::UnknownPlanet, "destinationID");
    Shipment sameEnds = s;
    sameEnds.shipmentID = 104;
    sameEnds.destinationID = 1;
    CHECK_FAILS(shipments.createShipment(sameEnds), ValidationErrorCode::InvalidRoute, "destinationID");
    CHECK_EQ(shipments.size(), static_cast<std::size_t>(1));
    CHECK(shipments.findShipment(999) == nullptr);
}

TEST(ShipmentManager_LifecycleTransitionsAreEnforced) {
    CHECK(ShipmentManager::canTransition(ShipmentStatus::Created, ShipmentStatus::Assigned));
    CHECK(ShipmentManager::canTransition(ShipmentStatus::Arrived, ShipmentStatus::Delivered));
    CHECK(!ShipmentManager::canTransition(ShipmentStatus::Created, ShipmentStatus::Delivered));
    CHECK(!ShipmentManager::canTransition(ShipmentStatus::Dispatched, ShipmentStatus::Cancelled));
    CHECK(!ShipmentManager::canTransition(ShipmentStatus::Delivered, ShipmentStatus::Cancelled));
    CHECK(!ShipmentManager::canTransition(ShipmentStatus::Cancelled, ShipmentStatus::Created));
    CHECK(isTerminalShipmentStatus(ShipmentStatus::Delivered));
    CHECK(!isTerminalShipmentStatus(ShipmentStatus::InTransit));

    FakeWorld world = makeWorld();
    ShipmentManager shipments(&world);
    Shipment s;
    s.shipmentID = 200;
    s.sourceID = 1;
    s.destinationID = 4;
    s.plannedTravelMinutes = 120;
    CHECK_OK(shipments.createShipment(s));
    CHECK_FAILS(shipments.dispatch(200, 10), ValidationErrorCode::InvalidTransition, "status");
    CHECK_OK(shipments.assignVehicle(200, 5));
    CHECK_FAILS(shipments.assignVehicle(200, 6), ValidationErrorCode::InvalidTransition, "status");
    CHECK_FAILS(shipments.dispatch(200, -1), ValidationErrorCode::InvalidTime, "dispatchTimeMinutes");
    CHECK_OK(shipments.dispatch(200, 10));
    CHECK_EQ(shipments.findShipment(200)->expectedArrivalTimeMinutes, 130);
    CHECK_FAILS(shipments.markArrived(200, 20), ValidationErrorCode::InvalidTransition, "status");
    CHECK_OK(shipments.transition(200, ShipmentStatus::InTransit));
    CHECK_FAILS(shipments.markArrived(200, 5), ValidationErrorCode::InvalidTime, "arrivalTimeMinutes");
    CHECK_OK(shipments.markArrived(200, 130));
    CHECK_OK(shipments.transition(200, ShipmentStatus::Delivered));
    CHECK_FAILS(shipments.transition(200, ShipmentStatus::Cancelled), ValidationErrorCode::InvalidTransition, "status");
    CHECK_FAILS(shipments.transition(999, ShipmentStatus::Delivered), ValidationErrorCode::NotFound, "shipmentID");
}

TEST(ShipmentManager_RemovalRulesAndSortedQueries) {
    FakeWorld world = makeWorld();
    ShipmentManager shipments(&world);
    // IDs inserted out of order; queries must still come back sorted.
    const int ids[] = {107, 101, 104};
    for (int id : ids) {
        Shipment s;
        s.shipmentID = id;
        s.sourceID = 1;
        s.destinationID = 4;
        CHECK_OK(shipments.createShipment(s));
    }
    DoublyLinkedList<int> all = shipments.allShipmentIDs();
    CHECK_EQ(*all.at(0), 101);
    CHECK_EQ(*all.at(1), 104);
    CHECK_EQ(*all.at(2), 107);
    CHECK_OK(shipments.assignVehicle(104, 5));
    CHECK_OK(shipments.dispatch(104, 0));  // expected arrival = 0 + 0 planned minutes
    // A shipment dispatched at time 0 with zero planned travel is delayed at time 50.
    DoublyLinkedList<int> delayed = shipments.delayedShipmentIDs(50);
    CHECK_EQ(delayed.size(), static_cast<std::size_t>(1));
    CHECK_EQ(*delayed.front(), 104);
    CHECK(shipments.delayedShipmentIDs(0).empty());  // not yet past expected arrival

    CHECK_EQ(shipments.activeShipmentIDs().size(), static_cast<std::size_t>(3));
    CHECK(shipments.historyShipmentIDs().empty());

    CHECK_OK(shipments.removeShipment(101));           // Created -> deletable
    CHECK_FAILS(shipments.removeShipment(104), ValidationErrorCode::InvalidTransition, "status");  // dispatched = history
    CHECK_FAILS(shipments.removeShipment(999), ValidationErrorCode::NotFound, "shipmentID");
    CHECK_EQ(shipments.size(), static_cast<std::size_t>(2));
}

// ============================================================================
// Logistics service: lifecycle, capacity, reroute, undo/redo, atomicity
// ============================================================================

TEST(LogisticsService_FullLifecycleReleasesVehicleOnArrival) {
    Scenario fx;
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    const Shipment* shipment = fx.service.state().shipments.findShipment(101);
    CHECK_EQ(shipment->status, ShipmentStatus::Created);
    CHECK_EQ(shipment->expectedNetProfit, 1150LL);
    CHECK_EQ(shipment->netProfit, 1150LL);
    CHECK_EQ(fx.service.state().inventory.availableQuantity("Iron"), 90);

    CHECK_OK(fx.service.assignVehicle(101, 5));
    CHECK_EQ(fx.service.state().vehicles.findVehicle(5)->status, VehicleStatus::Assigned);
    CHECK_OK(fx.service.dispatchShipment(101, 30));
    CHECK_EQ(fx.service.state().vehicles.findVehicle(5)->status, VehicleStatus::InTransit);
    CHECK_EQ(fx.service.state().vehicles.findVehicle(5)->fuelUnits, 420LL);  // 500 - planned fuel 80
    CHECK_EQ(fx.service.state().shipments.findShipment(101)->expectedArrivalTimeMinutes, 150);
    CHECK_OK(fx.service.markInTransit(101));
    CHECK_FAILS(fx.service.markArrived(101, 10), ValidationErrorCode::InvalidTime, "arrivalTimeMinutes");
    CHECK_OK(fx.service.markArrived(101, 150));
    CHECK_EQ(fx.service.state().vehicles.findVehicle(5)->status, VehicleStatus::Available);  // released on arrival
    CHECK_OK(fx.service.markDelivered(101));
    CHECK_EQ(fx.service.state().inventory.findResource("Iron")->stockQuantity, 90);
    CHECK_EQ(fx.service.state().inventory.findResource("Iron")->reservedQuantity, 0);
    CHECK_EQ(fx.service.state().ledger.totalByType(TransactionType::Sale), 2000LL);
    CHECK_EQ(fx.service.state().ledger.totalByType(TransactionType::Purchase), 650LL);
    CHECK(fx.service.state().shipments.historyShipmentIDs().size() == 1);
    CHECK_FAILS(fx.service.deleteShipment(101), ValidationErrorCode::InvalidTransition, "status");
}

TEST(LogisticsService_CapacityAcceptsExactly400RejectsWeight401) {
    Scenario fx;
    // 10 Iron x 5 = 50 fits V-05.
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    CHECK_OK(fx.service.assignVehicle(101, 5));
    CHECK_OK(fx.service.cancelShipment(101));

    // Ore is 401 per unit: one unit weighs 401 and must be rejected by V-05 (capacity 400).
    CHECK_OK(fx.service.createShipment(102, 1, 4, cargoOf({{"Ore", 1}}), OptimizationMode::MinimumFuel));
    CHECK_FAILS(fx.service.assignVehicle(102, 5), ValidationErrorCode::OverweightCargo, "cargoWeight");
    CHECK_EQ(fx.service.state().shipments.findShipment(102)->status, ShipmentStatus::Created);  // rejection left no trace
    CHECK(fx.service.state().vehicles.findVehicle(5)->isAvailable());

    // Brick is 400 per unit: exactly 400 is accepted.
    CHECK_OK(fx.service.createShipment(103, 1, 4, cargoOf({{"Brick", 1}}), OptimizationMode::MinimumFuel));
    CHECK_OK(fx.service.assignVehicle(103, 5));
    CHECK_EQ(fx.service.state().shipments.findShipment(103)->status, ShipmentStatus::Assigned);
}

TEST(LogisticsService_RerouteAddsExpenseAndUpdatesNetProfit) {
    Scenario fx;
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    CHECK_OK(fx.service.assignVehicle(101, 5));
    CHECK_OK(fx.service.dispatchShipment(101, 0));
    CHECK_OK(fx.service.markInTransit(101));
    // Moon (2) -> Mars (4) reroute costs 350 instead of the planned 200: +150 expense.
    CHECK_OK(fx.service.rerouteShipment(101, 2, OptimizationMode::MinimumFuel, 60));
    const Shipment* shipment = fx.service.state().shipments.findShipment(101);
    CHECK_EQ(shipment->expectedNetProfit, 1150LL);  // forecast is immutable
    CHECK_EQ(shipment->otherExpenses, 150LL);
    CHECK_EQ(shipment->transportCost, 200LL);
    CHECK_EQ(shipment->netProfit, 1000LL);          // PRD post-reroute value
    CHECK_EQ(shipment->actualRoute.size(), static_cast<std::size_t>(3));
    CHECK_EQ(fx.service.state().ledger.totalByType(TransactionType::RerouteExpense), 150LL);
    CHECK_FAILS(fx.service.rerouteShipment(101, 77, OptimizationMode::MinimumFuel, 60),
                ValidationErrorCode::UnknownPlanet, "currentPlanetID");
    CHECK_FAILS(fx.service.rerouteShipment(101, 3, OptimizationMode::MinimumFuel, 60),
                ValidationErrorCode::RouteUnavailable, "route");
    CHECK_EQ(fx.service.state().shipments.findShipment(101)->netProfit, 1000LL);  // failed reroute changed nothing
}

TEST(LogisticsService_UndoRedoRestoresExactStateAndNewCommandClearsRedo) {
    Scenario fx;
    const std::string beforeShipment = FileManager::serializeState(fx.service.state());
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    const std::string afterCreate = FileManager::serializeState(fx.service.state());
    CHECK_OK(fx.service.assignVehicle(101, 5));
    const std::string afterAssign = FileManager::serializeState(fx.service.state());
    CHECK(afterCreate != beforeShipment);
    CHECK(afterAssign != afterCreate);

    CHECK_OK(fx.service.undo());  // undo assign
    CHECK_EQ(FileManager::serializeState(fx.service.state()), afterCreate);
    CHECK_OK(fx.service.undo());  // undo create
    CHECK_EQ(FileManager::serializeState(fx.service.state()), beforeShipment);
    CHECK_OK(fx.service.redo());
    CHECK_EQ(FileManager::serializeState(fx.service.state()), afterCreate);
    CHECK_OK(fx.service.redo());
    CHECK_EQ(FileManager::serializeState(fx.service.state()), afterAssign);
    CHECK(!fx.service.canRedo());

    // Undo once, then a new command: the redo branch must be cleared.
    CHECK_OK(fx.service.undo());
    CHECK(fx.service.canRedo());
    CHECK_OK(fx.service.cancelShipment(101));
    CHECK(!fx.service.canRedo());
    CHECK_FAILS(fx.service.redo(), ValidationErrorCode::NotFound, "history");
}

TEST(LogisticsService_FailedCommandLeavesStateAndHistoryUntouched) {
    Scenario fx;
    const std::string beforeCreate = FileManager::serializeState(fx.service.state());
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    const std::string before = FileManager::serializeState(fx.service.state());
    // Duplicate shipment ID: rejected, nothing changed, and no undo entry was added.
    CHECK_FAILS(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 5}}), OptimizationMode::MinimumFuel),
                ValidationErrorCode::DuplicateShipmentID, "shipmentID");
    CHECK_EQ(FileManager::serializeState(fx.service.state()), before);
    // Insufficient stock part-way through a multi-line cargo request rolls back the first line.
    CHECK_FAILS(fx.service.createShipment(102, 1, 4, cargoOf({{"Iron", 20}, {"Iron", 200}}), OptimizationMode::MinimumFuel),
                ValidationErrorCode::InsufficientStock, "quantity");
    CHECK_EQ(FileManager::serializeState(fx.service.state()), before);
    // One undo reverts exactly the successful create; the rejected commands left no entries.
    CHECK_OK(fx.service.undo());
    CHECK_EQ(FileManager::serializeState(fx.service.state()), beforeCreate);
}

TEST(LogisticsService_CancelReleasesReservationsAndDeleteRules) {
    Scenario fx;
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    CHECK_EQ(fx.service.state().inventory.availableQuantity("Iron"), 90);
    CHECK_OK(fx.service.assignVehicle(101, 5));
    CHECK_OK(fx.service.cancelShipment(101));  // before dispatch only
    CHECK_EQ(fx.service.state().inventory.availableQuantity("Iron"), 100);
    CHECK(fx.service.state().vehicles.findVehicle(5)->isAvailable());
    CHECK_FAILS(fx.service.cancelShipment(101), ValidationErrorCode::InvalidTransition, "status");
    CHECK_OK(fx.service.deleteShipment(101));
    CHECK(fx.service.state().shipments.findShipment(101) == nullptr);
    CHECK_FAILS(fx.service.deleteShipment(101), ValidationErrorCode::NotFound, "shipmentID");

    CHECK_OK(fx.service.createShipment(102, 1, 4, cargoOf({{"Iron", 5}}), OptimizationMode::MinimumFuel));
    CHECK_EQ(fx.service.state().inventory.availableQuantity("Iron"), 95);
    CHECK_OK(fx.service.deleteShipment(102));  // deleting a Created shipment releases its reservation
    CHECK_EQ(fx.service.state().inventory.availableQuantity("Iron"), 100);
}

TEST(LogisticsService_InvalidCreateInputsAndUnavailableRoutes) {
    FakeWorld world = makeWorld();
    FakeRoutes noRoutes;
    LogisticsService disconnected(&noRoutes, &world, nullptr);
    CHECK_OK(disconnected.registerResource("Iron", 5, 65));
    CHECK_OK(disconnected.stockResource("Iron", 10));
    CHECK_OK(disconnected.setMarketQuote(MarketQuote{4, "Iron", 0, 200}));
    CHECK_FAILS(disconnected.createShipment(101, 1, 4, cargoOf({{"Iron", 1}}), OptimizationMode::MinimumFuel),
                ValidationErrorCode::RouteUnavailable, "route");
    CHECK(disconnected.state().shipments.findShipment(101) == nullptr);
    CHECK_EQ(disconnected.state().inventory.availableQuantity("Iron"), 10);

    Scenario fx;
    CHECK_FAILS(fx.service.createShipment(201, 1, 4, DoublyLinkedList<CargoRequest>(), OptimizationMode::MinimumFuel),
                ValidationErrorCode::EmptyCargo, "cargo");
    CHECK_FAILS(fx.service.createShipment(202, 1, 4, cargoOf({{"Gold", 1}}), OptimizationMode::MinimumFuel),
                ValidationErrorCode::UnknownResource, "resourceName");
    CHECK_FAILS(fx.service.createShipment(203, 1, 4, cargoOf({{"Iron", 0}}), OptimizationMode::MinimumFuel),
                ValidationErrorCode::NonPositiveQuantity, "quantity");
    CHECK_FAILS(fx.service.createShipment(204, 1, 9, cargoOf({{"Iron", 1}}), OptimizationMode::MinimumFuel),
                ValidationErrorCode::UnknownPlanet, "destinationID");
    CHECK_OK(fx.service.setMarketQuote(MarketQuote{4, "Iron", 0, 200}));
    CHECK_FAILS(fx.service.createShipment(205, 1, 5, cargoOf({{"Iron", 1}}), OptimizationMode::MinimumFuel),
                ValidationErrorCode::RouteUnavailable, "route");
    CHECK_FAILS(fx.service.dispatchShipment(999, 0), ValidationErrorCode::NotFound, "shipmentID");
    CHECK_FAILS(fx.service.assignVehicle(205, 5), ValidationErrorCode::NotFound, "shipmentID");
}

TEST(LogisticsService_TradeRecommendationsUseSharedMarket) {
    Scenario fx;
    DoublyLinkedList<TradeRecommendation> ranked;
    CHECK_OK(fx.service.recommendTrades("Iron", 10, 400, OptimizationMode::MinimumFuel, 3, ranked));
    CHECK_EQ(ranked.size(), static_cast<std::size_t>(1));  // only Earth -> Mars has both quotes and a route
    CHECK_EQ(ranked.front()->expectedNetProfit, 1150LL);
    CHECK_OK(fx.service.setMarketQuote(MarketQuote{2, "Iron", 60, 0}));
    CHECK_OK(fx.service.recommendTrades("Iron", 10, 400, OptimizationMode::MinimumFuel, 3, ranked));
    CHECK_EQ(ranked.size(), static_cast<std::size_t>(2));
    CHECK_EQ(ranked.front()->originPlanetID, 1);      // 1150 beats Moon's 2000 - 600 - 350 = 1050
    CHECK_EQ(ranked.back()->expectedNetProfit, 1050LL);
}

// ============================================================================
// Persistence
// ============================================================================

TEST(FileManager_RoundTripIsExact) {
    Scenario fx;
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    CHECK_OK(fx.service.assignVehicle(101, 5));
    CHECK_OK(fx.service.dispatchShipment(101, 0));
    CHECK_OK(fx.service.markInTransit(101));
    CHECK_OK(fx.service.rerouteShipment(101, 2, OptimizationMode::MinimumFuel, 60));
    CHECK_OK(fx.service.createShipment(107, 1, 4, cargoOf({{"Iron", 4}}), OptimizationMode::MinimumFuel));
    fs::path dir = makeTempDir("roundtrip");
    CHECK_OK(FileManager::saveState(dir.string(), fx.service.state()));
    CHECK(fs::exists(dir / FileManager::kShipmentsFile));
    CHECK(fs::exists(dir / FileManager::kShipmentItemsFile));
    CHECK(fs::exists(dir / FileManager::kTransactionsFile));

    FakeWorld world = makeWorld();
    LogisticsState loaded(&world);
    CHECK_OK(FileManager::loadState(dir.string(), &world, loaded));
    CHECK_EQ(FileManager::serializeState(loaded), FileManager::serializeState(fx.service.state()));
    CHECK_EQ(loaded.shipments.findShipment(101)->netProfit, 1000LL);
    CHECK_EQ(loaded.shipments.findShipment(101)->actualRoute.size(), static_cast<std::size_t>(3));
    CHECK_EQ(loaded.inventory.findResource("Iron")->reservedQuantity, 14);
    CHECK_EQ(loaded.ledger.find(1)->type, TransactionType::Purchase);
    fs::remove_all(dir);
}

TEST(FileManager_DescriptionsWithCommasAndQuotesSurviveRoundTrip) {
    FakeWorld world = makeWorld();
    LogisticsState state(&world);
    // Transactions must reference an existing shipment (cross-file invariant).
    Shipment s101;
    s101.shipmentID = 101;
    s101.sourceID = 1;
    s101.destinationID = 4;
    CHECK_OK(state.shipments.createShipment(s101));
    int id = 0;
    CHECK_OK(state.ledger.record(TransactionType::OtherExpense, 101, 7, 12,
                                 "fee, \"priority\" handling", id));
    fs::path dir = makeTempDir("quoting");
    CHECK_OK(FileManager::saveState(dir.string(), state));
    LogisticsState loaded(&world);
    CHECK_OK(FileManager::loadState(dir.string(), &world, loaded));
    CHECK_EQ(loaded.ledger.find(1)->description, std::string("fee, \"priority\" handling"));
    CHECK_EQ(FileManager::csvEscape("plain"), std::string("plain"));
    CHECK_EQ(FileManager::csvEscape("a,b"), std::string("\"a,b\""));
    fs::remove_all(dir);
}

TEST(FileManager_EmptyStateAndMissingFiles) {
    FakeWorld world = makeWorld();
    LogisticsState empty(&world);
    fs::path dir = makeTempDir("empty");
    CHECK_OK(FileManager::saveState(dir.string(), empty));
    LogisticsState loaded(&world);
    CHECK_OK(FileManager::loadState(dir.string(), &world, loaded));
    CHECK_EQ(loaded.shipments.size(), static_cast<std::size_t>(0));
    CHECK_EQ(loaded.vehicles.size(), static_cast<std::size_t>(0));

    fs::path missing = dir / "does_not_exist";
    LogisticsState other(&world);
    CHECK_FAILS(FileManager::loadState(missing.string(), &world, other), ValidationErrorCode::PersistenceError, "vehicles.csv");
    fs::remove(dir / FileManager::kMarketFile);
    CHECK_FAILS(FileManager::loadState(dir.string(), &world, other), ValidationErrorCode::PersistenceError, FileManager::kMarketFile);
    fs::remove_all(dir);
}

TEST(FileManager_MalformedFilesAreRejectedWithLineNumbers) {
    FakeWorld world = makeWorld();
    LogisticsState state(&world);
    CHECK_OK(state.vehicles.addVehicle(Vehicle{5, 400, 100, VehicleStatus::Available, 0}));
    fs::path dir = makeTempDir("malformed");
    CHECK_OK(FileManager::saveState(dir.string(), state));

    // Wrong header.
    {
        std::ofstream out(dir / FileManager::kVehiclesFile);
        out << "id,cap\n5,400,100,Available,0\n";
    }
    LogisticsState loaded(&world);
    ValidationResult result = FileManager::loadState(dir.string(), &world, loaded);
    CHECK_FAILS(result, ValidationErrorCode::InvalidFormat, FileManager::kVehiclesFile + std::string(":1"));

    // Bad status token on line 2.
    {
        std::ofstream out(dir / FileManager::kVehiclesFile);
        out << "vehicle_id,capacity,fuel_units,status,active_shipment_id\n5,400,100,Flying,0\n";
    }
    result = FileManager::loadState(dir.string(), &world, loaded);
    CHECK(!result.valid);
    CHECK(result.reason.find("line 2") != std::string::npos);

    // Wrong field count.
    {
        std::ofstream out(dir / FileManager::kVehiclesFile);
        out << "vehicle_id,capacity,fuel_units,status,active_shipment_id\n5,400,100\n";
    }
    result = FileManager::loadState(dir.string(), &world, loaded);
    CHECK(!result.valid);
    CHECK(result.reason.find("expected 5 fields") != std::string::npos);

    // Non-numeric capacity.
    {
        std::ofstream out(dir / FileManager::kVehiclesFile);
        out << "vehicle_id,capacity,fuel_units,status,active_shipment_id\n5,big,100,Available,0\n";
    }
    result = FileManager::loadState(dir.string(), &world, loaded);
    CHECK(!result.valid);

    // Unterminated quote in transactions.
    CHECK_OK(FileManager::saveState(dir.string(), state));
    {
        std::ofstream out(dir / FileManager::kTransactionsFile);
        out << "transaction_id,shipment_id,type,amount,timestamp_minutes,description\n"
               "1,101,Sale,5,1,\"open quote\n";
    }
    result = FileManager::loadState(dir.string(), &world, loaded);
    CHECK(!result.valid);
    CHECK(result.reason.find("unterminated") != std::string::npos);

    // Reserved stock that no shipment holds must fail the cross-file check.
    CHECK_OK(FileManager::saveState(dir.string(), state));
    {
        std::ofstream out(dir / FileManager::kResourcesFile);
        out << "resource_name,unit_weight,book_unit_cost,stock_quantity,reserved_quantity\nIron,5,65,10,3\n";
    }
    result = FileManager::loadState(dir.string(), &world, loaded);
    CHECK_FAILS(result, ValidationErrorCode::PersistenceError, "reservedQuantity");
    fs::remove_all(dir);
}

// ============================================================================
// Application controller (console)
// ============================================================================

TEST(Application_ConsoleCommandsDriveServiceAndPersistence) {
    fs::path dir = makeTempDir("application");
    {
        std::ofstream planets(dir / "planets.csv");
        planets << "planet_id,name\n1,Earth\n2,Moon\n4,Mars\n";
    }
    Application app(dir.string());
    CHECK_OK(app.initialize());
    std::istringstream input(
        "resource Iron 5 65\n"
        "stock Iron 100\n"
        "vehicle 5 400 500\n"
        "quote 1 Iron 65 0\n"
        "quote 4 Iron 0 200\n"
        "create S-101 1 4 Iron:10\n"
        "create S-0 1 4 Iron:10\n"
        "undo\n"
        "status\n"
        "frobnicate\n"
        "save " + (dir / "saved").string() + "\n"
        "quit\n"
        "status\n");
    std::ostringstream output;
    CHECK_EQ(app.run(input, output), 0);
    const std::string text = output.str();
    CHECK(text.find("OK: resource Iron registered") != std::string::npos);
    CHECK(text.find("OK: quote saved") != std::string::npos);
    // No routing module is connected, so the shipment is refused rather than given a fabricated path.
    CHECK(text.find("ERROR [route]") != std::string::npos);
    CHECK(text.find("ERROR [shipmentID]") != std::string::npos);  // S-0 rejected
    CHECK(text.find("OK: undone") != std::string::npos);          // undoes the last quote (setup is in history)
    CHECK(text.find("ERROR [command]") != std::string::npos);     // unknown command
    CHECK(text.find("OK: state saved") != std::string::npos);
    // 'quit' stops processing: only the first status line was executed.
    CHECK(text.find("shipments=0") != std::string::npos);
    CHECK_EQ(text.find("shipments="), text.rfind("shipments="));
    CHECK(fs::exists(dir / "saved" / FileManager::kVehiclesFile));

    // Reload the saved state in a fresh application (planet IDs are read from planets.csv).
    fs::copy_file(dir / "planets.csv", dir / "saved" / "planets.csv");
    Application reloaded((dir / "saved").string());
    CHECK_OK(reloaded.initialize());
    std::istringstream reloadInput("status\nquit\n");
    std::ostringstream reloadOutput;
    CHECK_EQ(reloaded.run(reloadInput, reloadOutput), 0);
    CHECK(reloadOutput.str().find("vehicles=1") != std::string::npos);
    fs::remove_all(dir);
}

TEST(Application_RejectsPlanetsFileWithBadIdsAndRunsBeforeInit) {
    fs::path dir = makeTempDir("application_bad");
    {
        std::ofstream planets(dir / "planets.csv");
        planets << "planet_id,name\nEarth,Earth\n";
    }
    Application app(dir.string());
    ValidationResult init = app.initialize();
    CHECK(!init.valid);
    CHECK_EQ(init.code, ValidationErrorCode::InvalidFormat);

    Application notInitialized(dir.string());
    std::istringstream input("status\n");
    std::ostringstream output;
    CHECK_EQ(notInitialized.run(input, output), 1);
    CHECK(output.str().find("not initialized") != std::string::npos);
    fs::remove_all(dir);
}

}  // namespace

// ============================================================================
// Review fixes: copy safety, const traversal, argument validation, heap order
// ============================================================================

// Counts live instances and can be told to throw on a copy.
// gTrackedCopiesLeft == -1 means never throw; otherwise the copy that finds 0 throws.
int gTrackedLive = 0;
int gTrackedCopiesLeft = -1;

struct TrackedValue {
    int value;
    explicit TrackedValue(int v) : value(v) { ++gTrackedLive; }
    TrackedValue(const TrackedValue& other) : value(other.value) {
        if (gTrackedCopiesLeft == 0) throw std::runtime_error("copy failed");
        if (gTrackedCopiesLeft > 0) --gTrackedCopiesLeft;
        ++gTrackedLive;
    }
    TrackedValue& operator=(const TrackedValue& other) = default;
    ~TrackedValue() { --gTrackedLive; }
};

TEST(DoublyLinkedList_CopyConstructorIsExceptionSafe) {
    DoublyLinkedList<TrackedValue> source;
    for (int i = 0; i < 5; ++i) source.pushBack(TrackedValue(i));
    const int liveBefore = gTrackedLive;

    gTrackedCopiesLeft = 3;  // the first three elements copy, the fourth throws
    bool threw = false;
    try {
        DoublyLinkedList<TrackedValue> copy(source);
        (void)copy;
    } catch (const std::runtime_error&) {
        threw = true;
    }
    gTrackedCopiesLeft = -1;

    CHECK(threw);
    // Nodes allocated before the throw must have been released.
    CHECK_EQ(gTrackedLive, liveBefore);
    CHECK_EQ(source.size(), static_cast<std::size_t>(5));
    CHECK_EQ(source.front()->value, 0);
    CHECK_EQ(source.back()->value, 4);
}

TEST(DoublyLinkedList_ConstTraversalVisitsInOrder) {
    DoublyLinkedList<int> list;
    list.pushBack(1);
    list.pushBack(2);
    list.pushBack(3);
    const DoublyLinkedList<int>& view = list;
    std::vector<int> forward;
    std::vector<int> backward;
    view.traverseForward([&](int v) { forward.push_back(v); });
    view.traverseBackward([&](int v) { backward.push_back(v); });
    CHECK(forward == (std::vector<int>{1, 2, 3}));
    CHECK(backward == (std::vector<int>{3, 2, 1}));

    const DoublyLinkedList<int> empty;
    int visits = 0;
    empty.traverseForward([&](int) { ++visits; });
    empty.traverseBackward([&](int) { ++visits; });
    CHECK_EQ(visits, 0);
}

TEST(TradeOptimizer_ValidatesArgumentsBeforeReadingMarket) {
    FakeWorld world = makeWorld();
    FakeRoutes routes;
    Marketplace emptyMarket(&world);  // no quotes at all
    Inventory inventory;
    CHECK_OK(inventory.registerResource("Iron", 5, 65));
    TradeOptimizer optimizer(&routes, &emptyMarket, &inventory);
    DoublyLinkedList<TradeRecommendation> out;

    // Invalid arguments are reported even though no quote would ever be read.
    CHECK_FAILS(optimizer.recommend("Iron", 0, 400, OptimizationMode::MinimumFuel, 3, out),
                ValidationErrorCode::NonPositiveQuantity, "quantity");
    CHECK_FAILS(optimizer.recommend("Iron", -5, 400, OptimizationMode::MinimumFuel, 3, out),
                ValidationErrorCode::NonPositiveQuantity, "quantity");
    CHECK_FAILS(optimizer.recommend("", 10, 400, OptimizationMode::MinimumFuel, 3, out),
                ValidationErrorCode::InvalidName, "resourceName");
    CHECK_FAILS(optimizer.recommend("Gold", 10, 400, OptimizationMode::MinimumFuel, 3, out),
                ValidationErrorCode::UnknownResource, "resourceName");
    CHECK_FAILS(optimizer.recommend("Iron", 10, 400, OptimizationMode::MinimumFuel, 0, out),
                ValidationErrorCode::InvalidCount, "topK");
    CHECK_FAILS(optimizer.recommend("Iron", 10, 0, OptimizationMode::MinimumFuel, 3, out),
                ValidationErrorCode::NonPositiveQuantity, "vehicleCapacity");
    CHECK_FAILS(optimizer.recommend("Iron", 10, -400, OptimizationMode::MinimumFuel, 3, out),
                ValidationErrorCode::NonPositiveQuantity, "vehicleCapacity");
    CHECK_FAILS(optimizer.recommend("Iron", 10, 400, OptimizationMode::MinimumFuel, -1, out),
                ValidationErrorCode::InvalidCount, "topK");

    // Valid arguments against an empty market: no candidates and no error.
    CHECK_OK(optimizer.recommend("Iron", 10, 400, OptimizationMode::MinimumFuel, 3, out));
    CHECK(out.empty());
}

TEST(TradeOptimizer_RejectsNegativeRouteCostBeforeProfit) {
    FakeWorld world = makeWorld();
    FakeRoutes routes;
    routes.add(1, 4, {1, 4}, 80, 120, -5);  // corrupt route data
    Marketplace market(&world);
    Inventory inventory;
    CHECK_OK(inventory.registerResource("Iron", 5, 65));
    CHECK_OK(market.setQuote(MarketQuote{1, "Iron", 65, 0}));
    CHECK_OK(market.setQuote(MarketQuote{4, "Iron", 0, 200}));
    TradeOptimizer optimizer(&routes, &market, &inventory);

    TradeRecommendation trade;
    CHECK_FAILS(optimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::NegativeValue, "transportCost");
    DoublyLinkedList<TradeRecommendation> out;
    CHECK_FAILS(optimizer.recommend("Iron", 10, 400, OptimizationMode::MinimumFuel, 5, out),
                ValidationErrorCode::NegativeValue, "transportCost");

    // Ordering: the route cost is checked before trade arithmetic. Here the revenue
    // product would also overflow, so only an early route check reports NegativeValue.
    Marketplace hugePrice(&world);
    CHECK_OK(hugePrice.setQuote(MarketQuote{1, "Iron", 65, 0}));
    CHECK_OK(hugePrice.setQuote(MarketQuote{4, "Iron", 0, 5000000000000000000LL}));
    TradeOptimizer overflowOptimizer(&routes, &hugePrice, &inventory);
    TradeRecommendation overflowTrade;
    CHECK_FAILS(overflowOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel,
                                                overflowTrade),
                ValidationErrorCode::NegativeValue, "transportCost");
}

TEST(ProfitMaxHeap_ExtractsHighestProfitFirstWithDeterministicTies) {
    // Explicit tie case: equal profit resolves by origin, then destination, ascending.
    {
        ProfitMaxHeap<TradeRecommendation, TradePrecedes> heap;
        const int origins[] = {2, 1, 1};
        const int destinations[] = {1, 3, 2};
        for (int i = 0; i < 3; ++i) {
            TradeRecommendation trade;
            trade.expectedNetProfit = 50;
            trade.originPlanetID = origins[i];
            trade.destinationPlanetID = destinations[i];
            heap.insert(trade);
        }
        TradeRecommendation first, second, third;
        CHECK(heap.extractMax(first));
        CHECK(heap.extractMax(second));
        CHECK(heap.extractMax(third));
        CHECK(first.originPlanetID == 1 && first.destinationPlanetID == 2);
        CHECK(second.originPlanetID == 1 && second.destinationPlanetID == 3);
        CHECK(third.originPlanetID == 2 && third.destinationPlanetID == 1);
    }

    // Randomised: extraction order must equal the sorted TradePrecedes order.
    std::mt19937 rng(20270101u);
    for (int round = 0; round < 200; ++round) {
        const int count = 1 + static_cast<int>(rng() % 40);
        ProfitMaxHeap<TradeRecommendation, TradePrecedes> heap;
        std::vector<TradeRecommendation> inserted;
        for (int i = 0; i < count; ++i) {
            TradeRecommendation trade;
            trade.expectedNetProfit = static_cast<long long>(rng() % 7) - 3;  // many ties
            trade.originPlanetID = 1 + static_cast<int>(rng() % 3);
            trade.destinationPlanetID = 1 + static_cast<int>(rng() % 3);
            inserted.push_back(trade);
            heap.insert(trade);
        }
        std::sort(inserted.begin(), inserted.end(), TradePrecedes());
        bool matches = true;
        for (const TradeRecommendation& expected : inserted) {
            TradeRecommendation got;
            if (!heap.extractMax(got) || got.expectedNetProfit != expected.expectedNetProfit ||
                got.originPlanetID != expected.originPlanetID ||
                got.destinationPlanetID != expected.destinationPlanetID) {
                matches = false;
                break;
            }
        }
        TradeRecommendation extra;
        CHECK(matches);
        CHECK(!heap.extractMax(extra));
    }
}


// ============================================================================
// Review round 2: reroute economics, reroute overflow, cross-file consistency,
// console integer parsing and ledger integer limits.
// ============================================================================

// Scenario with three routes out of Moon(2) to Mars(4) so a cheaper reroute can
// be exercised: planned Earth->Mars costs 200, the first reroute (Moon->Mars)
// costs 350 (+150), a cheaper route from planet 3 costs 120, and a further one
// from planet 2 costs 500.
struct RerouteScenario {
    FakeWorld world = makeWorld();
    FakeRoutes routes;
    LogisticsService service{&routes, &world, nullptr};

    RerouteScenario() {
        routes.add(1, 4, {1, 4}, 80, 120, 200);  // planned: 200
        routes.add(2, 4, {2, 5, 4}, 60, 100, 350);  // Moon -> Mars: +150 vs planned
        routes.add(3, 4, {3, 4}, 20, 30, 120);     // cheaper route: -230 vs 350
        routes.add(5, 4, {5, 4}, 90, 90, 500);     // expensive route
        CHECK_OK(service.registerResource("Iron", 5, 65));
        CHECK_OK(service.stockResource("Iron", 100));
        Vehicle v5;
        v5.vehicleID = 5;
        v5.capacity = 400;
        v5.fuelUnits = 500;
        CHECK_OK(service.addVehicle(v5));
        CHECK_OK(service.setMarketQuote(MarketQuote{1, "Iron", 65, 0}));
        CHECK_OK(service.setMarketQuote(MarketQuote{4, "Iron", 0, 200}));
    }

    void dispatched101() {
        CHECK_OK(service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
        CHECK_OK(service.assignVehicle(101, 5));
        CHECK_OK(service.dispatchShipment(101, 0));
        CHECK_OK(service.markInTransit(101));
    }
};

TEST(Reroute_MoreExpensiveAndCheaperKeepFinancialInvariants) {
    RerouteScenario fx;
    fx.dispatched101();
    const Shipment* shipment = fx.service.state().shipments.findShipment(101);
    CHECK_EQ(shipment->transportCost, 200LL);   // planned cost is immutable
    CHECK_EQ(shipment->netProfit, 1150LL);      // PRD expected net profit

    // More expensive reroute: 200 -> 350 adds +150; PRD post-reroute net = 1000.
    CHECK_OK(fx.service.rerouteShipment(101, 2, OptimizationMode::MinimumFuel, 60));
    shipment = fx.service.state().shipments.findShipment(101);
    CHECK_EQ(shipment->actualRouteCost, 350LL);
    CHECK_EQ(shipment->otherExpenses, 150LL);
    CHECK_EQ(shipment->transportCost, 200LL);   // historical planned cost unchanged
    CHECK_EQ(shipment->netProfit, 1000LL);      // 2000 - 650 - 200 - 150
    CHECK_EQ(shipment->expectedNetProfit, 1150LL);
    CHECK_EQ(fx.service.state().ledger.totalByType(TransactionType::RerouteExpense), 150LL);

    // Cheaper reroute against the route in use: 350 -> 120 is a 230 saving.
    CHECK_OK(fx.service.rerouteShipment(101, 3, OptimizationMode::MinimumFuel, 120));
    shipment = fx.service.state().shipments.findShipment(101);
    CHECK_EQ(shipment->actualRouteCost, 120LL);
    CHECK_EQ(shipment->otherExpenses, -80LL);   // 150 - 230: legitimate saving
    CHECK_EQ(shipment->transportCost, 200LL);
    CHECK_EQ(shipment->netProfit, 1230LL);      // 2000 - 650 - 200 - (-80)
    CHECK_EQ(shipment->netProfit, shipment->sellingRevenue - shipment->purchaseCost -
                                      shipment->transportCost - shipment->otherExpenses);
    CHECK_EQ(fx.service.state().ledger.totalByType(TransactionType::RerouteExpense), -80LL);

    // Repeated reroutes measure against the immediately preceding actual cost:
    // 120 -> 500 adds +380, so the accumulated delta returns to +300.
    CHECK_OK(fx.service.rerouteShipment(101, 5, OptimizationMode::MinimumFuel, 180));
    shipment = fx.service.state().shipments.findShipment(101);
    CHECK_EQ(shipment->actualRouteCost, 500LL);
    CHECK_EQ(shipment->otherExpenses, 300LL);   // -80 + 380
    CHECK_EQ(shipment->netProfit, 850LL);
    CHECK_EQ(fx.service.state().ledger.totalByType(TransactionType::RerouteExpense), 300LL);
    CHECK_EQ(fx.service.state().ledger.size(), static_cast<std::size_t>(5));  // 2 dispatch + 3 reroutes

    // The accumulation is exactly reversed by an equal-cost reroute.
    CHECK_OK(fx.service.rerouteShipment(101, 3, OptimizationMode::MinimumFuel, 200));
    shipment = fx.service.state().shipments.findShipment(101);
    CHECK_EQ(shipment->otherExpenses, -80LL);   // 300 - 380
    CHECK_EQ(shipment->netProfit, 1230LL);
}

TEST(Economics_NegativeOtherExpensesIsRerouteSavingWithinBounds) {
    // Saving is allowed while the effective transport expense stays >= 0.
    long long net = 0;
    CHECK_OK(Economics::netProfit(2000, 650, 200, -80, net));
    CHECK_EQ(net, 1230LL);
    CHECK_OK(Economics::netProfit(2000, 650, 200, 150, net));
    CHECK_EQ(net, 1000LL);

    DoublyLinkedList<CargoItem> cargo;
    CargoItem iron;
    iron.resourceName = "Iron";
    iron.quantity = 10;
    iron.unitWeight = 5;
    iron.bookUnitCost = 65;
    iron.marketUnitValue = 200;
    cargo.pushBack(iron);

    FinancialSummary summary;
    CHECK_OK(Economics::summarize(cargo, 200, -80, summary));
    CHECK_EQ(summary.otherExpenses, -80LL);
    CHECK_EQ(summary.netProfit, 1230LL);

    // A saving larger than the planned transport cost implies a negative
    // effective transport expense and is still rejected.
    CHECK_FAILS(Economics::summarize(cargo, 200, -201, summary),
                ValidationErrorCode::NegativeValue, "otherExpenses");
    CHECK_FAILS(Economics::netProfit(10, 1, 5, -6, net), ValidationErrorCode::NegativeValue,
                "otherExpenses");
    // An unrelated negative purchase/revenue/transport cost is still rejected.
    CHECK_FAILS(Economics::netProfit(10, -1, 5, -2, net), ValidationErrorCode::NegativeValue,
                "purchaseCost");
    CHECK_FAILS(Economics::netProfit(10, 1, -5, 0, net), ValidationErrorCode::NegativeValue,
                "transportCost");
}

TEST(Reroute_RejectsNegativeExcessiveAndOverflowingTimesAtomically) {
    RerouteScenario fx;
    fx.dispatched101();
    const std::string beforeReroute = FileManager::serializeState(fx.service.state());

    // Negative route time.
    CHECK_FAILS(fx.service.rerouteShipment(101, 2, OptimizationMode::MinimumFuel, -1),
                ValidationErrorCode::InvalidTime, "timeMinutes");
    CHECK_EQ(FileManager::serializeState(fx.service.state()), beforeReroute);
    CHECK_EQ(fx.service.state().shipments.findShipment(101)->otherExpenses, 0LL);
    CHECK_EQ(fx.service.state().ledger.size(), static_cast<std::size_t>(2));

    // Route time beyond the supported int range is rejected before the cast.
    CHECK_FAILS(fx.service.rerouteShipment(101, 2, OptimizationMode::MinimumFuel, 2147483647),
                ValidationErrorCode::InvalidTime, "expectedArrivalTimeMinutes");
    CHECK_EQ(FileManager::serializeState(fx.service.state()), beforeReroute);

    // Near-INT_MAX overflow in the addition (planets include a huge route time).
    FakeWorld world = makeWorld();
    FakeRoutes huge;
    huge.add(1, 4, {1, 4}, 80, 2147483000LL, 200);   // planned travel fits in int
    huge.add(2, 4, {2, 4}, 10, 1000LL, 250);
    LogisticsService service(&huge, &world, nullptr);
    CHECK_OK(service.registerResource("Iron", 5, 65));
    CHECK_OK(service.stockResource("Iron", 100));
    Vehicle v5;
    v5.vehicleID = 5;
    v5.capacity = 400;
    v5.fuelUnits = 500;
    CHECK_OK(service.addVehicle(v5));
    CHECK_OK(service.setMarketQuote(MarketQuote{1, "Iron", 65, 0}));
    CHECK_OK(service.setMarketQuote(MarketQuote{4, "Iron", 0, 200}));
    CHECK_OK(service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    CHECK_OK(service.assignVehicle(101, 5));
    CHECK_OK(service.dispatchShipment(101, 0));
    const std::string hugeBeforeUnmarkInTransit = FileManager::serializeState(service.state());
    CHECK_OK(service.markInTransit(101));
    const std::string hugeBefore = FileManager::serializeState(service.state());
    // 2147483647 + 250 overflows int; the checked long long sum is 2147483897.
    CHECK_FAILS(service.rerouteShipment(101, 2, OptimizationMode::MinimumFuel, INT_MAX),
                ValidationErrorCode::InvalidTime, "expectedArrivalTimeMinutes");
    CHECK_EQ(FileManager::serializeState(service.state()), hugeBefore);
    // Undo once goes back exactly one successful command (markInTransit), so the
    // failed reroutes pushed no history entries and cannot be undone.
    CHECK_OK(service.undo());
    CHECK_EQ(service.state().shipments.findShipment(101)->status, ShipmentStatus::Dispatched);
    CHECK_EQ(FileManager::serializeState(service.state()), hugeBeforeUnmarkInTransit);
    CHECK(service.canRedo());

    // A route whose time cannot fit in int is rejected by the contract.
    FakeRoutes badTime;
    badTime.add(1, 4, {1, 4}, 80, 2147483648LL, 200);
    LogisticsService badService(&badTime, &world, nullptr);
    CHECK_OK(badService.registerResource("Iron", 5, 65));
    CHECK_OK(badService.stockResource("Iron", 100));
    CHECK_OK(badService.addVehicle(v5));
    CHECK_OK(badService.setMarketQuote(MarketQuote{4, "Iron", 0, 200}));
    CHECK_FAILS(badService.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}),
                                          OptimizationMode::MinimumFuel),
                ValidationErrorCode::InvalidTime, "totalTimeMinutes");

    // A negative route cost is rejected by the same contract.
    FakeRoutes badCost;
    badCost.add(1, 4, {1, 4}, 80, 120, -1);
    LogisticsService costService(&badCost, &world, nullptr);
    CHECK_OK(costService.registerResource("Iron", 5, 65));
    CHECK_OK(costService.stockResource("Iron", 100));
    CHECK_OK(costService.addVehicle(v5));
    CHECK_OK(costService.setMarketQuote(MarketQuote{4, "Iron", 0, 200}));
    CHECK_FAILS(costService.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}),
                                           OptimizationMode::MinimumFuel),
                ValidationErrorCode::NegativeValue, "totalCost");
}

namespace {

// Route provider that returns a canned (possibly corrupt) RouteResult.
class CannedRoutes : public IRouteProvider {
public:
    explicit CannedRoutes(const RouteResult& result) : result_(result) {}
    RouteResult findRoute(int, int, OptimizationMode) const override { return result_; }

private:
    RouteResult result_;
};

RouteResult reachableRoute(int source, int destination) {
    RouteResult route{};
    route.reachable = true;
    route.path[0] = source;
    route.path[1] = destination;
    route.pathLength = 2;
    route.totalFuel = 80;
    route.totalTimeMinutes = 120;
    route.totalCost = 200;
    route.networkVersion = 1;
    return route;
}

}  // namespace

TEST(TradeOptimizer_ValidatesWholeRouteContract) {
    FakeWorld world = makeWorld();
    Marketplace market(&world);
    Inventory inventory;
    CHECK_OK(inventory.registerResource("Iron", 5, 65));
    CHECK_OK(market.setQuote(MarketQuote{1, "Iron", 65, 0}));
    CHECK_OK(market.setQuote(MarketQuote{4, "Iron", 0, 200}));
    TradeRecommendation trade;

    // Sanity check: the canned route itself is valid and prices the PRD trade.
    CannedRoutes good(reachableRoute(1, 4));
    TradeOptimizer goodOptimizer(&good, &market, &inventory);
    CHECK_OK(goodOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade));
    CHECK_EQ(trade.expectedNetProfit, 1150LL);

    // Reachability is part of the contract.
    RouteResult unreachable = reachableRoute(1, 4);
    unreachable.reachable = false;
    CannedRoutes unreachableRoutes(unreachable);
    TradeOptimizer unreachableOptimizer(&unreachableRoutes, &market, &inventory);
    CHECK_FAILS(unreachableOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::RouteUnavailable, "route");

    // Path length must be within 1..MAX_PLANETS.
    RouteResult noPath = reachableRoute(1, 4);
    noPath.pathLength = 0;
    CannedRoutes zeroPath(noPath);
    TradeOptimizer zeroPathOptimizer(&zeroPath, &market, &inventory);
    CHECK_FAILS(zeroPathOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::InvalidRoute, "pathLength");

    RouteResult tooLong = reachableRoute(1, 4);
    tooLong.pathLength = MAX_PLANETS + 1;
    CannedRoutes overlong(tooLong);
    TradeOptimizer tooLongOptimizer(&overlong, &market, &inventory);
    CHECK_FAILS(tooLongOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::InvalidRoute, "pathLength");

    // Every planet on the path must be a positive ID.
    RouteResult zeroPlanet = reachableRoute(1, 4);
    zeroPlanet.path[1] = 0;
    CannedRoutes zeroPlanetRoutes(zeroPlanet);
    TradeOptimizer zeroPlanetOptimizer(&zeroPlanetRoutes, &market, &inventory);
    CHECK_FAILS(zeroPlanetOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::InvalidRoute, "path");

    // The path must join origin and destination.
    RouteResult wrongOrigin = reachableRoute(2, 4);
    CannedRoutes wrongOriginRoutes(wrongOrigin);
    TradeOptimizer wrongOriginOptimizer(&wrongOriginRoutes, &market, &inventory);
    CHECK_FAILS(wrongOriginOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::InvalidRoute, "originPlanetID");

    RouteResult wrongDestination = reachableRoute(1, 2);
    CannedRoutes wrongDestinationRoutes(wrongDestination);
    TradeOptimizer wrongDestinationOptimizer(&wrongDestinationRoutes, &market, &inventory);
    CHECK_FAILS(wrongDestinationOptimizer.evaluateTrade(1, 4, "Iron", 10,
                                                        OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::InvalidRoute, "destinationPlanetID");

    // Non-negative route metrics.
    RouteResult negativeFuel = reachableRoute(1, 4);
    negativeFuel.totalFuel = -1;
    CannedRoutes negativeFuelRoutes(negativeFuel);
    TradeOptimizer negativeFuelOptimizer(&negativeFuelRoutes, &market, &inventory);
    CHECK_FAILS(negativeFuelOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::NegativeValue, "totalFuel");

    RouteResult negativeTime = reachableRoute(1, 4);
    negativeTime.totalTimeMinutes = -1;
    CannedRoutes negativeTimeRoutes(negativeTime);
    TradeOptimizer negativeTimeOptimizer(&negativeTimeRoutes, &market, &inventory);
    CHECK_FAILS(negativeTimeOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::InvalidTime, "totalTimeMinutes");

    RouteResult hugeTime = reachableRoute(1, 4);
    hugeTime.totalTimeMinutes = static_cast<long long>(INT_MAX) + 1;
    CannedRoutes hugeTimeRoutes(hugeTime);
    TradeOptimizer hugeTimeOptimizer(&hugeTimeRoutes, &market, &inventory);
    CHECK_FAILS(hugeTimeOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::InvalidTime, "totalTimeMinutes");

    RouteResult negativeCost = reachableRoute(1, 4);
    negativeCost.totalCost = -5;
    CannedRoutes negativeCostRoutes(negativeCost);
    TradeOptimizer negativeCostOptimizer(&negativeCostRoutes, &market, &inventory);
    CHECK_FAILS(negativeCostOptimizer.evaluateTrade(1, 4, "Iron", 10, OptimizationMode::MinimumFuel, trade),
                ValidationErrorCode::NegativeValue, "transportCost");
}

TEST(FileManager_RejectsInconsistentCrossFileReferences) {
    FakeWorld world = makeWorld();

    // Build a valid state with one vehicle serving one dispatched shipment.
    Scenario fx;
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    CHECK_OK(fx.service.assignVehicle(101, 5));
    CHECK_OK(fx.service.dispatchShipment(101, 0));
    CHECK_OK(fx.service.markInTransit(101));
    fs::path dir = makeTempDir("crossfile");
    CHECK_OK(FileManager::saveState(dir.string(), fx.service.state()));
    LogisticsState loaded(&world);
    CHECK_OK(FileManager::loadState(dir.string(), &world, loaded));

    // Read the valid files, then corrupt one relationship at a time.
    auto readFile = [](const fs::path& path) {
        std::ifstream in(path);
        std::ostringstream buffer;
        buffer << in.rdbuf();
        return buffer.str();
    };
    const std::string vehiclesText = readFile(dir / FileManager::kVehiclesFile);
    const std::string shipmentsText = readFile(dir / FileManager::kShipmentsFile);
    auto writeFile = [](const fs::path& path, const std::string& text) {
        std::ofstream out(path);
        out << text;
    };
    auto reset = [&]() {
        writeFile(dir / FileManager::kVehiclesFile, vehiclesText);
        writeFile(dir / FileManager::kShipmentsFile, shipmentsText);
    };

    // 1. Shipment references a vehicle that does not exist.
    {
        std::string broken = shipmentsText;
        const std::string needle = ",5,InTransit,";
        const std::size_t at = broken.find(needle);
        CHECK(at != std::string::npos);
        broken.replace(at, needle.size(), ",99,InTransit,");
        writeFile(dir / FileManager::kShipmentsFile, broken);
        ValidationResult result = FileManager::loadState(dir.string(), &world, loaded);
        CHECK_FAILS(result, ValidationErrorCode::UnknownVehicle, std::string(FileManager::kShipmentsFile) + ":2 vehicleID");
        CHECK(result.reason.find("V-99") != std::string::npos);
        reset();
    }

    // 2. Vehicle points at a shipment that does not exist.
    {
        std::string broken = vehiclesText;
        const std::string needle = ",InTransit,101";
        const std::size_t at = broken.find(needle);
        CHECK(at != std::string::npos);
        broken.replace(at, needle.size(), ",InTransit,999");
        writeFile(dir / FileManager::kVehiclesFile, broken);
        ValidationResult result = FileManager::loadState(dir.string(), &world, loaded);
        CHECK_FAILS(result, ValidationErrorCode::NotFound, std::string(FileManager::kVehiclesFile) + ":2 activeShipmentID");
        reset();
    }

    // 3. Vehicle is Available but its shipment is still InTransit: statuses disagree.
    {
        std::string broken = vehiclesText;
        const std::string needle = ",InTransit,101";
        const std::size_t at = broken.find(needle);
        CHECK(at != std::string::npos);
        broken.replace(at, needle.size(), ",Available,0");
        writeFile(dir / FileManager::kVehiclesFile, broken);
        ValidationResult result = FileManager::loadState(dir.string(), &world, loaded);
        CHECK(!result.valid);
        CHECK(result.field == std::string(FileManager::kShipmentsFile) + ":2 vehicleID");
        reset();
    }

    // 4. Shipment vehicle does not point back at the vehicle that claims it.
    {
        Scenario two;
        CHECK_OK(two.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
        CHECK_OK(two.service.assignVehicle(101, 5));
        CHECK_OK(two.service.dispatchShipment(101, 0));
        CHECK_OK(two.service.markInTransit(101));
        fs::path dirTwo = makeTempDir("crossfile_two");
        CHECK_OK(FileManager::saveState(dirTwo.string(), two.service.state()));
        // A second, existing vehicle claims the same active shipment while the
        // shipment itself still references vehicle 5: the two directions disagree.
        std::string brokenVeh = readFile(dirTwo / FileManager::kVehiclesFile);
        brokenVeh += "6,400,500,InTransit,101\n";
        writeFile(dirTwo / FileManager::kVehiclesFile, brokenVeh);
        ValidationResult result = FileManager::loadState(dirTwo.string(), &world, loaded);
        CHECK(!result.valid);
        CHECK(result.field == std::string(FileManager::kVehiclesFile) + ":3 activeShipmentID");
        fs::remove_all(dirTwo);
    }

    // 5. Two active shipments both claiming the same vehicle.
    {
        Scenario two;
        CHECK_OK(two.service.createShipment(101, 1, 4, cargoOf({{"Iron", 5}}), OptimizationMode::MinimumFuel));
        CHECK_OK(two.service.createShipment(102, 1, 4, cargoOf({{"Iron", 5}}), OptimizationMode::MinimumFuel));
        CHECK_OK(two.service.assignVehicle(101, 5));
        CHECK_OK(two.service.dispatchShipment(101, 0));
        fs::path dirTwo = makeTempDir("crossfile_dup");
        CHECK_OK(FileManager::saveState(dirTwo.string(), two.service.state()));
        // Make shipment 102 also claim vehicle 5 (Assigned with vehicle 5).
        std::string shipText = readFile(dirTwo / FileManager::kShipmentsFile);
        const std::size_t lineStart = shipText.find("102,1,4,0,Created");
        CHECK(lineStart != std::string::npos);
        shipText.replace(lineStart, std::string("102,1,4,0,Created").size(), "102,1,4,5,Assigned");
        writeFile(dirTwo / FileManager::kShipmentsFile, shipText);
        ValidationResult result = FileManager::loadState(dirTwo.string(), &world, loaded);
        CHECK(!result.valid);
        CHECK(result.field.find(std::string(FileManager::kShipmentsFile) + ":3") == 0);
        CHECK(result.field.find("vehicleID") != std::string::npos);
        fs::remove_all(dirTwo);
    }

    // 6. A transaction that references an unknown shipment.
    {
        Scenario two;
        CHECK_OK(two.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
        fs::path dirTwo = makeTempDir("crossfile_tx");
        CHECK_OK(FileManager::saveState(dirTwo.string(), two.service.state()));
        std::string txText = readFile(dirTwo / FileManager::kTransactionsFile);
        // Append a transaction for a shipment that was never saved.
        txText += "1,999,Purchase,100,0,orphan\n";
        writeFile(dirTwo / FileManager::kTransactionsFile, txText);
        ValidationResult result = FileManager::loadState(dirTwo.string(), &world, loaded);
        CHECK_FAILS(result, ValidationErrorCode::NotFound, std::string(FileManager::kTransactionsFile) + ":2 shipmentID");
        CHECK(result.reason.find("S-999") != std::string::npos);
        fs::remove_all(dirTwo);
    }

    reset();
    fs::remove_all(dir);
}

TEST(FileManager_RoundTripsTerminalShipmentsWithHistoricalVehicles) {
    // A delivered shipment keeps its vehicle ID for history while the vehicle is
    // released and may serve a newer shipment. Such a state is valid and must
    // round-trip exactly (the cross-file check only ties active lifecycles).
    Scenario fx;
    CHECK_OK(fx.service.createShipment(101, 1, 4, cargoOf({{"Iron", 10}}), OptimizationMode::MinimumFuel));
    CHECK_OK(fx.service.assignVehicle(101, 5));
    CHECK_OK(fx.service.dispatchShipment(101, 0));
    CHECK_OK(fx.service.markInTransit(101));
    CHECK_OK(fx.service.markArrived(101, 120));
    CHECK_OK(fx.service.markDelivered(101));  // vehicle 5 released, shipment keeps vehicleID 5
    CHECK_EQ(fx.service.state().shipments.findShipment(101)->vehicleID, 5);
    CHECK(fx.service.state().vehicles.findVehicle(5)->isAvailable());

    // A second shipment now uses the same vehicle while the delivered one still
    // references it historically.
    CHECK_OK(fx.service.createShipment(102, 1, 4, cargoOf({{"Iron", 4}}), OptimizationMode::MinimumFuel));
    CHECK_OK(fx.service.assignVehicle(102, 5));
    CHECK_OK(fx.service.dispatchShipment(102, 30));
    CHECK_OK(fx.service.markInTransit(102));
    CHECK_OK(fx.service.rerouteShipment(102, 2, OptimizationMode::MinimumFuel, 40));

    fs::path dir = makeTempDir("history_vehicle");
    CHECK_OK(FileManager::saveState(dir.string(), fx.service.state()));
    FakeWorld world = makeWorld();
    LogisticsState loaded(&world);
    CHECK_OK(FileManager::loadState(dir.string(), &world, loaded));
    CHECK_EQ(FileManager::serializeState(loaded), FileManager::serializeState(fx.service.state()));
    CHECK_EQ(loaded.shipments.findShipment(101)->status, ShipmentStatus::Delivered);
    CHECK_EQ(loaded.shipments.findShipment(101)->vehicleID, 5);
    CHECK_EQ(loaded.vehicles.findVehicle(5)->activeShipmentID, 102);
    CHECK_EQ(loaded.vehicles.findVehicle(5)->status, VehicleStatus::InTransit);
    fs::remove_all(dir);

    // A cancelled shipment also holds no vehicle and round-trips.
    Scenario cancelled;
    CHECK_OK(cancelled.service.createShipment(201, 1, 4, cargoOf({{"Iron", 6}}), OptimizationMode::MinimumFuel));
    CHECK_OK(cancelled.service.assignVehicle(201, 5));
    CHECK_OK(cancelled.service.cancelShipment(201));
    fs::path dirTwo = makeTempDir("history_cancelled");
    CHECK_OK(FileManager::saveState(dirTwo.string(), cancelled.service.state()));
    LogisticsState loadedTwo(&world);
    CHECK_OK(FileManager::loadState(dirTwo.string(), &world, loadedTwo));
    CHECK_EQ(FileManager::serializeState(loadedTwo), FileManager::serializeState(cancelled.service.state()));
    CHECK(loadedTwo.vehicles.findVehicle(5)->isAvailable());
    fs::remove_all(dirTwo);
}

TEST(Application_RejectsOutOfRangeTimeArgumentsWithoutTruncation) {
    fs::path dir = makeTempDir("application_range");
    {
        std::ofstream planets(dir / "planets.csv");
        planets << "planet_id,name\n1,Earth\n2,Moon\n4,Mars\n";
    }
    Application app(dir.string());
    CHECK_OK(app.initialize());
    // All three time arguments accept only int values. The 2147483900 values
    // would wrap to a small negative/positive int if they were truncated.
    std::istringstream input(
        "dispatch S-101 2147483900\n"
        "dispatch S-101 99999999999\n"
        "dispatch S-101 -5\n"
        "arrive S-101 2147483900\n"
        "arrive S-101 99999999999\n"
        "reroute S-101 2 2147483900\n"
        "reroute S-101 2 99999999999\n"
        "dispatch S-101 2147483647\n"
        "quit\n");
    std::ostringstream output;
    CHECK_EQ(app.run(input, output), 0);
    const std::string text = output.str();
    CHECK(text.find("ERROR [dispatchTimeMinutes]: dispatchTimeMinutes is out of range") != std::string::npos);
    CHECK(text.find("ERROR [arrivalTimeMinutes]: arrivalTimeMinutes is out of range") != std::string::npos);
    CHECK(text.find("ERROR [timeMinutes]: timeMinutes is out of range") != std::string::npos);
    // 99999999999 is out of range, not an integer error.
    CHECK(text.find("must be an integer") == std::string::npos);
    // Negative values are rejected by the parser as well (no truncation to a
    // different value): they reach the service and fail on field time.
    CHECK(text.find("ERROR [dispatchTimeMinutes]") != std::string::npos);
    // INT_MAX itself parses; the shipment does not exist, so the error is about
    // the shipment lookup, proving the argument was accepted, not truncated.
    CHECK(text.find("ERROR [shipmentID]: shipment S-101 does not exist") != std::string::npos);
    fs::remove_all(dir);
}

TEST(TransactionManager_HandlesMaxIDAndPreviewOverflow) {
    TransactionManager ledger;
    Transaction atMax;
    atMax.transactionID = INT_MAX;
    atMax.shipmentID = 101;
    atMax.type = TransactionType::Sale;
    atMax.amount = 10;
    atMax.timestampMinutes = 1;
    CHECK(ledger.canRecord());
    CHECK_OK(ledger.restore(atMax));
    CHECK_EQ(ledger.nextTransactionID(), INT_MAX);  // no wrap to a negative ID
    CHECK(!ledger.canRecord());

    int id = 0;
    CHECK_FAILS(ledger.record(TransactionType::Sale, 101, 5, 2, "after max", id),
                ValidationErrorCode::Overflow, "transactionID");
    CHECK_EQ(ledger.size(), static_cast<std::size_t>(1));  // ledger unchanged
    CHECK_EQ(ledger.totalByType(TransactionType::Sale), 10LL);
    CHECK(ledger.find(INT_MAX) != nullptr);

    // The ID boundary does not corrupt the ledger after a clear.
    ledger.clear();
    CHECK(ledger.canRecord());
    CHECK_EQ(ledger.nextTransactionID(), 1);
    CHECK_OK(ledger.record(TransactionType::Sale, 101, 5, 2, "fresh", id));
    CHECK_EQ(id, 1);

    // Accumulating totals must not silently overflow: a restore that would push
    // the per-type total past LLONG_MAX is rejected and changes nothing.
    TransactionManager big;
    Transaction first;
    first.transactionID = 1;
    first.shipmentID = 101;
    first.type = TransactionType::Sale;
    first.amount = LLONG_MAX - 10;
    first.timestampMinutes = 1;
    CHECK_OK(big.restore(first));
    Transaction second;
    second.transactionID = 2;
    second.shipmentID = 101;
    second.type = TransactionType::Sale;
    second.amount = 100;
    second.timestampMinutes = 2;
    CHECK_FAILS(big.restore(second), ValidationErrorCode::Overflow, "amount");
    CHECK_EQ(big.size(), static_cast<std::size_t>(1));
    CHECK_EQ(big.totalByType(TransactionType::Sale), LLONG_MAX - 10);

    // Recording the same overflowing amount is rejected too.
    CHECK_FAILS(big.record(TransactionType::Sale, 101, 100, 3, "overflow", id),
                ValidationErrorCode::Overflow, "amount");
    CHECK_EQ(big.size(), static_cast<std::size_t>(1));

    // A different type still accumulates normally.
    CHECK_OK(big.record(TransactionType::Purchase, 101, 100, 3, "fine", id));
    CHECK_EQ(big.totalByType(TransactionType::Purchase), 100LL);

    // A negative reroute saving that would underflow the total is rejected.
    TransactionManager savings;
    Transaction saving;
    saving.transactionID = 1;
    saving.shipmentID = 101;
    saving.type = TransactionType::RerouteExpense;
    saving.amount = LLONG_MIN;
    saving.timestampMinutes = 1;
    CHECK_OK(savings.restore(saving));
    Transaction moreSaving;
    moreSaving.transactionID = 2;
    moreSaving.shipmentID = 101;
    moreSaving.type = TransactionType::RerouteExpense;
    moreSaving.amount = -1;
    moreSaving.timestampMinutes = 2;
    CHECK_FAILS(savings.restore(moreSaving), ValidationErrorCode::Overflow, "amount");
    CHECK_EQ(savings.totalByType(TransactionType::RerouteExpense), LLONG_MIN);
}

TEST(FileManager_LoadsLedgerWithIntMaxTransactionID) {
    FakeWorld world = makeWorld();
    LogisticsState state(&world);
    Shipment s;
    s.shipmentID = 101;
    s.sourceID = 1;
    s.destinationID = 4;
    CHECK_OK(state.shipments.createShipment(s));
    Transaction last;
    last.transactionID = INT_MAX;
    last.shipmentID = 101;
    last.type = TransactionType::Sale;
    last.amount = 5;
    last.timestampMinutes = 1;
    CHECK_OK(state.ledger.restore(last));
    fs::path dir = makeTempDir("ledger_max");
    CHECK_OK(FileManager::saveState(dir.string(), state));
    LogisticsState loaded(&world);
    CHECK_OK(FileManager::loadState(dir.string(), &world, loaded));
    CHECK_EQ(loaded.ledger.size(), static_cast<std::size_t>(1));
    CHECK_EQ(loaded.ledger.find(INT_MAX)->amount, 5LL);
    CHECK(!loaded.ledger.canRecord());
    fs::remove_all(dir);
}


int main() {
    int failedTests = 0;
    for (const TestCase& test : registry()) {
        const int failuresBefore = gFailures;
        test.fn();
        const bool passed = gFailures == failuresBefore;
        std::cout << (passed ? "[ PASS ] " : "[ FAIL ] ") << test.name << "\n";
        if (!passed) ++failedTests;
    }
    std::cout << "\n" << registry().size() << " tests, " << gChecks << " checks, " << gFailures
              << " failed check(s), " << failedTests << " failing test(s)\n";
    return failedTests == 0 ? 0 : 1;
}
