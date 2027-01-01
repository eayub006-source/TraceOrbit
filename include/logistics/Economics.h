#pragma once

// Financial calculations for Eshal's module (guide §3 / §6).
//
//   purchaseCost      = Σ quantity × bookUnitCost
//   sellingRevenue    = Σ quantity × marketUnitValue
//   transportCost     = Σ fuel × fuelPricePerUnit + fees  (from route data)
//   grossProfit       = sellingRevenue − purchaseCost
//   netProfit         = sellingRevenue − purchaseCost − transportCost − otherExpenses
//   profitMargin (%)  = netProfit / sellingRevenue × 100, only when revenue > 0
//   additionalRouteExpense = newActualRouteCost − previousPlannedRouteCost
//
// All monetary inputs are validated as non-negative and all sums are overflow-checked.

#include "data_structures/DoublyLinkedList.h"
#include "logistics/ValidationResult.h"
#include "models/CargoItem.h"

struct FinancialSummary {
    long long purchaseCost = 0;
    long long sellingRevenue = 0;
    long long transportCost = 0;
    long long otherExpenses = 0;
    long long grossProfit = 0;
    long long netProfit = 0;
    double profitMargin = 0.0;   // percent; meaningful only when marginDefined
    bool marginDefined = false;  // false when sellingRevenue <= 0
};

class Economics {
public:
    static ValidationResult cargoPurchaseCost(const DoublyLinkedList<CargoItem>& cargo,
                                              long long& outCost);
    static ValidationResult cargoSellingRevenue(const DoublyLinkedList<CargoItem>& cargo,
                                                long long& outRevenue);
    static ValidationResult cargoWeight(const DoublyLinkedList<CargoItem>& cargo,
                                        long long& outWeight);

    static ValidationResult transportationCost(long long fuelUnits, long long fuelPricePerUnit,
                                               long long transportationFees, long long& outCost);

    static ValidationResult grossProfit(long long sellingRevenue, long long purchaseCost,
                                        long long& outProfit);

    static ValidationResult netProfit(long long sellingRevenue, long long purchaseCost,
                                      long long transportCost, long long otherExpenses,
                                      long long& outProfit);

    static ValidationResult profitMargin(long long netProfit, long long sellingRevenue,
                                         double& outMargin, bool& outDefined);

    // Positive result = extra cost incurred by a reroute; negative = saving.
    static ValidationResult additionalRouteExpense(long long newActualRouteCost,
                                                   long long previousPlannedRouteCost,
                                                   long long& outExpense);

    // Computes every field of FinancialSummary from cargo and the given costs.
    static ValidationResult summarize(const DoublyLinkedList<CargoItem>& cargo,
                                      long long transportCost, long long otherExpenses,
                                      FinancialSummary& outSummary);
};
