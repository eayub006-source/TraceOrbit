# TraceOrbit — Development Roadmap

**Track. Optimize. Investigate.**

Stages follow the four implementation guides (identical §10 priority tiers and two-week milestone framing) and the project's shared architecture. **P0 must be stable before P1; P1 before P2.**

---

## Stage 1 — Repository and architecture setup ✅ Completed

**Goal:** four members can clone, read their guide, understand boundaries, and start on isolated branches.

- [x] Canonical directory structure (PDF §9 layout + `.github/`, `docs/implementation-guides/`, `assets/`, `reports/`)
- [x] Four implementation guides uploaded to `docs/implementation-guides/`
- [x] `PROJECT_ARCHITECTURE.md`, `CONTRIBUTING.md`, `README.md`, `DEVELOPMENT_ROADMAP.md`, `TASKS.md`
- [x] PR template, three issue templates, grouped initial issues (subject to GitHub token permissions)
- [x] Minimal C++17 `CMakeLists.txt` with no mandatory external dependencies (configuration verified)
- [x] `.gitignore`, `.gitkeep` placeholders, shared header baselines
- [x] Inconsistencies D1–D10 documented for resolution

**Exit criterion:** clean checkout configures with CMake; no fabricated implementation code.

---

## Stage 2 — Shared interfaces and data models ⬜ Not started

**Goal:** resolve architecture D3–D10 in one team-reviewed interface-freeze PR so all four members code against identical definitions.

- [ ] Obtain upstream `TraceOrbit_Project_Proposal.pdf` and `TraceOrbit DSA PRD.pdf` from the repository owner (D9) for exact CSV columns, full sample network and 7-step demo
- [ ] Ratify `MAX_PLANETS` / container policy (`include/Config.h`, D4)
- [ ] Assign single `MaxHeap<T>` owner and final API (D3)
- [ ] Agree `include/common/Status.h` (status tokens `ROUTE_UNAVAILABLE`, `NOT_CONNECTED`, `INSUFFICIENT_ROUTE_EVIDENCE`, validation result) and `include/common/IDs.h` (D10)
- [ ] Freeze full field sets for `Planet`, `Vehicle`, `CargoItem`, `Shipment`, `Transaction`, `TrackingEvent`, `Alert`, `InvestigationCase` with owners Eshal, Fahad, Momna
- [ ] Freeze `ShipmentStatus` vs. `VehicleStatus` enums (`Arrived` vs. `Delivered`, D8)
- [ ] Confirm `findRoute(...)` facade over `RouteOptimizer` (D5) and branch naming (D2)
- [ ] Finalize CSV schemas and create `data/` sample fixtures consistent with the guides' numerical acceptance values

**Exit criterion:** one approved interface-freeze PR merged to `main`; `main` compiles with all shared headers.

---

## Stage 3 — Individual module implementation (P0 core) ⬜ Not started

Four parallel feature branches; each module must remain independently compilable and must not wait for the others to integrate.

| Branch | Member | P0 deliverables |
|---|---|---|
| `feature/fahad-module` | Fahad | `SinglyLinkedList`, indexed `MinHeap`, `TransportationGraph`, `RouteOptimizer` (Dijkstra fuel/time/cost, BFS stops, DFS connectivity, path reconstruction, dynamic rerouting with `networkVersion`) |
| `feature/eshal-module` | Eshal | `HashTable`, `DoublyLinkedList`, `Shipment`, `Vehicle`, `CargoItem`, `Transaction`, `ShipmentManager`, `Inventory`, `VehicleManager`, `Marketplace`, `TransactionManager`, `FileManager`, `Application`, `main.cpp` |
| `feature/momna-module` | Momna | `BST`, `AVLTree`, `MaxHeap`, `TrackingEvent`, `Alert`, `InvestigationCase`, `TimelineManager` (Merge Sort), `InvestigationEngine` (7 rules), `AlertManager`, `ReportGenerator` |
| `feature/ayan-module` | Ayan | `EntityRef`, `Relationship`, `Queue`, `RelationshipGraph` (BFS/DFS typed discovery), `MapRenderer`, `InvestigationBoard`, `Dashboard`, `Screens` |

**Exit criterion:** each module compiles from a clean checkout and passes its own acceptance tests (guides §5).

---

## Stage 4 — Unit testing ⬜ Not started

- [ ] Select/confirm GoogleTest setup with the team (recommended, optional in CMake)
- [ ] `tests/GraphTests.cpp`, `tests/AdvancedAlgorithmsTests.cpp` (Fahad)
- [ ] `tests/ShipmentTests.cpp` (Eshal)
- [ ] `tests/InvestigationTests.cpp` (Momna)
- [ ] `tests/RelationshipTests.cpp` + UI state-transition tests (Ayan)
- [ ] Every §5 acceptance case, invalid input, boundary condition, and deterministic tie-breaker covered

**Exit criterion:** all module test suites pass; no task marked completed without passing tests.

---

## Stage 5 — Module integration ⬜ Not started

- [ ] Merge module PRs into `main` one at a time; verify a clean build after each merge
- [ ] Wire `findRoute(...)`, `addTrackingEvent(...)`, `addRelationship(...)` in `Application`
- [ ] Verify demo values end-to-end: `Earth→Moon→Mars` (35 fuel / 90 min) → block `Moon→Mars` → `Earth→Nova→Mars` (50 fuel / 90 min); `S-101` / `V-05` / `10 Iron`; 1,150 → 1,000 credits; 10:00→10:30 vs. 90 min alert priority 90; `S-101→V-05→S-107`
- [ ] `tests/IntegrationTests.cpp` (owner agreed in Stage 2)
- [ ] Coordinate `events.csv` / `alerts.csv` persistence between Eshal and Momna

**Exit criterion:** `main` builds and runs the core seven-step demonstration without Raylib.

---

## Stage 6 — Full system testing ⬜ Not started

- [ ] End-to-end scenario replay with `networkVersion` history and reroute cost accounting
- [ ] Data integrity: immutable events, historical prices/costs, correction events, undo/redo compensating events
- [ ] Negative/edge inputs across all modules; memory/leak checks
- [ ] Verify P0 has no regressions before starting any P1 work

**Exit criterion:** full demo passes with documented evidence (logs/CSV reports).

---

## Stage 7 — Raylib visualization (P1 / P2) ⬜ Not started

- [ ] `TRACEORBIT_BUILD_UI` target wired to Raylib (only after P0 is stable)
- [ ] Galaxy map: planets, routes, blocked/available/selected states, active shipment animation
- [ ] Dashboard, shipment overview, investigation board (alert → evidence → related entities)
- [ ] Judge-facing Algorithm Lab: BFS queue contents, visited nodes, chosen route, heap/alert priority, event ordering, MST overlay
- [ ] P2 polish only if time remains and no P0 regression: animations, undo/redo extras, advanced charts

**Exit criterion:** visualization uses core query results only; core DSA logic still builds without Raylib.

---

## Stage 8 — Final demonstration and documentation ⬜ Not started

- [ ] Verify and publish exact build/run/test instructions in `README.md` (only once verified)
- [ ] Complete `TASKS.md` status columns truthfully (implementation tasks only marked Completed when tests pass)
- [ ] Final viva/judge explanation notes aligned with §6 of each guide (Dijkstra negative weights, Prim vs. shortest path, Bellman–Ford O(VE), BST vs. AVL, two graphs, visual relationship ≠ misconduct)
- [ ] Export final investigation CSV report and clean working tree check

**Exit criterion:** reproducible clean-checkout build, passing tests, complete documentation.
