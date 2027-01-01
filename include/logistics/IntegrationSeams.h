#pragma once

// Integration seams for Eshal's shipment module. They let the logistics code
// compile and be tested without Fahad's routing graph or Ayan's relationship
// graph being present.
//
//  - IRouteProvider mirrors the shared contract
//        RouteResult findRoute(int sourceID, int destinationID, OptimizationMode mode)
//    and is implemented by Fahad's routing module (or a test double).
//  - IRelationshipSink mirrors the shared contract
//        bool addRelationship(const EntityRef& from, const EntityRef& to, RelationshipType type)
//    and is implemented by Ayan's relationship module.
//  - IWorldLookup is a local validation seam used to check that source,
//    destination and route planets exist.
//
// Tracking events (Momna's `addTrackingEvent(const TrackingEvent&)`) are NOT
// abstracted here: TrackingEvent is not yet defined in the shared headers.
// See docs/architecture/ESHAL_MODULE.md for the proposed integration.

#include "models/EntityRef.h"
#include "models/Relationship.h"
#include "models/RouteResult.h"

class IRouteProvider {
public:
    virtual ~IRouteProvider() = default;
    virtual RouteResult findRoute(int sourceID, int destinationID,
                                  OptimizationMode mode) const = 0;
};

class IRelationshipSink {
public:
    virtual ~IRelationshipSink() = default;
    virtual bool addRelationship(const EntityRef& from, const EntityRef& to,
                                 RelationshipType type) = 0;
};

class IWorldLookup {
public:
    virtual ~IWorldLookup() = default;
    virtual bool planetExists(int planetID) const = 0;
};
