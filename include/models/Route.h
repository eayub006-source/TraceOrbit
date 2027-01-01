#pragma once

// Shared transportation-edge model.
// Exact declaration from Section 9 of all four implementation guides.
// Owner of the shared baseline: Team Lead until Stage 2 interface freeze.
// Any field rename requires a team-approved interface-change PR.

struct Route {
    int routeID;
    int sourceID;
    int destinationID;
    long long fuelRequired;
    long long travelTimeMinutes;
    long long transportationFee;
    bool blocked;
    int routeVersion;
};
