#pragma once

#include "Config.h"

// Shared route-query result and optimization modes.
// Exact declaration from Section 9 of all four implementation guides.
// Owner of the shared baseline: Team Lead until Stage 2 interface freeze.
// Any field rename requires a team-approved interface-change PR.

enum class OptimizationMode { MinimumFuel, MinimumTime, MinimumCost, MinimumStops };

struct RouteResult {
    bool reachable;
    int path[MAX_PLANETS];
    int pathLength;
    long long totalFuel;
    long long totalTimeMinutes;
    long long totalCost;
    int networkVersion;
};

// Shared integration contract (implementation lives in Fahad's routing module):
//     RouteResult findRoute(int sourceID, int destinationID, OptimizationMode mode);
// A route with no available path must report reachable = false / ROUTE_UNAVAILABLE
// and must never fabricate a path.
