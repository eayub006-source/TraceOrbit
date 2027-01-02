#include "logistics/Economics.h"

#include "logistics/InputValidation.h"

namespace {

ValidationResult validateCargoLine(const CargoItem& item) {
    ValidationResult quantityCheck = InputValidation::validateQuantity(item.quantity);
    if (!quantityCheck.valid) return quantityCheck;
    ValidationResult weightCheck = InputValidation::validateNonNegative("unitWeight", item.unitWeight);
    if (!weightCheck.valid) return weightCheck;
    ValidationResult costCheck = InputValidation::validateNonNegative("bookUnitCost", item.bookUnitCost);
    if (!costCheck.valid) return costCheck;
    return InputValidation::validateNonNegative("marketUnitValue", item.marketUnitValue);
}

}  // namespace

ValidationResult Economics::cargoPurchaseCost(const DoublyLinkedList<CargoItem>& cargo,
                                              long long& outCost) {
    long long total = 0;
    ValidationResult result = ValidationResult::ok();
    cargo.traverseForward([&](const CargoItem& item) {
        if (!result.valid) return;
        result = validateCargoLine(item);
        if (!result.valid) return;
        long long lineCost = 0;
        if (!InputValidation::checkedMultiply(item.quantity, item.bookUnitCost, lineCost) ||
            !InputValidation::checkedAdd(total, lineCost, total)) {
            result = ValidationResult::fail(ValidationErrorCode::Overflow, "purchaseCost",
                                            "purchase cost overflows");
        }
    });
    if (result.valid) outCost = total;
    return result;
}

ValidationResult Economics::cargoSellingRevenue(const DoublyLinkedList<CargoItem>& cargo,
                                                long long& outRevenue) {
    long long total = 0;
    ValidationResult result = ValidationResult::ok();
    cargo.traverseForward([&](const CargoItem& item) {
        if (!result.valid) return;
        result = validateCargoLine(item);
        if (!result.valid) return;
        long long lineRevenue = 0;
        if (!InputValidation::checkedMultiply(item.quantity, item.marketUnitValue, lineRevenue) ||
            !InputValidation::checkedAdd(total, lineRevenue, total)) {
            result = ValidationResult::fail(ValidationErrorCode::Overflow, "sellingRevenue",
                                            "selling revenue overflows");
        }
    });
    if (result.valid) outRevenue = total;
    return result;
}

ValidationResult Economics::cargoWeight(const DoublyLinkedList<CargoItem>& cargo,
                                        long long& outWeight) {
    long long total = 0;
    ValidationResult result = ValidationResult::ok();
    cargo.traverseForward([&](const CargoItem& item) {
        if (!result.valid) return;
        result = validateCargoLine(item);
        if (!result.valid) return;
        long long lineWeight = 0;
        if (!InputValidation::checkedMultiply(item.quantity, item.unitWeight, lineWeight) ||
            !InputValidation::checkedAdd(total, lineWeight, total)) {
            result = ValidationResult::fail(ValidationErrorCode::Overflow, "cargoWeight",
                                            "cargo weight overflows");
        }
    });
    if (result.valid) outWeight = total;
    return result;
}

ValidationResult Economics::transportationCost(long long fuelUnits, long long fuelPricePerUnit,
                                               long long transportationFees, long long& outCost) {
    ValidationResult check = InputValidation::validateNonNegative("fuelUnits", fuelUnits);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("fuelPricePerUnit", fuelPricePerUnit);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("transportationFees", transportationFees);
    if (!check.valid) return check;
    long long fuelCost = 0;
    long long total = 0;
    if (!InputValidation::checkedMultiply(fuelUnits, fuelPricePerUnit, fuelCost) ||
        !InputValidation::checkedAdd(fuelCost, transportationFees, total)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "transportCost",
                                      "transportation cost overflows");
    }
    outCost = total;
    return ValidationResult::ok();
}

ValidationResult Economics::grossProfit(long long sellingRevenue, long long purchaseCost,
                                        long long& outProfit) {
    ValidationResult check = InputValidation::validateNonNegative("sellingRevenue", sellingRevenue);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("purchaseCost", purchaseCost);
    if (!check.valid) return check;
    outProfit = sellingRevenue - purchaseCost;
    return ValidationResult::ok();
}

ValidationResult Economics::netProfit(long long sellingRevenue, long long purchaseCost,
                                      long long transportCost, long long otherExpenses,
                                      long long& outProfit) {
    ValidationResult check = InputValidation::validateNonNegative("sellingRevenue", sellingRevenue);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("purchaseCost", purchaseCost);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("transportCost", transportCost);
    if (!check.valid) return check;
    // otherExpenses is the accumulated reroute delta: negative is a genuine
    // saving, but the effective transport expense must stay non-negative.
    long long effectiveTransport = 0;
    if (!InputValidation::checkedAdd(transportCost, otherExpenses, effectiveTransport)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "otherExpenses",
                                      "effective transport expense overflows");
    }
    if (effectiveTransport < 0) {
        return ValidationResult::fail(ValidationErrorCode::NegativeValue, "otherExpenses",
                                      "otherExpenses saving exceeds transport cost; effective "
                                      "transport expense would be negative");
    }
    long long subtotal = 0;
    if (!InputValidation::checkedAdd(purchaseCost, effectiveTransport, subtotal)) {
        return ValidationResult::fail(ValidationErrorCode::Overflow, "netProfit",
                                      "expense total overflows");
    }
    outProfit = sellingRevenue - subtotal;
    return ValidationResult::ok();
}

ValidationResult Economics::profitMargin(long long netProfit, long long sellingRevenue,
                                         double& outMargin, bool& outDefined) {
    ValidationResult check = InputValidation::validateNonNegative("sellingRevenue", sellingRevenue);
    if (!check.valid) return check;
    if (sellingRevenue == 0) {
        outMargin = 0.0;
        outDefined = false;  // margin is undefined without revenue
        return ValidationResult::ok();
    }
    outMargin = static_cast<double>(netProfit) * 100.0 / static_cast<double>(sellingRevenue);
    outDefined = true;
    return ValidationResult::ok();
}

ValidationResult Economics::additionalRouteExpense(long long newActualRouteCost,
                                                   long long previousPlannedRouteCost,
                                                   long long& outExpense) {
    ValidationResult check = InputValidation::validateNonNegative("newActualRouteCost", newActualRouteCost);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("previousPlannedRouteCost", previousPlannedRouteCost);
    if (!check.valid) return check;
    outExpense = newActualRouteCost - previousPlannedRouteCost;
    return ValidationResult::ok();
}

ValidationResult Economics::summarize(const DoublyLinkedList<CargoItem>& cargo,
                                      long long transportCost, long long otherExpenses,
                                      FinancialSummary& outSummary) {
    FinancialSummary summary;
    ValidationResult result = cargoPurchaseCost(cargo, summary.purchaseCost);
    if (!result.valid) return result;
    result = cargoSellingRevenue(cargo, summary.sellingRevenue);
    if (!result.valid) return result;
    result = InputValidation::validateNonNegative("transportCost", transportCost);
    if (!result.valid) return result;
    // otherExpenses may be a negative reroute saving; netProfit validates that
    // the effective transport expense stays non-negative.
    summary.transportCost = transportCost;
    summary.otherExpenses = otherExpenses;
    result = grossProfit(summary.sellingRevenue, summary.purchaseCost, summary.grossProfit);
    if (!result.valid) return result;
    result = netProfit(summary.sellingRevenue, summary.purchaseCost, transportCost, otherExpenses,
                       summary.netProfit);
    if (!result.valid) return result;
    result = profitMargin(summary.netProfit, summary.sellingRevenue, summary.profitMargin,
                          summary.marginDefined);
    if (!result.valid) return result;
    outSummary = summary;
    return ValidationResult::ok();
}
