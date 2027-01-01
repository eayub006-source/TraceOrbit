# Eshal Module — Shipment, Cargo & Economics

Owner: Eshal Ayub · Branch: `feature/eshal-module` · Spec: `docs/implementation-guides/Eshal_Implementation_Guide.pdf`

This document describes what the module implements, the design decisions it makes, the
integration seams it exposes, and what remains open. Shared-interface changes are proposed
here, not applied, because the Stage 2 interface freeze (D3–D10) has not been ratified.

## 1. Scope and file map

| Area | Files |
|---|---|
| Models | `include/models/{CargoItem,Vehicle,Shipment,Transaction}.h` |
| Custom DSA | `include/data_structures/{HashTable,DoublyLinkedList,Stack}.h` |
| Validation | `include/logistics/{ValidationResult,InputValidation}.{h,cpp}` |
| Economics | `include/logistics/Economics.{h,cpp}` |
| Inventory / vehicles | `include/logistics/{Inventory,VehicleManager}.{h,cpp}` |
| Shipments | `include/logistics/ShipmentManager.{h,cpp}` |
| Market / trade | `include/logistics/{Marketplace,TradeOptimizer,TransactionManager}.{h,cpp}`, `include/logistics/ProfitMaxHeap.h` |
| Orchestration & undo | `include/logistics/{LogisticsState,LogisticsService}.{h,cpp}` |
| Integration seams | `include/logistics/IntegrationSeams.h` |
| Persistence | `include/storage/FileManager.{h,cpp}` |
| Controller | `include/Application.h`, `src/Application.cpp`, `src/main.cpp` |
| Tests | `tests/ShipmentTests.cpp` |

Build layering (CMake): `traceorbit_logistics` → `traceorbit_storage` → `traceorbit_app` → `TraceOrbit`
executable. No module in this chain links Raylib; the core builds with `-DTRACEORBIT_BUILD_UI=OFF`.

## 2. Layering

- `LogisticsState` aggregates the five stateful components (shipments, vehicles, inventory,
  marketplace, transactions). It is a value type and is the unit of undo/redo snapshots.
- `LogisticsService` is the only component that mutates `LogisticsState` for multi-step
  operations. Each command is atomic: on failure the pre-command state is restored and no
  undo entry is created.
- `FileManager` and `Application` sit above the service and never touch component internals.
- `main.cpp` only constructs `Application`, calls `initialize`, `run`, and `shutdown`.

## 3. Custom data structures

| Structure | Implementation notes |
|---|---|
| `HashTable<K,V>` | Separate chaining. Deterministic FNV-1a 64-bit hash for strings. Doubles the bucket count when load factor exceeds 0.75 (`rehash`). Supports `insert` (rejects duplicates), `update`, `insertOrUpdate`, `search`, `remove`, `clear`, `getLoadFactor`. |
| `DoublyLinkedList<T>` | Head/tail pointers, bidirectional traversal, `insertAt`, `removeAt`. Owns its nodes; no shared ownership. |
| `Stack<T>` | Contiguous growable array (`reserve` doubles capacity; a moved-from stack is revived on `push`). Used for undo and redo snapshot stacks. |
| `ProfitMaxHeap<T, Precedes>` | Binary max-heap with a comparator. `insert`, `extractMax`, `peekMax`, `buildHeap`. Used by `TradeOptimizer::recommend` for top-K ranking. |

Standard containers are not used in place of the required structures. `std::vector`/`std::string`
appear only as storage for CSV text and for the `LogisticsState` snapshot fields that are not
themselves the subject of the DSA requirement.

## 4. Key algorithms and rules

**Economics** (guide §4; all values are integer currency units, overflow-checked):

- `cargoWeight = Σ q × unitWeight`; `remainingCapacity = capacity − cargoWeight`
- `purchaseCost = Σ q × buyPrice`; `sellingRevenue = Σ q × sellPrice`
- `transportCost` = planned route cost `Σ fuel × fuelPricePerUnit + fee`, captured at creation and never changed
- `grossProfit = sellingRevenue − purchaseCost`
- `netProfit = sellingRevenue − purchaseCost − transportCost − otherExpenses`
- `profitMargin = netProfit / sellingRevenue × 100`, only when `sellingRevenue > 0`

**Reroute expense (interpretation — see §7).** `additionalRouteExpense = newRouteCost − actualRouteCost`,
where `actualRouteCost` is the cost of the route currently in use. Each reroute adds its delta to
`otherExpenses`, so `transportCost + otherExpenses` always equals the cost of the route in use.
The guide's wording, `previousPlannedRouteCost`, matches this for the first reroute. For later
reroutes, measuring against the original plan would double-count earlier deltas.

**Trade optimization** (`TradeOptimizer::recommend`): for each (origin, destination) market pair with a
reachable route, compute `expectedNetProfit = sellingRevenue − purchaseCost − route.totalCost`.
Candidates exceeding vehicle capacity are excluded. Ranking uses `ProfitMaxHeap` with the
`TradePrecedes` order: expected net profit descending, then origin ID ascending, then destination ID
ascending. This gives deterministic tie-breaking.

**Shipment lifecycle** (`ShipmentManager`):
`Created → Assigned → Dispatched → InTransit → Arrived → Delivered`; `Assigned`, `Dispatched`,
`Created` may move to `Cancelled`. `Delivered` and `Cancelled` are terminal. Removal is allowed only
for `Created` or `Cancelled`. `delayedShipmentIDs` covers `Dispatched` and `InTransit` shipments whose
expected arrival is before the query time. Source equal to destination is rejected with `InvalidRoute`.

**Inventory invariant:** `0 ≤ reserved ≤ stock`. Allocation reserves stock, cancellation or deletion
releases it, and delivery consumes it. After load, reserved stock must equal the cargo held by
non-terminal shipments, or the load fails with `PersistenceError`.

**Ledger:** append-only `TransactionManager`. Dispatch records `Purchase` and `TransportExpense`;
delivery records `Sale`; a non-zero reroute delta records `RerouteExpense` (negative = saving).
Records are never edited.

**Undo/redo:** each successful mutating command pushes a full `LogisticsState` copy onto the undo
stack and clears the redo stack. `undo` and `redo` swap snapshots between stacks. Tracking history is
not part of `LogisticsState`, so undo never removes it.

## 5. Validation

Every public mutator returns `ValidationResult { valid, code, field, reason }`. `field` names the
offending input (for example `capacity`, `quantity`, `transportCost`, `vehicles.csv:1`). Numeric
boundaries are inclusive: a load of exactly the capacity is accepted, one unit more is rejected
(`V-05`: capacity 400 accepts 400 and rejects 401).

## 6. Persistence

Six CSV files in a data directory: `vehicles.csv`, `resources.csv`, `market_quotes.csv`,
`shipments.csv`, `shipment_items.csv`, `transactions.csv`. Headers are defined once in `FileManager.h`.
Column names are **provisional** (D9): the project proposal and DSA PRD PDFs are absent from the
repository, so names are not taken from them. Output is sorted for byte-stable output. Loading builds
into a local `LogisticsState` and commits only on full success (all-or-nothing). Stored purchase and
revenue totals are checked against cargo-derived totals. If they differ, the load fails, and otherwise
the checked values are restored through `setFinancials`.

## 7. Decisions and open questions

| Ref | Status | Resolution / note |
|---|---|---|
| **D3** (`MaxHeap.h` claimed by Eshal and Momna) | **Resolved locally, flagged for Stage 2** | Eshal uses its own `logistics/ProfitMaxHeap.h`. Momna's `data_structures/MaxHeap.h` is not redefined or modified. Ratify at the interface-freeze PR. If the team prefers one shared heap, `ProfitMaxHeap` can be replaced by Momna's `MaxHeap<T>` with an adapter. |
| **Reroute baseline** | **Interpretation, needs confirmation** | Uses the route currently in use (`actualRouteCost`), not the original plan, for the delta. This matches the guide for the first reroute and avoids double-counting afterward. Confirm against the PRD. |
| **D4** `MAX_PLANETS = 128` | Pending | Not changed here. |
| **D5** `findRoute` facade | Pending | Eshal depends only on `IRouteProvider`. |
| **D8** ShipmentStatus tokens (`Arrived` vs `Delivered`) | Pending | Implemented as guide names; `Arrived` is distinct from `Delivered`. |
| **D9** missing PDFs | Open | CSV columns and full demo data are provisional. No values were invented. |
| **D10** `Status.h` / `IDs.h` | Pending | Status and IDs are currently local to the Eshal models. |

## 8. Integration requirements

**Fahad (routing).** Provide `RouteResult findRoute(int sourceID, int destinationID, OptimizationMode mode)`
matching `include/models/RouteResult.h`. On an unreachable pair, return `ROUTE_UNAVAILABLE` and
never a fabricated path. Eshal consumes it through `IRouteProvider`. Until it is wired, the
application uses `UnavailableRouteProvider`, which returns unreachable for every pair.

**Momna (tracking).** Provide `bool addTrackingEvent(const TrackingEvent&)`. `TrackingEvent` is not yet
defined in the shared headers, so no signature is invented here. Proposed use: shipment lifecycle
transitions emit immutable events. Corrections are compensating events, never edits. Eshal would
call this through a seam added after `TrackingEvent` is frozen.

**Ayan (relationships).** Provide `bool addRelationship(const EntityRef& from, const EntityRef& to,
RelationshipType type)`. Eshal would link shipments to vehicles, planets, and cargo through
`IRelationshipSink`.

**All.** No raw cross-module pointers. Entities are referenced by stable integer IDs. Any change
to a shared struct must be proposed in the interface-freeze PR before it is made.

## 9. Test coverage

`tests/ShipmentTests.cpp` is a self-contained harness (GoogleTest is not installed in the build
environment, so the suite runs without it; it is registered with CTest as `ShipmentTests`). It covers:
hash table (collision, duplicate, missing key, remove head/middle/tail, rehash and retrieve all keys);
linked list and stack (bidirectional traversal, moved-from stack); validation boundaries (`V-05`,
401/400, negative and overflow inputs, field-specific reasons); economics (`1150` expected net profit,
`+150` reroute → `1000`, margin only for positive revenue); shipment lifecycle and queries; inventory
invariant; vehicle capacity, fuel, and release on arrival or cancellation; trade ranking and tie-breaks;
undo/redo (exact restoration; a new command after undo clears redo; failed commands leave no undo entry);
CSV round-trip, header mismatch, and all-or-nothing load; and application command dispatch.

Results at the time of writing: **39 tests, 2077 checks, 0 failed**. The suite also passes under
AddressSanitizer and UBSan. A deliberately wrong expectation is detected, so the harness is not trivially passing.

## 10. Outstanding issues

1. Interface freeze (D3–D10) not ratified. D3 is resolved locally only.
2. Reroute baseline needs confirmation against the PRD (§7).
3. `TrackingEvent` and the Momna integration are not implemented. `ShipmentManager` does not emit tracking events yet.
4. Route provider is a stub (`UnavailableRouteProvider`). Shipment creation returns `ERROR [route]` until Fahad's module is wired in. Nothing fabricates a route.
5. CSV column names are provisional (D9).
6. Relationship integration with Ayan (`IRelationshipSink`) is defined as a seam but not connected to any caller.
