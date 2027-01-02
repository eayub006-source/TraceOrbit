#pragma once

// Cargo line-item record (Eshal Ayub's module).
// Price and weight are snapshotted at load time so historical financial reports
// remain reproducible even after market prices change (Eshal guide §6).

#include <string>

struct CargoItem {
    std::string resourceName;    // e.g. "Iron"
    int quantity = 0;            // must be > 0
    long long unitWeight = 0;    // weight per unit, >= 0
    long long bookUnitCost = 0;  // purchase price per unit at source at loading time
    long long marketUnitValue = 0;  // selling price per unit at destination at loading time

    long long weight() const {
        return static_cast<long long>(quantity) * unitWeight;
    }
    long long bookValue() const {
        return static_cast<long long>(quantity) * bookUnitCost;
    }
    long long marketValue() const {
        return static_cast<long long>(quantity) * marketUnitValue;
    }

    bool operator==(const CargoItem& other) const {
        return resourceName == other.resourceName && quantity == other.quantity &&
               unitWeight == other.unitWeight && bookUnitCost == other.bookUnitCost &&
               marketUnitValue == other.marketUnitValue;
    }
};
