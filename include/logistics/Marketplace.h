#pragma once

// Planet-specific market quotes (Eshal guide §2/§3/§4).
// Quotes are keyed by "planetID|resourceName" in a custom HashTable. Buy and
// sell prices are non-negative integers in credits per unit.

#include <string>

#include "data_structures/DoublyLinkedList.h"
#include "data_structures/HashTable.h"
#include "logistics/ValidationResult.h"

class IWorldLookup;

struct MarketQuote {
    int planetID = 0;
    std::string resourceName;
    long long buyPrice = 0;   // credits per unit the shipment pays when loading cargo here
    long long sellPrice = 0;  // credits per unit the market pays when cargo is delivered here
};

class Marketplace {
public:
    explicit Marketplace(const IWorldLookup* world = nullptr) : world_(world) {}

    // Inserts or updates the quote for (planetID, resourceName).
    ValidationResult setQuote(const MarketQuote& quote);
    ValidationResult removeQuote(int planetID, const std::string& resourceName);
    const MarketQuote* findQuote(int planetID, const std::string& resourceName) const;

    // Every quote for `resourceName`, across planets.
    DoublyLinkedList<MarketQuote> quotesForResource(const std::string& resourceName) const;
    // Every quote, in no guaranteed order (use for persistence after sorting by caller).
    DoublyLinkedList<MarketQuote> allQuotes() const;

    std::size_t size() const noexcept { return quotes_.size(); }
    void clear() noexcept { quotes_.clear(); }

private:
    static std::string keyFor(int planetID, const std::string& resourceName);

    const IWorldLookup* world_;
    HashTable<std::string, MarketQuote> quotes_;
};
