#include "logistics/Marketplace.h"

#include "logistics/IntegrationSeams.h"
#include "logistics/InputValidation.h"

std::string Marketplace::keyFor(int planetID, const std::string& resourceName) {
    return std::to_string(planetID) + "|" + resourceName;
}

ValidationResult Marketplace::setQuote(const MarketQuote& quote) {
    ValidationResult check = InputValidation::validatePositiveID("planetID", quote.planetID);
    if (!check.valid) return check;
    check = InputValidation::validateResourceName(quote.resourceName);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("buyPrice", quote.buyPrice);
    if (!check.valid) return check;
    check = InputValidation::validateNonNegative("sellPrice", quote.sellPrice);
    if (!check.valid) return check;
    if (world_ == nullptr || !world_->planetExists(quote.planetID)) {
        return ValidationResult::fail(ValidationErrorCode::UnknownPlanet, "planetID",
                                      "planet " + std::to_string(quote.planetID) + " is not known");
    }
    quotes_.insertOrUpdate(keyFor(quote.planetID, quote.resourceName), quote);
    return ValidationResult::ok();
}

ValidationResult Marketplace::removeQuote(int planetID, const std::string& resourceName) {
    if (!quotes_.remove(keyFor(planetID, resourceName))) {
        return ValidationResult::fail(ValidationErrorCode::MissingQuote, "quote",
                                      "no quote for '" + resourceName + "' at planet " +
                                          std::to_string(planetID));
    }
    return ValidationResult::ok();
}

const MarketQuote* Marketplace::findQuote(int planetID, const std::string& resourceName) const {
    return quotes_.search(keyFor(planetID, resourceName));
}

DoublyLinkedList<MarketQuote> Marketplace::quotesForResource(const std::string& resourceName) const {
    DoublyLinkedList<MarketQuote> result;
    quotes_.forEach([&](const std::string&, const MarketQuote& quote) {
        if (quote.resourceName == resourceName) result.pushBack(quote);
    });
    return result;
}

DoublyLinkedList<MarketQuote> Marketplace::allQuotes() const {
    DoublyLinkedList<MarketQuote> result;
    quotes_.forEach([&](const std::string&, const MarketQuote& quote) { result.pushBack(quote); });
    return result;
}
