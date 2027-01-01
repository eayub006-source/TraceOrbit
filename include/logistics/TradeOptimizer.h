#pragma once

// Trade opportunity evaluation and ranking (Eshal guide §2/§3/§4).
//
// For a resource, every origin/destination market pair with a reachable route is
// evaluated with:
//   purchaseCost   = quantity × origin buyPrice
//   sellingRevenue = quantity × destination sellPrice
//   transportCost  = route totalCost from the routing contract
//   expectedNetProfit = sellingRevenue − purchaseCost − transportCost
// Candidates whose cargo weight exceeds the vehicle capacity are excluded.
// Ranking uses ProfitMaxHeap: highest expected net profit first, then lowest
// origin planet ID, then lowest destination planet ID (deterministic tie-break).

#include <string>

#include "data_structures/DoublyLinkedList.h"
#include "logistics/IntegrationSeams.h"
#include "logistics/Inventory.h"
#include "logistics/Marketplace.h"
#include "logistics/ValidationResult.h"
#include "models/RouteResult.h"

struct TradeRecommendation {
    int originPlanetID = 0;
    int destinationPlanetID = 0;
    std::string resourceName;
    long long quantity = 0;
    long long cargoWeight = 0;
    long long purchaseCost = 0;
    long long sellingRevenue = 0;
    long long transportCost = 0;
    long long expectedNetProfit = 0;
};

// Strict weak ordering used by ProfitMaxHeap: true when `a` must be recommended before `b`.
struct TradePrecedes {
    bool operator()(const TradeRecommendation& a, const TradeRecommendation& b) const;
};

class TradeOptimizer {
public:
    TradeOptimizer(const IRouteProvider* routes, const Marketplace* market, const Inventory* inventory)
        : routes_(routes), market_(market), inventory_(inventory) {}

    // Evaluates one origin -> destination trade.
    ValidationResult evaluateTrade(int originPlanetID, int destinationPlanetID,
                                   const std::string& resourceName, long long quantity,
                                   OptimizationMode mode, TradeRecommendation& outTrade) const;

    // Returns up to `topK` feasible trades ordered by expected net profit (descending).
    ValidationResult recommend(const std::string& resourceName, long long quantity,
                               long long vehicleCapacity, OptimizationMode mode, int topK,
                               DoublyLinkedList<TradeRecommendation>& outRanked) const;

private:
    const IRouteProvider* routes_;
    const Marketplace* market_;
    const Inventory* inventory_;
};
