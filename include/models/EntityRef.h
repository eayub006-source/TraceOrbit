#pragma once

// Shared typed entity reference for Ayan's relationship graph and the
// cross-module contract addRelationship(const EntityRef&, const EntityRef&, RelationshipType).
//
// Source: Ayan Asif Hashmi Implementation Guide, Section 2 — "Use stable typed
// entity references: Shipment, Vehicle, Planet, Event, Transaction, Case."
// Module owners use stable integer IDs, never raw pointers to records owned by
// another module (Eshal §2, Ayan §2).
//
// STATUS: BASELINE DECLARATION — member field names (`type`, `id`) are pending
// ratification at the Stage 2 interface freeze.

enum class EntityType { Shipment, Vehicle, Planet, Event, Transaction, Case };

struct EntityRef {
    EntityType type;
    int id;
};
