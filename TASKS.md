# TraceOrbit — Task Breakdown

**Track. Optimize. Investigate.**

Tasks are derived strictly from the four implementation guides in `docs/implementation-guides/` (§2 files/responsibilities, §5 acceptance tests, §10 priorities). **Documentation or headers never mark an implementation task completed** — a task moves to *Completed* only when its acceptance criteria pass on a clean checkout.

## Status summary

| Status | Tasks | Rule |
|---|---|---|
| **Completed** | Repository setup only (6 items) | Verified file/config creation; no implementation claimed |
| **In progress** | None | Move a task here only when actively coding on your feature branch |
| **Review** | Eshal E-01..E-07 (`feature/eshal-module`, PR open, not merged) | Move a task here when its PR is open and awaiting teammate review |
| **Not started** | All implementation, testing, integration and visualization tasks | Start after Stage 2 interface freeze (see `DEVELOPMENT_ROADMAP.md`) |

---

## Completed

*Repository setup — Stage 1 only; no module implementation is complete.*

| ID | Task | Owner | Verification |
|---|---|---|---|
| S-01 | Canonical directory structure with `.gitkeep` placeholders | Team Lead | Verified on `arena/11772d01-traceorbit` |
| S-02 | Upload four implementation guides to `docs/implementation-guides/` | Team Lead | All four PDFs present and readable |
| S-03 | Repository docs: `README.md`, `CONTRIBUTING.md`, `PROJECT_ARCHITECTURE.md`, `DEVELOPMENT_ROADMAP.md`, `TASKS.md` | Team Lead | Files created; inconsistencies D1–D10 recorded |
| S-04 | PR template and issue templates (feature, bug, integration) | Team Lead | Templates present in `.github/` |
| S-05 | Minimal C++17 `CMakeLists.txt` + `.gitignore` | Team Lead | `cmake -S . -B build` configured cleanly; shared headers compile with `-Wall -Wextra -Werror` |
| S-06 | Shared interface baselines (`Config.h`, `Route.h`, `RouteResult.h`, `EntityRef.h`, `Relationship.h`) | Team Lead | Exact §9 declarations compile; marked pending Stage 2 ratification |

---

## In progress

*None.*

---

## Review

*Eshal Ayub, `feature/eshal-module`. PR open against `main`, not merged. Each row lists the verification that has run locally. Move a task to Completed only after merge and a clean-checkout re-run.*

| ID | Task | Verification (local) |
|---|---|---|
| E-01 | Custom `HashTable<K,V>` (FNV-1a, separate chaining, rehash above 0.75) | Collision, duplicate, missing key, remove head/middle/tail, rehash and retrieve all keys: `ShipmentTests` pass, also under ASan/UBSan |
| E-02 | Custom `DoublyLinkedList<T>` and `Stack<T>`; undo/redo on `LogisticsService` | Bidirectional traversal; undo→redo exact restore; new command after undo clears redo; tracking history untouched: `ShipmentTests` pass |
| E-03 | Models `Shipment`, `Vehicle`, `CargoItem`, `Transaction` | Compile standalone; planned and actual route cost fields present. **Not yet agreed at Stage 2 freeze** |
| E-04 | `ShipmentManager` CRUD, `ValidationResult`, assignment, status updates | Duplicate, unknown, non-positive, overweight, negative inputs rejected with field-specific reason. Tracking-event creation **not implemented** (awaits Momna's `TrackingEvent`) |
| E-05 | `Inventory` and `VehicleManager` | V-05: capacity 400; 10 Iron × 5 = 50 fits; 401 rejected, 400 accepted; vehicle released on arrival or cancellation: `ShipmentTests` pass |
| E-06 | `Marketplace`, `TradeOptimizer`, `TransactionManager`, `ProfitMaxHeap` ranking | PRD expected net profit 1150; reroute +150 → 1000; deterministic tie-break: `ShipmentTests` pass. Reroute baseline interpretation pending confirmation (see ESHAL_MODULE.md §7) |
| E-07 | `FileManager` CSV, `Application`, `main.cpp` | Save/load round-trip, all-or-nothing load; console smoke run; `main.cpp` only initializes, runs, shuts down. CSV column names **provisional** (D9) |

---

## Not started

### Stage 2 — Shared interface freeze (team-wide, blocks implementation)

| ID | Task | Owners | Acceptance |
|---|---|---|---|
| X-01 | Resolve architecture decisions D3–D10 in one interface-freeze PR; obtain upstream proposal/PRD for CSV schemas | All four + repo owner | Approved PR on `main`; `MAX_PLANETS`, `Status.h`, `IDs.h`, full model field sets, `ShipmentStatus`, `MaxHeap` ownership and CSV columns frozen |

### Fahad Mehmood — `feature/fahad-module`

| ID | Task | Files | Priority | Acceptance |
|---|---|---|---|---|
| F-01 | Custom `SinglyLinkedList<T>` for adjacency entries (`Node{T data; Node* next;}`, insertFront/Back, remove, find, clear, size, destructor, copy policy; no `std::list`) | `include/data_structures/SinglyLinkedList.h` | P0 | Unit-tested insert/remove/find/clear; memory-safe |
| F-02 | Custom indexed binary `MinHeap` (heap array, `position[vertex]`, `insertOrDecrease`, `extractMin`, `decreaseKey`, `heapifyUp/Down`, `contains`, `isEmpty`) | `include/data_structures/MinHeap.h` | P0 | `position[]` correct after every swap; decrease-key tested |
| F-03 | `TransportationGraph` adjacency-list network + route-history versioning (`addPlanet`, `addRoute`, `removeRoute`, `updateRoute`, `blockRoute`, `unblockRoute`, `getRoute`, `getAdjacentPlanets`, `isReachable`, `displayNetwork`, `getNetworkVersion`; deliberate bidirectional entries) | `include/routing/TransportationGraph.h/.cpp` | P0 | Blocks/unblocks increment `networkVersion` and append history; negative input rejected |
| F-04 | Dijkstra minimum fuel / time / cost + safe path reconstruction + BFS minimum stops + DFS connectivity | `include/routing/RouteOptimizer.h/.cpp`, `tests/GraphTests.cpp` | P0 | `Earth→Moon→Mars` fuel 35/time 90; direct `Earth→Mars` 80/120; `ROUTE_UNAVAILABLE` on unreachable; separate network where fastest ≠ minimum-fuel |
| F-05 | Dynamic rerouting with mid-edge policy and `findRoute(...)` facade | `include/routing/RouteOptimizer.h/.cpp`, `tests/GraphTests.cpp` | P0 | After `Moon→Mars` blocked, `Earth→Nova→Mars` fuel 50/time 90; no fabricated path; reroute from next valid location |
| F-06 | Prim minimum spanning tree / disconnected forest | `include/routing/RouteOptimizer.h/.cpp`, `tests/AdvancedAlgorithmsTests.cpp` | P1 | Connected 5-node graph: `V−1` edges, acyclic, connected, hand-verified minimum; disconnected reports components |
| F-07 | Bellman–Ford signed financial/rebate diagnostic with negative-cycle detection | `include/routing/RouteOptimizer.h/.cpp`, `tests/AdvancedAlgorithmsTests.cpp` | P1 | Negative edge w/o cycle; unreachable negative cycle not flagged; reachable negative cycle flagged; O(VE) |
| F-08 | Route edge cases and version behavior tests | `tests/GraphTests.cpp`, `tests/AdvancedAlgorithmsTests.cpp` | P0/P1 | Zero-weight edge, equal paths, `source == destination`, negative rejection, disconnected graphs, route-history version |

### Eshal Ayub — `feature/eshal-module`

| ID | Task | Files | Priority | Acceptance |
|---|---|---|---|---|
| E-01 | Custom `HashTable<K,V>` with deterministic string hashing, separate chaining, `insert`, `search`, `remove`, `update`, `handleCollision`, `getLoadFactor`, `rehash` (> 0.75), `clear`, destructor | `include/data_structures/HashTable.h` | P0 | Collision, duplicate key, missing key, remove head/middle/tail, rehash + retrieve all keys |
| E-02 | Custom `DoublyLinkedList<T>` and `Stack<T>` (undo/redo reversible commands or value snapshots) | `include/data_structures/DoublyLinkedList.h`, `Stack.h` | P0/P2 | Bidirectional traversal; undo→redo restores exact state; new command after undo clears redo; immutable history never erased |
| E-03 | Operational models (`Shipment`, `Vehicle`, `CargoItem`, `Transaction`) with stable IDs and no cross-module raw pointers | `include/models/Shipment.h`, `Vehicle.h`, `CargoItem.h`, `Transaction.h` | P0 | Agreed at Stage 2 freeze; `planned routeVersion`, `actual traversed route`, financial totals |
| E-04 | `ShipmentManager` CRUD, `ValidationResult`, vehicle assignment, status updates, event creation through Momna's interface | `include/logistics/ShipmentManager.h/.cpp`, `tests/ShipmentTests.cpp` | P0 | Duplicate ID, unknown planet/vehicle/resource, non-positive quantity, overweight cargo, negative values rejected with field-specific reason |
| E-05 | `Inventory` + `VehicleManager` (capacity, weight, remaining capacity, book vs. market value, availability, fuel/refuel) | `include/logistics/Inventory.h/.cpp`, `VehicleManager.h/.cpp` | P0 | `V-05` capacity 400; `10 Iron × 5 = 50` fits; reject 401, accept 400; vehicle released only on arrival/cancellation |
| E-06 | `Marketplace`, `TradeOptimizer`, `TransactionManager`, economics and custom MaxHeap opportunity ranking by expected net profit | `include/logistics/Marketplace.h/.cpp`, `TradeOptimizer.h/.cpp`, `TransactionManager.h/.cpp` | P0 | Formulas from §4; PRD demo 1,150 expected net profit, +150 reroute expense → 1,000; deterministic tie-break |
| E-07 | `FileManager` CSV read/write (coordinated with Momna), `Application` controller and `main.cpp` | `include/storage/FileManager.h/.cpp`, `src/Application.cpp`, `src/main.cpp` | P0 | Clean-checkout build/run/shutdown; `main.cpp` only initializes, runs and shuts down `Application` |

### Momna Khalid — `feature/momna-module`

| ID | Task | Files | Priority | Acceptance |
|---|---|---|---|---|
| M-01 | Operational models (`TrackingEvent`, `Alert`, `InvestigationCase`) with event ID, shipment/location/vehicle IDs, integer-minute timestamp, `routeVersion`, quantity snapshot, `correctionOfEventID`, alert ruleID/priority/status/reason/evidence IDs | `include/models/TrackingEvent.h`, `Alert.h`, `InvestigationCase.h` | P0 | Agreed at Stage 2 freeze; immutable records |
| M-02 | Custom `BST<T>` and `AVLTree<T>` keyed by `(timestamp, eventID)` | `include/data_structures/BST.h`, `AVLTree.h` | P0 / P1 | Stable duplicate-key policy; AVL LL/RR/LR/RL rotations; BF always in `−1..1`; sorted inorder after sorted inserts |
| M-03 | `TimelineManager` with deterministic Merge Sort chronological ordering, `recordEvent`, `getEventsForShipment`, `reconstructTimeline`, `validateSequence`, `findMissingUpdates` | `include/investigation/TimelineManager.h/.cpp`, `tests/InvestigationTests.cpp` | P0 | Equal timestamps return in `eventID` order; negative/invalid timestamps and duplicate IDs handled |
| M-04 | `MaxHeap` alert prioritization + `AlertManager` (`insert`, `extractMax`, `peekMax`, `updatePriority`, `isEmpty`) | `include/data_structures/MaxHeap.h`, `include/investigation/AlertManager.h/.cpp` | P0 | Tie-break: higher priority → earlier created timestamp → alert ID; single-owner resolution of D3 |
| M-05 | `InvestigationEngine` seven rules: impossible travel, missing update, delayed shipment, duplicate tracking, conflicting vehicle, invalid sequence, cargo discrepancy | `include/investigation/InvestigationEngine.h/.cpp`, `tests/InvestigationTests.cpp` | P0 | PRD 10:00→10:30 vs. 90 min → diff 60, priority 90; historical `routeVersion` used; `INSUFFICIENT_ROUTE_EVIDENCE` when no path; half-open vehicle intervals; completed/cancelled shipments excluded |
| M-06 | `ReportGenerator` readable case summary and CSV investigation report | `include/investigation/ReportGenerator.h/.cpp` | P0 | Contains rule, severity, evidence/event IDs, `routeVersion`, expected/observed values, threshold, status, analyst notes; never claims proven fraud |

### Ayan Asif Hashmi — `feature/ayan-module`

| ID | Task | Files | Priority | Acceptance |
|---|---|---|---|---|
| A-01 | Custom FIFO `Queue<T>` for BFS (empty, one-element, circular-array wraparound cases) | `include/data_structures/Queue.h` | P0 | All queue operations correct across wraparound |
| A-02 | `RelationshipGraph` typed adjacency lists, ID-based entities, `addEntity`, `addRelationship`, `removeRelationship`, `getNeighbors`, `BFS`, `DFS`, `findRelationshipPath`, `getConnectedComponent`, `getRelatedShipments` | `include/relationships/RelationshipGraph.h/.cpp`, `tests/RelationshipTests.cpp` | P0 | `S-101→V-05→S-107` as two typed links with evidence; BFS minimum hops; DFS no duplicates; `NOT_CONNECTED`; cycles, self-links, duplicate edges terminate |
| A-03 | `MapRenderer` drawing planet nodes and route edges from Fahad's graph API and `RouteResult`; shipment position animation | `include/ui/MapRenderer.h/.cpp` | P0/P1 | Distinguishes blocked, available and selected routes; coordinates presentation-only; `clamp(...,0,1)` interpolation and correct pause |
| A-04 | `InvestigationBoard` showing selected entity, linked records, relationship labels, BFS path, alert evidence and event timeline | `include/ui/InvestigationBoard.h/.cpp` | P0 | Direct vs. multi-hop relationships distinguished; select alert → supporting event → related entities; no "suspicious" label from shared entity alone |
| A-05 | `Dashboard`, `Screens`, navigation, pause/play/speed controls, filters, search, zoom/pan, Algorithm Lab and judge-facing algorithm steps; UI integration with Eshal's `Application` | `include/ui/Dashboard.h/.cpp`, `Screens.h/.cpp`, UI tests | P1/P2 | Shows BFS queue, visited nodes, chosen route, heap/alert priority, event ordering, MST overlay; UI state transitions tested |

### Stage 5–8 — Integration, testing and polish (team-wide)

| ID | Task | Priority | Acceptance |
|---|---|---|---|
| I-01 | Wire `findRoute`, `addTrackingEvent`, `addRelationship` into `Application`; merge modules incrementally into `main` | P0 | Clean build after every merge; `tests/IntegrationTests.cpp` passes |
| I-02 | End-to-end seven-step demo verification with all guide numerical fixtures | P0 | All §5 acceptance values reproduced |
| I-03 | Full system testing, memory/edge-case checks, CSV persistence integrity | P0 | Documented evidence; no P0 regressions |
| I-04 | Raylib UI build target (`TRACEORBIT_BUILD_UI`) and visualization polish | P1/P2 | Core still builds with Raylib absent |
| I-05 | Final verified build/run instructions and viva notes in `README.md` | Final | Commands executed and verified on a clean checkout |
