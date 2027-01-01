#pragma once

// The complete mutable logistics state: everything the undo/redo history snapshots
// and persistence saves. Copyable by value; snapshots are plain copies.

#include "logistics/Inventory.h"
#include "logistics/Marketplace.h"
#include "logistics/ShipmentManager.h"
#include "logistics/TransactionManager.h"
#include "logistics/VehicleManager.h"

struct LogisticsState {
    ShipmentManager shipments;
    VehicleManager vehicles;
    Inventory inventory;
    Marketplace market;
    TransactionManager ledger;

    explicit LogisticsState(const IWorldLookup* world = nullptr)
        : shipments(world), market(world) {}
};
