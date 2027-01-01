# TraceOrbit — Project Architecture

**Project:** TraceOrbit — *Intelligent Interplanetary Logistics & Investigation System*
**Tagline:** Track. Optimize. Investigate.
**Target:** C++17, Git/GitHub, Raylib (visualization layer)
**Document status:** Stage 1 baseline — shared interface freeze scheduled for Stage 2.

---

## 1. Source of truth and scope

This architecture is derived strictly from the four individual implementation guides in `docs/implementation-guides/`:

| Guide | Member | Role (per guide) |
|---|---|---|
| `Fahad_Implementation_Guide.pdf` | Fahad Mehmood | Transportation Network & Graph Algorithms Engineer |
| `Eshal_Implementation_Guide.pdf` | Eshal Ayub | Shipment, Inventory, Vehicle, Economics & Integration Engineer |
| `Momna_Implementation_Guide.pdf` | Momna Khalid | Investigation Intelligence, Timeline, AVL/BST Indexing & Data Integrity Engineer |
| `Ayan_Implementation_Guide.pdf` | Ayan Asif Hashmi | Relationship Graph, BFS/DFS Discovery & Interactive Visualization Engineer |

The guides themselves cite `TraceOrbit_Project_Proposal.pdf` and `TraceOrbit DSA PRD.pdf` as upstream sources for CSV column schemas, the complete sample network, and the fixed seven-step demonstration scenario. **Those two upstream documents were not provided with the guides.** Consequently:

- Exact CSV column names, full sample network tables, and unquoted demo values are **not invented** here.
- Only values explicitly stated in the four guides (Section 5 acceptance tests and Section 3/4 formulas) are recorded as fixed requirements.
- Any field or schema listed as **TBD** must be agreed in the Stage 2 interface-freeze PR before implementation.

Nothing in this document claims that unimplemented functionality exists. Stage 1 delivers directory structure, documentation, GitHub workflow, and shared interface baselines only.

---

## 2. Overall application architecture

TraceOrbit is a single C++17 application composed of four independent core modules over a shared foundation, with an optional Raylib presentation layer. There is **no network/client-server split**; modules communicate through value types and stable integer IDs inside one process.

```
+---------------------------+  (optional, Raylib)
|  Presentation / UI        |  Ayan: MapRenderer, InvestigationBoard,
|  include/ui/              |  Dashboard, Screens
|  reads query results only |  never recomputes routes/alerts
+-------------+-------------+
              | calls query APIs, reads RouteResult / alerts / timeline
+-------------+-----------------------------------------------------------+
|  Application Controller & Persistence  (Eshal)                          |
|  src/Application.cpp, src/main.cpp, include/storage/FileManager.*       |
+--------+------------------------------------+---------------------------+
         |                                    |
         v                                    v
+-----------------------------+   +-------------------------------------+
|  Routing Engine (Fahad)     |   |  Logistics & Economics (Eshal)      |
|  TransportationGraph        |<--|  ShipmentManager, Inventory,        |
|  RouteOptimizer             |   |  VehicleManager, Marketplace,       |
|  SinglyLinkedList, MinHeap  |   |  TradeOptimizer, TransactionManager |
|  weighted planet graph      |   |  HashTable, DoublyLinkedList, Stack |
+--------------+--------------+   +------------------+------------------+
               ^                                     |
               | historical minimum travel time      | addTrackingEvent(...)
               | (routeVersion-aware)                v
               |                     +-------------------------------------+
               |                     | Investigation & Timeline (Momna)    |
               +---------------------| TimelineManager, InvestigationEngine|
                                     | ReportGenerator, AlertManager      |
                                     | BST, AVLTree, MaxHeap, Merge Sort  |
                                     +------------------+------------------+
                                                        | alert / event refs
                                                        v
                                     +-------------------------------------+
                                     | Relationship Graph (Ayan)           |
                                     | RelationshipGraph + custom Queue    |
                                     | BFS / DFS typed-link discovery      |
                                     +-------------------------------------+

Shared foundation (all modules):
  include/Config.h  |  include/common/  |  include/models/  |  include/data_structures/
```

### Two graphs — deliberately distinct

Ayan's guide (§6) explicitly requires explaining why there are two graphs:

1. **Transportation graph (Fahad):** weighted, *planets and routes*. Edge weights are `fuelRequired`, `travelTimeMinutes`, and `transportationFee + fuelRequired × fuelPrice`. Used for shortest/cheapest paths, MST, and reachability.
2. **Relationship graph (Ayan):** unweighted, *typed links between records* (`Shipment`, `Vehicle`, `Planet`, `Event`, `Transaction`, `Case`). Used for BFS minimum-hop discovery, DFS component exploration, and investigation evidence chains.

They must never be merged. A visual relationship (e.g. two shipments sharing `V-05`) is a **fact**, not evidence of misconduct; alerts come only from Momna's rules (Ayan §3, Momna §3).

---

## 3. Canonical repository layout

The four guides share an identical Section 9 layout; that layout is canonical for source, headers, tests, and data. The task's `.github/`, `docs/implementation-guides/`, `assets/`, and `reports/` directories are additive and non-conflicting (see Section 12 for deviations).

```
TraceOrbit/
├── .github/
│   ├── ISSUE_TEMPLATE/            # feature_request.yml, bug_report.yml, integration_issue.yml
│   └── pull_request_template.md
├── docs/
│   ├── implementation-guides/     # the four uploaded PDFs (primary technical source)
│   ├── architecture/
│   │   └── PROJECT_ARCHITECTURE.md
│   └── CONTRIBUTING.md            # pointer to root CONTRIBUTING.md
├── include/
│   ├── Config.h                   # shared baseline (proposed MAX_PLANETS)
│   ├── common/                    # Status.h, IDs.h (TBD — Stage 2)
│   ├── models/                    # shared entity structs
│   ├── data_structures/           # custom DSA containers (ownership in Section 4)
│   ├── routing/                   # Fahad
│   ├── logistics/                 # Eshal
│   ├── relationships/             # Ayan
│   ├── investigation/             # Momna
│   ├── storage/                   # Eshal
│   └── ui/                        # Ayan
├── src/                           # matching .cpp files + main.cpp + Application.cpp
├── tests/                         # flat test files (names in Section 4)
├── assets/                        # presentation-only assets
├── data/                          # planets.csv, routes.csv, vehicles.csv, resources.csv,
│                                  # shipments.csv, shipment_items.csv, events.csv, alerts.csv
├── reports/                       # generated investigation CSV reports (ignored by Git)
├── CMakeLists.txt
├── .gitignore
├── README.md
├── CONTRIBUTING.md
├── DEVELOPMENT_ROADMAP.md
└── TASKS.md
```

`.gitkeep` files mark empty directories as placeholders. **No empty `.cpp` stub files are committed**: a source file is created only with its real implementation.

---

## 4. Module responsibilities and file ownership

Derived from Section 2 of each member's guide (more specific than the abbreviated Section 9 tree). A file has exactly one owner; other modules consume its public header only.

### Fahad Mehmood — Transportation Network & Graph Algorithms

| Area | Files owned |
|---|---|
| Route models (shared baseline) | `include/models/Route.h`, `include/models/RouteResult.h` (co-owned with Team Lead until Stage 2 freeze) |
| Custom structures | `include/data_structures/SinglyLinkedList.h` |
| Routing | `include/routing/TransportationGraph.h/.cpp`, `include/routing/RouteOptimizer.h/.cpp` |
| Tests | `tests/GraphTests.cpp`, `tests/AdvancedAlgorithmsTests.cpp` |

**Responsibilities:** adjacency-list graph keyed by stable planet ID; deliberate bidirectional reverse adjacency entries (direction explicit if a future one-way route is added); `addPlanet`, `addRoute`, `removeRoute`, `updateRoute`, `blockRoute`, `unblockRoute`, `getRoute`, `getAdjacentPlanets`, `isReachable`, `displayNetwork`, `getNetworkVersion`; indexed binary MinHeap (`insertOrDecrease`, `extractMin`, `decreaseKey`, `heapifyUp`, `heapifyDown`, `contains`, `isEmpty`, maintaining `position[vertex]` after every swap); Dijkstra (minimum fuel / time / cost), BFS minimum stops, DFS connectivity, safe path reconstruction, dynamic rerouting with `networkVersion` increment and route-history record, Prim minimum spanning tree / forest, Bellman–Ford on a **separate signed financial/rebate diagnostic graph** (never physical fuel/time).

### Eshal Ayub — Shipment, Inventory, Vehicle, Economics & Integration

| Area | Files owned |
|---|---|
| Operational models | `include/models/Shipment.h`, `Vehicle.h`, `CargoItem.h`, `Transaction.h` |
| Custom structures | `include/data_structures/HashTable.h`, `DoublyLinkedList.h`, `Stack.h` |
| Logistics | `include/logistics/ShipmentManager.h/.cpp`, `Inventory.h/.cpp`, `VehicleManager.h/.cpp`, `Marketplace.h/.cpp`, `TradeOptimizer.h/.cpp`, `TransactionManager.h/.cpp` |
| Storage & application controller | `include/storage/FileManager.h/.cpp`, `src/Application.cpp`, `src/main.cpp` |
| Tests | `tests/ShipmentTests.cpp` |

**Responsibilities:** shipment CRUD and validation (`ValidationResult` with field-specific reason), vehicle availability/capacity/fuel, cargo weight and inventory value (book cost vs. market value), purchase/revenue/transport/gross/net/expected/actual profit, opportunity ranking by expected net profit using a custom MaxHeap, undo/redo via reversible commands or value snapshots (new action after undo clears redo; never erase immutable tracking history), CSV read/write coordination with Momna, application startup/shutdown. `src/main.cpp` only initializes `Application`, runs it, and shuts down.

### Momna Khalid — Investigation Intelligence, Timeline, AVL/BST Indexing & Data Integrity

| Area | Files owned |
|---|---|
| Investigation models | `include/models/TrackingEvent.h`, `Alert.h`, `InvestigationCase.h` |
| Custom structures | `include/data_structures/BST.h`, `AVLTree.h`, **`MaxHeap.h`** (see conflict note in Section 12) |
| Investigation | `include/investigation/TimelineManager.h/.cpp`, `InvestigationEngine.h/.cpp`, `AlertManager.h/.cpp`, `ReportGenerator.h/.cpp` |
| Tests | `tests/InvestigationTests.cpp` |

**Responsibilities:** immutable tracking events; timeline reconstruction and deterministic chronological Merge Sort by `(timestamp, eventID)`; BST and AVL event indexes keyed by `(timestamp, eventID)` with balance factor `height(left) − height(right)` in `−1..1`; alert MaxHeap (`insert`, `extractMax`, `peekMax`, `heapifyUp/down`, `updatePriority`, `isEmpty`) with tie-breaker higher priority → earlier created timestamp → alert ID; seven rules — impossible travel duration (historical `routeVersion` minimum feasible travel time, `INSUFFICIENT_ROUTE_EVIDENCE` when absent), missing tracking update, delayed shipment, duplicate tracking, conflicting vehicle assignment (half-open intervals `[dispatch, completion)`), invalid event sequence, cargo discrepancy; explainable CSV/readable reports that never claim proven fraud.

### Ayan Asif Hashmi — Relationship Graph & Visualization

| Area | Files owned |
|---|---|
| Relationship models | `include/models/EntityRef.h`, `Relationship.h` (co-owned with Team Lead until Stage 2 freeze) |
| Custom structure | `include/data_structures/Queue.h` |
| Relationships | `include/relationships/RelationshipGraph.h/.cpp` |
| Visualization | `include/ui/MapRenderer.h/.cpp`, `InvestigationBoard.h/.cpp`, `Dashboard.h/.cpp`, `Screens.h/.cpp` |
| Tests | `tests/RelationshipTests.cpp`, UI state-transition tests |

**Responsibilities:** typed relationship graph keyed by stable integer IDs (no raw pointers to other modules' records); `addEntity`, `addRelationship`, `removeRelationship`, `getNeighbors`, `BFS`, `DFS`, `findRelationshipPath`, `getConnectedComponent`, `getRelatedShipments`; BFS minimum-hop discovery with parent/relationship reconstruction and `NOT_CONNECTED` for disconnected targets; DFS full component exploration; Raylib rendering of planets/routes from Fahad's API and `RouteResult`, shipment animation `clamp((simulationTime − segmentStart)/(segmentEnd − segmentStart), 0, 1)`, dashboard, galaxy map, shipment overview, investigation board, Algorithm Lab, and judge-facing algorithm-step views. Screen coordinates are presentation-only and never affect route weights.

### Shared-structure ownership note

The Section 9 tree lists all custom structures under `include/data_structures/` without per-file owner. Section 2 assigns them as follows:

| Header | Owner |
|---|---|
| `SinglyLinkedList.h` | Fahad |
| `HashTable.h`, `DoublyLinkedList.h`, `Stack.h` | Eshal |
| `BST.h`, `AVLTree.h`, `MaxHeap.h` | Momna |
| `Queue.h` | Ayan |

`MaxHeap.h` is explicitly claimed by both Eshal and Momna — see Section 12, Decision D3.

---

## 5. Common data models

### 5.1 Frozen Stage-1 interface baselines

These headers exist now so no member can independently define an incompatible version of the same entity. They contain **declarations only, no implementation**:

| Header | Contents | Derivation |
|---|---|---|
| `include/Config.h` | `MAX_PLANETS = 128` (**proposed**, ratification required) | Required by the `RouteResult` snippet; value not in guides |
| `include/models/Route.h` | `Route` — exact §9 declaration | All four guides §9 |
| `include/models/RouteResult.h` | `OptimizationMode`, `RouteResult` — exact §9 declaration | All four guides §9 |
| `include/models/EntityRef.h` | `EntityType`, `EntityRef` | Ayan §2, §3 |
| `include/models/Relationship.h` | `RelationshipType`, `Relationship` | Ayan §2, §3 |

Exact shared declarations reproduced from the guides:

```cpp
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
```

### 5.2 Shared entities whose full field sets are TBD (Stage 2)

Attributes below are **only those explicitly named in the guides**; they are not a complete field specification. Each owner proposes the final header in the Stage 2 interface-freeze PR. Do not begin coding against a self-invented version of these structs.

| Entity | Owner | Attributes named in guides | Open / TBD |
|---|---|---|---|
| `Planet` | Fahad | stable integer planet ID; presentation-only screen coordinates (Ayan §3) | Name, coordinate struct, resource availability — **TBD** |
| `Vehicle` | Eshal | stable ID (`V-05` in demo); capacity 400; status `Available → Assigned → InTransit → Available`; fuel | Fuel units, registration fields — **TBD** |
| `CargoItem` | Eshal | resource identifier, quantity, unit weight (Iron: 10 × 5 = 50), unit cost / buy price / sell price | Book cost vs. market value representation — **TBD** |
| `Shipment` | Eshal | stable ID (`S-101`, `S-107`), source/destination planet IDs, assigned vehicle ID, status enum, dispatch/arrival simulation times, planned `routeVersion`, actual traversed route, cargo line items, financial totals | `Arrived` vs. `Delivered` status tokens; full status enum — **TBD (D8)** |
| `Transaction` | Eshal | stable ID; referenced by `EntityType::Transaction` and relationship links | Complete field set — **TBD** (upstream proposal/PRD needed) |
| `TrackingEvent` | Momna | event ID, shipment ID, location ID, event type, simulation timestamp in integer minutes, vehicle ID (where relevant), `routeVersion`, quantity snapshot (where relevant), `correctionOfEventID` | Complete event type enum; final field types — **TBD** |
| `Alert` | Momna | alert ID, alert type/ruleID, priority, status, reason, evidence / supporting event IDs, observed value, expected value, threshold, `routeVersion`, created timestamp | Severity/status enums; complete field set — **TBD** |
| `InvestigationCase` | Momna | case ID; referenced by `EntityType::Case` | Complete field set — **TBD** |

### 5.3 Key fixed numerical requirements from the guides

Use these as shared integration test fixtures; they are not implementation claims:

- Sample graph (Fahad §5): `Earth → Moon → Mars` fuel `15 + 20 = 35`, time `30 + 60 = 90`; after `Moon → Mars` is blocked, `Earth → Nova → Mars` fuel `20 + 30 = 50`, time `40 + 50 = 90`; direct `Earth → Mars` fuel `80`, time `120`.
- Demo shipment (Eshal §5): `V-05` capacity `400`; `10 Iron × 5 weight = 50` fits; reject `401` weight for capacity `400`, accept exactly `400`.
- Demo economics (Eshal §3/§5): `revenue − purchase − transport = 1,150` credits; route disruption adds `150` expense → net profit `1,000`.
- Demo anomaly (Momna §5): departure `10:00`, recorded arrival `10:30` (observed `30` min) vs. historical minimum feasible trip `90` min → difference `60`, impossible-travel alert with priority `90`.
- Demo relationship (Ayan §5): `S-101 → V-05 → S-107` returned as two typed links, each with its evidence/source record.
- Alert priority baseline (Momna §3, configurable weights): impossible travel `90`; conflicting vehicle `85`; missing update `80`; cargo discrepancy `75`; invalid sequence `70`; delayed shipment `50`; duplicate tracking `30`.

---

## 6. Shared integration contracts and module communication

Three cross-module contracts appear verbatim in all four guides (Section 9, "exact names can be refined once, before implementation"):

```cpp
RouteResult findRoute(int sourceID, int destinationID, OptimizationMode mode);
bool addTrackingEvent(const TrackingEvent& event);
bool addRelationship(const EntityRef& from, const EntityRef& to,
                     RelationshipType type);
```

| Contract | Provider | Primary consumers | Notes |
|---|---|---|---|
| `findRoute(...)` | Fahad (`RouteOptimizer` facade) | Eshal (`ShipmentManager`, `TradeOptimizer`), Ayan (`MapRenderer`) | Fuel/time/cost/stops from Dijkstra/BFS; explicit failure `ROUTE_UNAVAILABLE`, never fabricate a path |
| `addTrackingEvent(const TrackingEvent&)` | Momna (`TimelineManager`) | Eshal (`ShipmentManager` creates events through Momna's agreed interface) | Events are immutable; corrections append `correctionOfEventID` events |
| `addRelationship(const EntityRef&, const EntityRef&, RelationshipType)` | Ayan (`RelationshipGraph`) | Eshal, Momna (record factual links with `sourceRecordID`) | Links state *why* records are connected; no inference of wrongdoing |

Additional documented boundaries:

| From → To | Interaction |
|---|---|
| Eshal → Fahad | Route result for dispatch/reroute; `planned routeVersion` and `actual traversed route` stored on shipment; disruption expense = `newActualRouteCost − previousPlannedRouteCost` |
| Momna → Fahad | Historical `routeVersion` minimum feasible travel time using travel-time weights; if no historical path exists → `INSUFFICIENT_ROUTE_EVIDENCE`, **not** impossible travel |
| Momna → Eshal | Shipment status/dispatch/completion times for missing-update, delayed, vehicle-conflict and cargo-discrepancy rules; `TrackingEvent` and `Alert` records for persistence |
| Ayan → Fahad | Adjacency/route state for map rendering; blocked, available and selected routes |
| Ayan → Momna | Timeline and alert evidence for `InvestigationBoard` (select alert → supporting event → related entities) |
| Ayan → Eshal | `Application` controller drives UI loop; UI does not own persistence or business state |
| Eshal ↔ Momna | `FileManager` coordinates `events.csv` / `alerts.csv` persistence without absorbing Momna's algorithms |

**Communication rules:**

- Pass values and stable integer IDs across module boundaries. **No raw pointers or ownership references** to records owned by another module (Eshal §2, Ayan §2).
- Status tokens explicitly named in the guides: `ROUTE_UNAVAILABLE` (Fahad §3), `NOT_CONNECTED` (Ayan §5), `INSUFFICIENT_ROUTE_EVIDENCE` (Momna §3), and `ValidationResult` with field-specific reason (Eshal §3). A single `include/common/Status.h` and `include/common/IDs.h` will be agreed at Stage 2; the `Status` type is **not yet frozen**.
- Presentation code reads core query results; it never recomputes routes, economics, or alerts.

---

## 7. Dependency rules and integration boundaries

1. **Shared foundation downward only:** `Config.h`, `common/`, `models/`, and the generic containers in `data_structures/` have no dependency on `routing/`, `logistics/`, `investigation/`, `relationships/`, `storage/`, or `ui/`.
2. **Core independent of Raylib:** Raylib is included only from `include/ui/` and `src/` UI files. Core DSA modules must compile and be unit-tested with `TRACEORBIT_BUILD_UI=OFF` (default).
3. **UI reads, never writes core algorithms:** `MapRenderer` draws Fahad's graph/`RouteResult`; `InvestigationBoard` draws Momna's timeline/alerts and Ayan's relationship paths.
4. **Single application entry point:** `src/main.cpp` (Eshal) initializes `Application`, runs it, shuts down. No other module defines `main()`.
5. **Independently compilable modules:** each member keeps their module buildable from a clean checkout before opening a PR (§7/§8 of all guides).
6. **Integration checkpoints:** Stage 5 merges module PRs into `main` one at a time, compiling after each; shared-header changes require a separate, team-reviewed interface-change PR first.

---

## 8. Data, persistence and versioning

- CSV files named in Section 9: `data/planets.csv`, `routes.csv`, `vehicles.csv`, `resources.csv`, `shipments.csv`, `shipment_items.csv`, `events.csv`, `alerts.csv`. **Exact column names are TBD** until the upstream proposal/PRD are supplied (see Section 1); no one may rename CSV columns unilaterally (§7 of all guides).
- Generated investigation CSV reports go to `reports/` (ignored by Git via `.gitignore`).
- `networkVersion` increments and a route-history record is appended whenever a route is blocked (Fahad §3). Historical minimum travel time must use the shipment's recorded `routeVersion` so later disruptions never rewrite the evidence for an old journey (Momna §5).
- Prices and costs must be captured historically for reproducible financial reports (Eshal §6).
- Tracking events and alert evidence are immutable; undo/redo applies only to reversible local state, appending a compensating event when the original action was persisted (Eshal §3).

---

## 9. Naming conventions

| Element | Convention | Example |
|---|---|---|
| Types, structs, enums | `PascalCase` | `RouteResult`, `TransportationGraph` |
| Functions, methods | `camelCase` | `findRoute`, `addTrackingEvent`, `insertOrDecrease` |
| Variables, parameters | `camelCase` | `routeVersion`, `totalFuel` |
| Constants / config | `UPPER_SNAKE_CASE` | `MAX_PLANETS` |
| Member variables | `camelCase` | `pathLength`, `sourceRecordID` |
| Header/source filenames | Match the primary type; `.h` / `.cpp` | `RouteOptimizer.h`, `RouteOptimizer.cpp` |
| Include guards | `#pragma once` | — |
| Namespaces | Shared model types and contracts stay in the **global namespace** to match the exact declarations reproduced in the guides; module-internal helpers may use anonymous namespaces | `struct Route`, `findRoute(...)` |

Status enums and string constants follow the spelling already used in the guides (`ROUTE_UNAVAILABLE`, `NOT_CONNECTED`, `INSUFFICIENT_ROUTE_EVIDENCE`).

---

## 10. Scope priority (identical in all four guides, §10)

| Priority | Deliverable | Rule |
|---|---|---|
| **P0 — must work** | Core end-to-end demo; custom core data structures; route, shipment, relationship, timeline and alert integration | Do this before visual polish or advanced algorithms |
| **P1 — advanced DSA** | Prim, Bellman–Ford, AVL tree, algorithm visualisation and comparisons | Add only after P0 is stable; each needs its own tests and explanation |
| **P2 — polish** | Animations, undo/redo extras, advanced charts, extra sorting comparisons | Only if time remains and no P0 regression |

---

## 11. Acceptance criteria summary (guides §5)

Do not mark any module complete until its listed tests pass:

- **Fahad:** `Earth→Moon→Mars` fuel `35`/time `90`; blocked `Moon→Mars` reroute `Earth→Nova→Mars` fuel `50`/time `90`; direct `Earth→Mars` fuel `80`/time `120`; separate network where fastest and minimum-fuel routes differ; Prim on connected 5-node graph gives `V−1` edges, no cycle, connected, hand-verified minimum; Bellman–Ford covers negative edge without cycle, unreachable negative cycle (must not flag source), reachable negative cycle (must flag); blocked links, disconnected graphs, zero-weight edge, equal paths, `source == destination`, negative-input rejection, Prim disconnected forest, route-history version behavior.
- **Eshal:** `V-05` capacity `400` and `10 Iron × 5 = 50` fits; reject `401`, accept `400`; PRD economics `1,150` expected net profit, `+150` reroute expense → `1,000`; hash table deliberate collision, duplicate key, missing key, remove head/middle/tail in chain, rehash and retrieve all keys; undo→redo restores exact state; new command after undo clears redo.
- **Momna:** PRD `10:00 → 10:30` vs. `90` min minimum → difference `60`, impossible-travel alert priority `90`; later route block must not flag an old journey; equal-timestamp events in eventID order; AVL triggers LL, RR, LR, RL rotations and keeps balance factor in `−1..1` with sorted inorder after sorted inserts; negative/invalid timestamps, duplicate IDs, no route evidence, completed shipments handled explicitly; alert report contains evidence, expected/observed values and rule explanation without claiming guilt.
- **Ayan:** `S-101 → V-05 → S-107` as two typed links with source evidence; BFS minimum-hop path; DFS explores all reachable nodes without duplicates; disconnected target returns `NOT_CONNECTED`; cycles and duplicate edges terminate; UI distinguishes blocked/available/selected routes using route-engine values; selecting an alert navigates to supporting event and related entities.

---

## 12. Inconsistencies between source documents and unresolved decisions

These were identified **before** architectural decisions were finalized. Items D1–D4 have provisional Stage-1 baselines; all remain open for ratification at the Stage 2 interface freeze.

| ID | Inconsistency / gap | Sources | Resolution or required decision | Status |
|---|---|---|---|---|
| **D1** | Task proposes `include/graph`, `shipment`, `tracking`, `visualization` and `tests/graph/…`; all four guides specify `models`, `common`, `data_structures`, `routing`, `logistics`, `relationships`, `investigation`, `storage`, `ui` and flat `tests/…` | Task §4 vs. all guides §9 | PDF §9 treated as canonical (all four guides agree); task's `.github/`, `docs/implementation-guides/`, `assets/`, `reports/` kept as additions | Provisional — PDF layout in use |
| **D2** | Task branch names (`feature/transportation-graph`, …) vs. guide branch names (`feature/fahad-module`, …) | Task §6 vs. all guides §7 | Guide names are canonical; mapping table in `CONTRIBUTING.md`. Team may ratify a single convention at Stage 2 | Provisional — guide names in use |
| **D3** | `include/data_structures/MaxHeap.h` claimed by **both** Eshal (trade recommendation ranking) and Momna (alert prioritization, which also needs `updatePriority`) | Eshal §2 vs. Momna §2 | **Recommendation:** one generic `MaxHeap<T>` owned by Momna (primary owner), consumed by Eshal for `TradeOptimizer`; API covers `insert`, `extractMax`, `peekMax`, `heapifyUp/down`, `updatePriority`, `isEmpty`. Avoids duplicate heap implementations | **Open — team sign-off needed** |
| **D4** | `RouteResult::path[MAX_PLANETS]` requires a central `MAX_PLANETS`, but no value appears in §9, which says "Agree MAX_PLANETS / container policy … before coding" | All guides §2, §9 | `MAX_PLANETS = 128` proposed in `include/Config.h` with explicit pending comment. Alternative: custom dynamic sequence (requires changing the verbatim `RouteResult` declaration) | **Open — ratification needed** |
| **D5** | Shared free-function `findRoute(int,int,OptimizationMode)` vs. class-based `TransportationGraph` / `RouteOptimizer`; guides say "exact names can be refined once, before implementation" | All guides §9 vs. Fahad §2 | Preserve the free-function signature as the integration facade delegating to `RouteOptimizer` | **Open — Stage 2 freeze** |
| **D6** | `main.cpp` at repo root in §9 vs. `src/main.cpp` in task §4; Eshal owns `Application.cpp + main.cpp` | Task §4 vs. all guides §9 / Eshal §2 | `src/main.cpp` adopted (CMake convention); Eshal remains sole owner | Provisional |
| **D7** | §9 shared tree omits files assigned in §2: `EntityRef.h`, `Relationship.h`, `InvestigationCase.h`, `ReportGenerator.*`, `MapRenderer.*`, `InvestigationBoard.*`, `Dashboard.*`, `Stack.h`, `TransactionManager.*` | Guides §2 vs. §9 | Section 2 ownership matrix treated as authoritative for the complete file list | Resolved for planning |
| **D8** | Shipment status vocabulary: Momna's sequence `Created→Assigned→Dispatched→InTransit→Arrived/Delivered` + `Cancelled` vs. Eshal's vehicle states `Available→Assigned→InTransit→Available`; `Arrived` vs. `Delivered` both appear | Momna §3 vs. Eshal §2/§3 | Distinct enums for `ShipmentStatus` and `VehicleStatus`; exact `ShipmentStatus` token set (`Arrived` vs. `Delivered`) **TBD** by Eshal + Momna at Stage 2 | **Open — Stage 2 freeze** |
| **D9** | Upstream `TraceOrbit_Project_Proposal.pdf` and `TraceOrbit DSA PRD.pdf` are cited as sources for CSV schemas, complete sample network, and 7-step demo, but were not uploaded | All guides §11 | Exact CSV columns and full demo dataset cannot be derived from the four guides; obtain the two upstream PDFs before Stage 2/3 data creation | **Open — input required from owner** |
| **D10** | `include/common/Status.h`, `IDs.h`, and full field sets for `Planet`, `Shipment`, `Vehicle`, `CargoItem`, `Transaction`, `TrackingEvent`, `Alert`, `InvestigationCase` are not specified | All guides §9 / §2 | Only PDF-derived attributes recorded in Section 5.2; complete definitions frozen in a dedicated Stage 2 interface PR | **Open — Stage 2 freeze** |

---

## 13. Interface change control

1. Stage 2 produces one **interface-freeze PR** resolving D3–D10. All four members review and approve it before module implementation proceeds.
2. After the freeze, no member may rename shared structs, enums, CSV columns, or public methods unilaterally (§7 of all guides). Propose changes via an `integration` issue and a separate `docs:`/`refactor:` interface-change PR affecting all consumers.
3. Conflicts in shared headers are resolved by team discussion, never by silently keeping two divergent definitions.
