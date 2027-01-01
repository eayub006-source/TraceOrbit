#pragma once

// Application controller (Eshal guide §2). Wires the logistics service to a text
// command loop and to CSV persistence. It contains no routing, tracking or
// relationship algorithms: those are reached through the integration seams.
//
// Until Fahad's RouteOptimizer is wired in, route requests are answered by an
// explicit "unavailable" provider, so no path is ever fabricated.

#include <iosfwd>
#include <string>
#include <vector>

#include "data_structures/HashTable.h"
#include "logistics/IntegrationSeams.h"
#include "logistics/LogisticsService.h"
#include "logistics/ValidationResult.h"

class Application {
public:
    explicit Application(std::string dataDirectory = "data");
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // Loads planet IDs (planets.csv, if present) and the saved logistics state
    // (if the data directory already holds one). Missing data starts an empty system.
    ValidationResult initialize();

    // Reads commands from `in` until "quit" or end of input. Returns the exit code.
    int run(std::istream& in, std::ostream& out);

    // Releases the session. Does not save implicitly; use the `save` command.
    void shutdown();

    bool isInitialized() const noexcept { return initialized_; }

private:
    // Planet existence comes from planets.csv (owned by the routing module).
    class PlanetRegistry : public IWorldLookup {
    public:
        bool planetExists(int planetID) const override { return planets_.contains(planetID); }
        void add(int planetID) { planets_.insertOrUpdate(planetID, true); }

    private:
        HashTable<int, bool> planets_;
    };

    // Explicit "no routing module connected" provider. It never fabricates a path.
    class UnavailableRouteProvider : public IRouteProvider {
    public:
        RouteResult findRoute(int, int, OptimizationMode) const override {
            RouteResult result{};
            result.reachable = false;
            result.pathLength = 0;
            return result;
        }
    };

    ValidationResult loadPlanets();
    ValidationResult loadSavedState();
    bool dispatchCommand(const std::vector<std::string>& words, std::ostream& out);

    std::string dataDirectory_;
    bool initialized_;
    PlanetRegistry planets_;
    UnavailableRouteProvider routes_;
    LogisticsService service_;
};
