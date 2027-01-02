#include "logistics/TradeOptimizer.h"

#include "logistics/Economics.h"
#include "logistics/InputValidation.h"
#include "logistics/ProfitMaxHeap.h"

bool TradePrecedes::operator()(const TradeRecommendation& a, const TradeRecommendation& b) const {
    if (a.expectedNetProfit != b.expectedNetProfit) return a.expectedNetProfit > b.expectedNetProfit;
    if (a.originPlanetID != b.originPlanetID) return a.originPlanetID < b.originPlanetID;
    return a.destinationPlanetID < b.destinationPlanetID;
}

ValidationResult TradeOptimizer::evaluateTrade(int originPlanetID, int destinationPlanetID,
                                               const std::string& resourceName, long long quantity,
                                               OptimizationMode mode,
                                               TradeRecommendation& outTrade) const {
    ValidationResult check = InputValidation::validatePositiveID("originPlanetID", originPlanetID);
    if (!check.valid) return check;
    check = InputValidation::validatePositiveID("destinationPlanetID", destinationPlanetID);
    if (!check.valid) return check;
    if (originPlanetID == destinationPlanetID) {
        return ValidationResult::fail(ValidationErrorCode::InvalidRoute, "destinationPlanetID",
                                      "origin and destination must differ");
    }
    check = InputValidation::validateQuantity(quantity);
    if (!check.valid) return check;
    check = InputValidation::validateResourceName(resourceName);
    if (!check.valid) return check;
    if (routes_ == nullptr || market_ == nullptr || inventory_ == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::NotConnected, "optimizer",
                                      "trade optimizer dependencies are not connected");
    }

    const MarketQuote* buyQuote = market_->findQuote(originPlanetID, resourceName);
    if (buyQuote == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::MissingQuote, "originPlanetID",
                                      "no market quote for '" + resourceName + "' at origin");
    }
    const MarketQuote* sellQuote = market_->findQuote(destinationPlanetID, resourceName);
    if (sellQuote == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::MissingQuote, "destinationPlanetID",
                                      "no market quote for '" + resourceName + "' at destination");
    }
    const ResourceRecord* record = inventory_->findResource(resourceName);
    if (record == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownResource, "resourceName",
                                      "resource '" + resourceName + "' is not registered");
    }

    RouteResult route = routes_->findRoute(originPlanetID, destinationPlanetID, mode);
    if (!route.reachable) {
        return ValidationResult::fail(ValidationErrorCode::RouteUnavailable, "route",
                                      "no route from planet " + std::to_string(originPlanetID) +
                                          " to planet " + std::to_string(destinationPlanetID));
    }
    // A route's cost must be non-negative before any profit is derived from it.
    check = InputValidation::validateNonNegative("transportCost", route.totalCost);
    if (!check.valid) return check;

    TradeRecommendation trade;
    trade.originPlanetID = originPlanetID;
    trade.destinationPlanetID = destinationPlanetID;
    trade.resourceName = resourceName;
    trade.quantity = quantity;

    long long weight = 0;
    long long purchase = 0;
    long long revenue = 0;
    if (!InputValidation::checkedMultiply(quantity, record->unitWeight, weight) ||
        !InputValidation::checkedMultiply(quantity, buyQuote->buyPrice, purchase) ||
        !InputValidation::checkedMultiply(quantity, sellQuote->sellPrice, revenue)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "quantity",
                                      "trade value overflows");
    }
    check = Economics::netProfit(revenue, purchase, route.totalCost, 0, trade.expectedNetProfit);
    if (!check.valid) return check;

    trade.cargoWeight = weight;
    trade.purchaseCost = purchase;
    trade.sellingRevenue = revenue;
    trade.transportCost = route.totalCost;
    outTrade = trade;
    return ValidationResult::ok();
}

ValidationResult TradeOptimizer::recommend(const std::string& resourceName, long long quantity,
                                           long long vehicleCapacity, OptimizationMode mode, int topK,
                                           DoublyLinkedList<TradeRecommendation>& outRanked) const {
    // All argument checks run before the market is read, so invalid input is
    // rejected the same way whether the market is empty or full.
    if (topK <= 0) {
        return ValidationResult::fail(ValidationErrorCode::InvalidCount, "topK",
                                      "topK must be greater than zero");
    }
    ValidationResult check = InputValidation::validateQuantity(quantity);
    if (!check.valid) return check;
    check = InputValidation::validateResourceName(resourceName);
    if (!check.valid) return check;
    // A vehicle capacity is a weight limit, not a shipment ID, so it gets its own field and code.
    if (vehicleCapacity <= 0) {
        return ValidationResult::fail(ValidationErrorCode::NonPositiveQuantity, "vehicleCapacity",
                                      "vehicleCapacity must be greater than zero");
    }
    if (market_ == nullptr || routes_ == nullptr || inventory_ == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::NotConnected, "optimizer",
                                      "trade optimizer dependencies are not connected");
    }
    if (inventory_->findResource(resourceName) == nullptr) {
        return ValidationResult::fail(ValidationErrorCode::UnknownResource, "resourceName",
                                      "resource '" + resourceName + "' is not registered");
    }

    DoublyLinkedList<MarketQuote> quotes = market_->quotesForResource(resourceName);
    ProfitMaxHeap<TradeRecommendation, TradePrecedes> heap;
    ValidationResult failure = ValidationResult::ok();

    quotes.traverseForward([&](const MarketQuote& origin) {
        if (!failure.valid) return;
        quotes.traverseForward([&](const MarketQuote& destination) {
            if (!failure.valid || origin.planetID == destination.planetID) return;
            TradeRecommendation trade;
            ValidationResult evaluation = evaluateTrade(origin.planetID, destination.planetID,
                                                        resourceName, quantity, mode, trade);
            if (evaluation.code == ValidationErrorCode::RouteUnavailable) return;  // unreachable pair
            if (!evaluation.valid) {
                failure = evaluation;
                return;
            }
            if (trade.cargoWeight > vehicleCapacity) return;  // infeasible for this vehicle
            heap.insert(trade);
        });
    });
    if (!failure.valid) return failure;

    outRanked.clear();
    TradeRecommendation best;
    for (int taken = 0; taken < topK && heap.extractMax(best); ++taken) {
        outRanked.pushBack(best);
    }
    return ValidationResult::ok();
}
