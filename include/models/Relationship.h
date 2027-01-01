#pragma once

#include "models/EntityRef.h"

// Shared typed relationship edge.
// Source: Ayan Asif Hashmi Implementation Guide, Section 2 — "Relationship stores
// fromRef, toRef, relationshipType, sourceRecordID and created timestamp. A link
// must say why two records are connected."
//
// The enumerated RelationshipType values below are the three examples explicitly
// named in Ayan's guide (Section 3). Additional relationship types must be added
// in a team-approved interface-change PR, not independently by one member.
//
// STATUS: BASELINE DECLARATION — `createdTimestamp` unit is pending ratification
// at the Stage 2 interface freeze (recommended: integer simulation minutes,
// consistent with TrackingEvent timestamps in Momna's guide).

enum class RelationshipType {
    ASSIGNED_TO,
    USED_BY,
    ORIGINATED_AT
};

struct Relationship {
    EntityRef fromRef;
    EntityRef toRef;
    RelationshipType relationshipType;
    int sourceRecordID;
    int createdTimestamp;
};

// Shared integration contract (implementation lives in Ayan's relationship module):
//     bool addRelationship(const EntityRef& from, const EntityRef& to,
//                          RelationshipType type);
