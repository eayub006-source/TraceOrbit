# TraceOrbit

### Intelligent Interplanetary Logistics & Investigation System

**Track. Optimize. Investigate.**

TraceOrbit is a C++17 Data Structures and Algorithms (DSA) project that simulates an interplanetary logistics network of planets, spacecraft, shipments, transportation routes, cargo, transactions, tracking events, and investigations. It applies classical and advanced custom data structures and algorithms to a connected, reproducible logistics scenario.

> **Development status:** Academic project under active setup. **Stage 1 (repository and architecture setup) is complete; no module implementation exists yet.** All features below are *planned* unless explicitly marked implemented. See [`TASKS.md`](TASKS.md) for truthful task status and [`DEVELOPMENT_ROADMAP.md`](DEVELOPMENT_ROADMAP.md) for stages.

---

## Problem statement

A logistics operator needs to dispatch cargo between planets over a weighted transportation network, account for fuel, time, fees, capacity, and profit, keep an immutable chronological record of shipment events, and investigate suspicious delivery anomalies — while demonstrating why each chosen data structure and algorithm fits its problem.

TraceOrbit models this as four cooperating modules over shared value-type data models:

1. **Route optimization** on a weighted planet/route graph (Fahad).
2. **Shipment, cargo, vehicle and economic management** (Eshal).
3. **Tracking timelines, rule-based anomaly detection and explainable alerts** (Momna).
4. **Typed record-to-record relationship discovery and interactive visualization** (Ayan).

## Project objectives

- Apply theoretical DSA concepts to a practical, end-to-end simulation.
- Implement custom data structures and algorithms in C++17 (no standard-library substitutes for assigned structures).
- Demonstrate algorithmic efficiency through reproducible, numerically verified scenarios.
- Integrate four independently developed modules into one cohesive application.
- Present algorithm behavior and investigation evidence clearly to judges through a Raylib visualization layer.

## Planned core features

- **Route optimization:** minimum fuel, minimum time, minimum cost, minimum stops (Dijkstra + BFS), with dynamic rerouting on blocked links and `networkVersion` history.
- **Shipment & inventory management:** shipment validation, cargo weight/capacity checks, vehicle assignment and lifecycle, economic calculation (purchase, revenue, transport cost, net profit), MaxHeap trade recommendations, undo/redo, CSV persistence.
- **Tracking & investigation:** immutable events, Merge Sort chronological timelines, BST/AVL indexing, seven anomaly rules, explainable MaxHeap-prioritized alerts, CSV investigation reports (alerts are evidence for review, never proof of fraud).
- **Relationship discovery & visualization:** typed entity links, BFS minimum-hop chains, DFS component exploration, galaxy map, dashboard, investigation board, and an Algorithm Lab — all reading core query results rather than recomputing algorithms.

## Planned DSA concepts

| Data Structure / Algorithm | Planned application | Owner |
|---|---|---|
| Graph (Adjacency List) | Interplanetary transportation network | Fahad |
| Dijkstra's Algorithm | Minimum fuel / time / cost routes | Fahad |
| Breadth-First Search (BFS) | Minimum stops; relationship discovery | Fahad, Ayan |
| Depth-First Search (DFS) | Network connectivity; relationship components | Fahad, Ayan |
| Prim's Algorithm | Minimum spanning infrastructure / forest | Fahad |
| Bellman–Ford Algorithm | Signed financial/rebate diagnostic, negative-cycle detection | Fahad |
| Min Heap / Priority Queue (indexed) | Efficient Dijkstra / Prim key updates | Fahad |
| Custom Max Heap | Alert prioritization; profit recommendations | Momna, Eshal |
| Hash Table (separate chaining) | Fast shipment and entity lookup | Eshal |
| Doubly Linked List | Cargo and transaction history navigation | Eshal |
| Singly Linked List | Adjacency entries | Fahad |
| Stack | Undo/redo command history | Eshal |
| Custom FIFO Queue | BFS frontier | Ayan |
| BST / AVL Tree | Ordered and balanced `(timestamp, eventID)` event indexing | Momna |
| Merge Sort | Deterministic chronological timeline sorting | Momna |

## Simulation mapping

| TraceOrbit Concept | Real-World Equivalent |
|---|---|
| Planet | Warehouse / Distribution Center |
| Spaceship | Delivery Vehicle |
| Space Route | Transportation Route |
| Fuel | Transportation Expense |
| Cargo | Goods / Inventory |
| Credits | Money |
| Asteroid Storm | Route Disruption |
| Tracking Event | Shipment Tracking Record |
| Investigation Board | Shipment Auditing System |

## Planned demonstration scenario

A shipment `S-101` transports 10 units of Iron (10 × 5 weight = 50, vehicle `V-05` capacity 400) from Earth to Mars:

1. Cheapest available route: `Earth → Moon → Mars` (fuel `15 + 20 = 35`, time `30 + 60 = 90`).
2. `Moon → Mars` becomes unavailable.
3. Alternative route: `Earth → Nova → Mars` (fuel `20 + 30 = 50`, time `40 + 50 = 90`); direct `Earth → Mars` has fuel `80`, time `120`.
4. A recorded arrival 30 minutes after departure against a 90-minute historical minimum produces an impossible-travel alert (difference 60, priority 90).
5. Relationship discovery links `S-101 → V-05 → S-107` through two typed, evidence-backed links (a shared vehicle is a fact, not proof of misconduct).
6. Expected net profit of 1,150 credits drops by 150 in route disruption expense to 1,000 credits.
7. Investigation findings can be exported as a CSV report.

These numbers come from the acceptance tests in the implementation guides; they are **targets to verify**, not implemented results.

## Architecture overview

The application has one entry point (`src/main.cpp` → `Application` controller, owned by Eshal) composing four core modules over a shared foundation (`include/Config.h`, `include/common/`, `include/models/`, `include/data_structures/`). Raylib lives only in the optional presentation layer (`include/ui/`), so the core DSA logic builds and is testable independently.

There are **two distinct graphs**: a weighted *transportation graph* of planets and routes (Fahad), and an unweighted, typed *relationship graph* of records (Ayan).

Full module boundaries, shared data models, integration contracts, naming conventions and unresolved decisions are documented in [`docs/architecture/PROJECT_ARCHITECTURE.md`](docs/architecture/PROJECT_ARCHITECTURE.md).

## Repository structure

Canonical C++17 layout from the four implementation guides (§9), with GitHub collaboration and documentation additions:

```text
TraceOrbit/
├── .github/
│   ├── ISSUE_TEMPLATE/         # feature_request.yml, bug_report.yml, integration_issue.yml
│   └── pull_request_template.md
├── docs/
│   ├── implementation-guides/  # Fahad, Eshal, Momna, Ayan PDFs (primary technical source)
│   ├── architecture/
│   │   └── PROJECT_ARCHITECTURE.md
│   └── CONTRIBUTING.md         # pointer to root CONTRIBUTING.md
├── include/
│   ├── Config.h                # shared baseline (proposed MAX_PLANETS)
│   ├── common/                 # Status.h, IDs.h (Stage 2)
│   ├── models/                 # Route.h, RouteResult.h, EntityRef.h, Relationship.h (baselines)
│   ├── data_structures/        # custom containers, owned per architecture
│   ├── routing/                # Fahad
│   ├── logistics/              # Eshal
│   ├── relationships/          # Ayan
│   ├── investigation/          # Momna
│   ├── storage/                # Eshal
│   └── ui/                     # Ayan
├── src/                        # matching .cpp files + main.cpp + Application.cpp
├── tests/                      # GraphTests.cpp, ShipmentTests.cpp, InvestigationTests.cpp, ...
├── assets/
├── data/                       # planets.csv, routes.csv, vehicles.csv, resources.csv, ...
├── reports/                    # generated investigation CSV reports (Git-ignored)
├── CMakeLists.txt
├── .gitignore
├── README.md
├── CONTRIBUTING.md
├── DEVELOPMENT_ROADMAP.md
└── TASKS.md
```

Empty directories use `.gitkeep` placeholders; no empty or fabricated `.cpp` implementation stubs are committed.

## Team responsibilities

Each member's guide in [`docs/implementation-guides/`](docs/implementation-guides/) is their precise build contract (files owned, algorithms, formulas, acceptance tests, and definition of done).

| Team Member | Primary Responsibility | Guide | Feature branch |
|---|---|---|---|
| Fahad Mehmood | Transportation Graph & Route Optimization | [`Fahad_Implementation_Guide.pdf`](docs/implementation-guides/Fahad_Implementation_Guide.pdf) | `feature/fahad-module` |
| Eshal Ayub | Shipment, Cargo, Vehicle & Economic Management; Integration | [`Eshal_Implementation_Guide.pdf`](docs/implementation-guides/Eshal_Implementation_Guide.pdf) | `feature/eshal-module` |
| Momna Khalid | Tracking, Timeline & Investigation Intelligence | [`Momna_Implementation_Guide.pdf`](docs/implementation-guides/Momna_Implementation_Guide.pdf) | `feature/momna-module` |
| Ayan Asif Hashmi | Relationship Graph & Visualization | [`Ayan_Implementation_Guide.pdf`](docs/implementation-guides/Ayan_Implementation_Guide.pdf) | `feature/ayan-module` |

## Technology stack

- **Language:** C++17
- **Build:** CMake 3.16+ (core has no mandatory third-party dependency)
- **Visualization (optional):** Raylib — presentation layer only
- **Recommended testing:** GoogleTest (optional, detected by CMake when enabled)
- **Data export:** CSV
- **Version control:** Git & GitHub

## Getting started

```bash
git clone https://github.com/eayub006-source/TraceOrbit.git
cd TraceOrbit
git checkout -b feature/<your-module>
```

See [`CONTRIBUTING.md`](CONTRIBUTING.md) for the complete workflow, Conventional Commits, coding standards and PR rules.

### Build (verified baseline only)

CMake configuration of the Stage 1 core-only baseline has been verified:

```bash
cmake -S . -B build
```

Optional dependency detection (`-DTRACEORBIT_BUILD_UI=ON -DTRACEORBIT_BUILD_TESTS=ON`) gracefully disables the Raylib/GoogleTest targets when those packages are absent. **Executable and unit-test build/run instructions will be published here once Stage 3 lands `src/main.cpp` and Stage 4 lands test executables** — until then, no runnable build is claimed.

## Development status

Stage 1 — Repository and architecture setup: **complete**.
Stages 2–8 (shared interface freeze, module implementation, unit testing, integration, full system testing, Raylib visualization, final demo): **not started**.

---

**TraceOrbit — Track. Optimize. Investigate.**
