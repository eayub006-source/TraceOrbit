#pragma once

// Validation of the shared routing contract (`include/models/RouteResult.h`).
//
// A RouteResult produced by the routing module (or a test double) is untrusted
// input for Eshal's module: every field it carries is copied into shipment or
// trade data. This helper checks the contract once, before any of it is used:
//
//   - reachable must be true (otherwise ROUTE_UNAVAILABLE on field "route");
//   - pathLength must be in 1..MAX_PLANETS;
//   - every planet in path[0..pathLength) must be a positive ID;
//   - path[0] must be the requested source planet;
//   - path[pathLength - 1] must be the requested destination planet;
//   - totalFuel and totalCost must be non-negative;
//   - totalTimeMinutes must be a whole number of minutes in 0..INT_MAX
//     (so it can be stored in `int` without narrowing or overflow).
//
// The caller supplies the field names reported on rejection, because the same
// contract is consumed with different parameter names (a shipment's
// sourceID/destinationID, a reroute's currentPlanetID/destinationID, or a
// trade's originPlanetID/destinationPlanetID and transportCost).

#include <string>

#include "Config.h"
#include "logistics/InputValidation.h"
#include "logistics/ValidationResult.h"
#include "models/RouteResult.h"

namespace RouteContract {

inline ValidationResult validate(const RouteResult& route, int sourceID, int destinationID,
                                 const std::string& sourceField = "sourceID",
                                 const std::string& destinationField = "destinationID",
                                 const std::string& costField = "totalCost") {
    if (!route.reachable) {
        return ValidationResult::fail(ValidationErrorCode::RouteUnavailable, "route",
                                      "no route from planet " + std::to_string(sourceID) +
                                          " to planet " + std::to_string(destinationID));
    }
    if (route.pathLength <= 0 || route.pathLength > MAX_PLANETS) {
        return ValidationResult::fail(ValidationErrorCode::InvalidRoute, "pathLength",
                                      "routing returned a path with " +
                                          std::to_string(route.pathLength) +
                                          " planets; expected 1.." + std::to_string(MAX_PLANETS));
    }
    for (int i = 0; i < route.pathLength; ++i) {
        if (route.path[i] <= 0) {
            return ValidationResult::fail(ValidationErrorCode::InvalidRoute, "path",
                                          "routing returned a route containing invalid planet " +
                                              std::to_string(route.path[i]));
        }
    }
    if (route.path[0] != sourceID) {
        return ValidationResult::fail(ValidationErrorCode::InvalidRoute, sourceField,
                                      "route path starts at planet " + std::to_string(route.path[0]) +
                                          ", not at planet " + std::to_string(sourceID));
    }
    if (route.path[route.pathLength - 1] != destinationID) {
        return ValidationResult::fail(ValidationErrorCode::InvalidRoute, destinationField,
                                      "route path ends at planet " +
                                          std::to_string(route.path[route.pathLength - 1]) +
                                          ", not at planet " + std::to_string(destinationID));
    }
    ValidationResult check = InputValidation::validateNonNegative("totalFuel", route.totalFuel);
    if (!check.valid) return check;
    check = InputValidation::validateTimeMinutes("totalTimeMinutes", route.totalTimeMinutes);
    if (!check.valid) return check;
    return InputValidation::validateNonNegative(costField, route.totalCost);
}

}  // namespace RouteContract
