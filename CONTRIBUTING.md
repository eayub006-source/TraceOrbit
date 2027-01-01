# Contributing to TraceOrbit

**Track. Optimize. Investigate.**

This guide defines the collaborative Git workflow for the four-member TraceOrbit team. Read it together with [`docs/architecture/PROJECT_ARCHITECTURE.md`](docs/architecture/PROJECT_ARCHITECTURE.md) and **your own implementation guide** in `docs/implementation-guides/` before writing code.

---

## 1. Development environment

| Requirement | Minimum | Notes |
|---|---|---|
| C++ compiler | C++17 (GCC 12 / Clang 14 / MSVC 19.2x) | Core DSA logic must have **no third-party dependency** |
| CMake | 3.16+ | Used for configuration and builds |
| Raylib | Optional | Visualization layer only (`TRACEORBIT_BUILD_UI=ON`); never a dependency of core modules |
| GoogleTest | Recommended, optional | Recommended test framework (cited in all four guides §11); enabled via `TRACEORBIT_BUILD_TESTS=ON`; not bundled or required to build core |
| Git + GitHub | — | SSH or HTTPS; configure `user.name` and `user.email` |

Initial baseline configuration (verified at Stage 1):

```bash
cmake -S . -B build
cmake --build build
```

`cmake -S . -B build -DTRACEORBIT_BUILD_UI=ON -DTRACEORBIT_BUILD_TESTS=ON` auto-detects optional dependencies; missing Raylib or GoogleTest disables only the optional target, leaving the core buildable. Executable and test targets will be added as Stage 3 implementation lands — **no fabricated `main.cpp` or test stubs exist yet**.

---

## 2. C++17 coding standards

- Target **C++17**; no compiler-specific extensions (`CMAKE_CXX_EXTENSIONS OFF`).
- Implement all required data structures **custom** — do not substitute `std::list`, `std::priority_queue`, `std::map`, `std::unordered_map`, `std::vector`, or `std::sort` for an assigned DSA structure (e.g. Fahad's `SinglyLinkedList` explicitly forbids `std::list`; Momna's timeline requires custom Merge Sort).
- Use value semantics and **stable integer IDs** across module boundaries. Never store or pass raw pointers to records owned by another module.
- Handle invalid input explicitly: negative weights/costs/quantities, duplicate IDs, unknown planet/vehicle/resource IDs, unreachable routes, empty collections, disconnected graphs.
- Prefer deterministic behavior: explicit tie-breakers (e.g. `(timestamp, eventID)` ordering; alert priority → created timestamp → alert ID), deterministic string hashing, no reliance on unstable sort order.
- Keep headers self-contained; shared model types remain in the global namespace to match the guide declarations. Use anonymous namespaces for translation-unit-local helpers.
- Compile warning-clean (`-Wall -Wextra`); no known memory leaks or double-frees (Definition of Done in all four guides §8).
- Never commit generated build folders, IDE caches, executables, CSV reports, credentials, or personal data (`.gitignore` covers common cases).

### Naming conventions

| Element | Convention | Example |
|---|---|---|
| Types / structs / enums | `PascalCase` | `RouteResult`, `InvestigationEngine` |
| Functions / methods | `camelCase` | `findRoute`, `recordEvent` |
| Variables / parameters | `camelCase` | `networkVersion`, `totalFuel` |
| Constants / config | `UPPER_SNAKE_CASE` | `MAX_PLANETS` |
| Header / source files | Match primary type | `TransportationGraph.h`, `TransportationGraph.cpp` |
| Include guards | `#pragma once` | — |

---

## 3. Folder ownership

Canonical layout is defined in [`PROJECT_ARCHITECTURE.md`](docs/architecture/PROJECT_ARCHITECTURE.md#3-canonical-repository-layout) (based on the identical §9 layout in all four guides). One owner per file:

| Member | Owns |
|---|---|
| **Fahad Mehmood** | `include/routing/`, `include/data_structures/SinglyLinkedList.h`, `include/models/Route.h` + `RouteResult.h` (shared baseline), `tests/GraphTests.cpp`, `tests/AdvancedAlgorithmsTests.cpp` |
| **Eshal Ayub** | `include/logistics/`, `include/storage/`, `include/data_structures/HashTable.h`, `DoublyLinkedList.h`, `Stack.h`, `include/models/Shipment.h`, `Vehicle.h`, `CargoItem.h`, `Transaction.h`, `src/Application.cpp`, `src/main.cpp`, `tests/ShipmentTests.cpp` |
| **Momna Khalid** | `include/investigation/`, `include/data_structures/BST.h`, `AVLTree.h`, `MaxHeap.h` (proposed sole owner — see architecture D3), `include/models/TrackingEvent.h`, `Alert.h`, `InvestigationCase.h`, `tests/InvestigationTests.cpp` |
| **Ayan Asif Hashmi** | `include/relationships/`, `include/ui/`, `include/data_structures/Queue.h`, `include/models/EntityRef.h` + `Relationship.h` (shared baseline), `tests/RelationshipTests.cpp`, UI state tests |
| **Shared baseline (Team Lead until Stage 2 freeze)** | `include/Config.h`, `include/models/Route.h`, `RouteResult.h`, `EntityRef.h`, `Relationship.h`, `CMakeLists.txt`, `docs/`, `.github/` |

Do not edit another member's owned files directly. Open an issue or PR against the owner instead.

---

## 4. Branching workflow

**`main` is always stable.** No direct pushes to `main`; every change enters through a pull request with review (branch protection must be enabled by the repository owner — see final setup report).

Clone and create your branch:

```bash
git clone https://github.com/eayub006-source/TraceOrbit.git
cd TraceOrbit
git checkout main
git pull origin main
git checkout -b feature/fahad-module      # use your assigned branch below
```

### Canonical feature branches (per implementation guides §7)

| Member | Branch | Descriptive alias from task plan |
|---|---|---|
| Fahad Mehmood | `feature/fahad-module` | `feature/transportation-graph` |
| Eshal Ayub | `feature/eshal-module` | `feature/shipment-management` |
| Momna Khalid | `feature/momna-module` | `feature/investigation-system` |
| Ayan Asif Hashmi | `feature/ayan-module` | `feature/relationship-graph` |

The guides' names are canonical (all four agree); the descriptive column is an alias mapping only — do **not** create both. Other branch types:

```bash
git checkout -b fix/short-description      # e.g. fix/dijkstra-negative-weight
git checkout -b docs/short-description     # e.g. docs/clarify-csv-schema
git checkout -b integration/short-description  # interface-freeze / cross-module PRs
```

Keep branches short-lived and commit small logical units. Sync regularly:

```bash
git fetch origin
git rebase origin/main
```

Never force-push to `main` or to a shared branch (force-push only your own feature branch with `--force-with-lease` after agreement).

---

## 5. Commit conventions (Conventional Commits)

Format: `<type>(<scope>): <short imperative summary>`

Scopes: `graph`, `shipment`, `tracking`, `investigation`, `relationships`, `ui`, `storage`, `structures`, `build`, `docs`, `tests`.

Examples:

```text
feat(graph): implement adjacency list
feat(shipment): add shipment management
feat(tracking): implement AVL event index
feat(investigation): add anomaly detection
fix(graph): correct route calculation
docs: update architecture documentation
test(shipment): add shipment validation tests
```

Use `feat`, `fix`, `test`, `docs`, `refactor`, `build`, `chore`, `ci`. Include the test or sample input that proves each algorithm works in the same logical unit where practical (guides §7).

---

## 6. Pull request workflow

1. Push your feature branch: `git push -u origin feature/fahad-module`
2. Open a PR into `main` and fill in `.github/pull_request_template.md` completely: purpose/summary, module affected, changes made, related issue, build command, tests run, integration impact, screenshots/logs if applicable, known limitations.
3. Link the grouped GitHub issue for your module (`Closes #N`).
4. Verify a clean checkout builds: `cmake -S . -B build && cmake --build build`, plus your module's acceptance tests.
5. Request review from at least one teammate (and from owners of any shared interface you touched).
6. Address review comments, rebase onto `main` if it moved, and merge only after approval and passing checks.

---

## 7. Testing requirements

- Every acceptance test listed in §5 of your implementation guide must pass before your module is marked complete in `TASKS.md`. Do **not** mark a task completed merely because documentation or a header exists.
- Add tests to your owned file (`tests/GraphTests.cpp`, `tests/ShipmentTests.cpp`, `tests/InvestigationTests.cpp`, `tests/RelationshipTests.cpp`, `tests/AdvancedAlgorithmsTests.cpp`), plus integration tests in `tests/IntegrationTests.cpp` during Stage 5/6 (assign owner in Stage 2).
- Recommended framework: **GoogleTest** (referenced in all four guides §11). Do not vendor it without team agreement; `CMakeLists.txt` detects it optionally.
- Cover invalid inputs, boundary values, disconnected/cyclic cases, deterministic tie-breakers, and historical `routeVersion` behavior.
- Report tests actually run in the PR; never claim a test passed without running it.

---

## 8. Integration rules

- Keep your module independently compilable at all times; do not wait until the end to integrate (§7 of all guides).
- Never rename shared structs, enums, CSV columns, or public methods without a team discussion and a dedicated interface-change PR (§7 of all guides).
- Resolve Stage 2 open decisions (D3–D10 in `PROJECT_ARCHITECTURE.md §12`) in one interface-freeze PR before module implementation.
- Once a shared header is frozen, all consumers update in the same PR or coordinated PRs; `main` must compile after every merge.

---

## 9. Conflict resolution

1. Fetch and rebase onto the latest `main`: `git fetch origin && git rebase origin/main`.
2. If a conflict occurs in a file you own, resolve it yourself while preserving the other side's agreed interface contract.
3. If a conflict occurs in a **shared header** (`include/Config.h`, `include/models/*`) or CSV schema, stop and discuss with the affected owners — do not silently pick one side. Open an `integration` issue if needed.
4. After resolving, rebuild and re-run your tests before continuing the rebase (`git rebase --continue`).
5. If the rebase becomes unmanageable, abort (`git rebase --abort`) and ask for a short pairing session rather than discarding a teammate's work.
