#pragma once

// Cargo and inventory management (Eshal guide §2/§3).
// Stock is held in a custom HashTable keyed by resource name. Allocation reserves
// quantity for a shipment; cancellation releases it; delivery consumes it.
// Invariant: 0 <= reservedQuantity <= stockQuantity.

#include <cstddef>
#include <string>

#include "data_structures/HashTable.h"
#include "logistics/ValidationResult.h"
#include "models/CargoItem.h"

struct ResourceRecord {
    std::string name;
    long long unitWeight = 0;     // weight per unit
    long long bookUnitCost = 0;   // average purchase cost per unit
    int stockQuantity = 0;        // physical units on hand
    int reservedQuantity = 0;     // units allocated to active shipments

    int availableQuantity() const { return stockQuantity - reservedQuantity; }
};

class Inventory {
public:
    Inventory() = default;

    ValidationResult registerResource(const std::string& name, long long unitWeight,
                                      long long bookUnitCost);
    ValidationResult addStock(const std::string& name, long long quantity);

    // Restores a full record (used by persistence); validates invariants.
    ValidationResult restoreRecord(const ResourceRecord& record);

    const ResourceRecord* findResource(const std::string& name) const;
    int availableQuantity(const std::string& name) const;

    // Reserves `quantity` units and builds the cargo line item. `marketUnitValue`
    // is the destination sell price captured at allocation time.
    ValidationResult allocate(const std::string& name, long long quantity,
                              long long marketUnitValue, CargoItem& outItem);

    // Returns reserved units to available stock (cancellation before dispatch).
    ValidationResult releaseAllocation(const CargoItem& item);

    // Converts reserved units into consumed stock (delivery).
    ValidationResult consumeAllocation(const CargoItem& item);

    std::size_t size() const noexcept { return records_.size(); }
    bool empty() const noexcept { return records_.empty(); }
    void clear() noexcept { records_.clear(); }

    template <typename Fn>
    void forEach(Fn fn) const {
        records_.forEach([&fn](const std::string&, const ResourceRecord& record) { fn(record); });
    }

private:
    HashTable<std::string, ResourceRecord> records_;
};
