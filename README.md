# TraceOrbit

### Intelligent Interplanetary Logistics & Investigation System

**Track. Optimize. Investigate.**

TraceOrbit is a C++-based interplanetary logistics and shipment investigation simulator developed as a Data Structures and Algorithms (DSA) project. It simulates a network of planets, transportation routes, spacecraft, cargo shipments, and transactions while demonstrating how fundamental and advanced data structures can solve real-world logistics problems.

The system combines route optimization, shipment management, event tracking, relationship discovery, and anomaly detection in one interactive simulation.

---

## Overview

Imagine a logistics network operating between different planets. Every planet represents a distribution center, every spaceship acts as a delivery vehicle, and every route represents a transportation connection.

TraceOrbit allows users to manage this network, optimize shipment routes, monitor delivery events, investigate suspicious activities, and analyze transportation costs and profits.

The project applies classical Data Structures and Algorithms to a practical logistics scenario.

## Key Features

- **Route Optimization:** Find efficient transportation routes based on fuel consumption, travel time, and transportation cost.
- **Dynamic Rerouting:** Find alternative routes when an existing transportation route becomes unavailable.
- **Shipment Management:** Create and manage shipments, cargo, vehicles, and delivery information.
- **Economic Analysis:** Calculate transportation expenses, revenue, and shipment profitability.
- **Shipment Tracking:** Maintain chronological records of shipment activities and delivery events.
- **Anomaly Detection:** Identify unusual shipment activities and generate investigation alerts.
- **Relationship Discovery:** Explore connections between shipments, vehicles, planets, transactions, and tracking events.
- **Investigation Reports:** Generate structured reports and export investigation data to CSV.

## Data Structures & Algorithms

TraceOrbit demonstrates the practical implementation of the following concepts:

| Data Structure / Algorithm | Application |
|---|---|
| Graph (Adjacency List) | Interplanetary transportation network |
| Dijkstra's Algorithm | Shortest and cheapest route optimization |
| Breadth-First Search (BFS) | Network and relationship exploration |
| Depth-First Search (DFS) | Network traversal and investigation |
| Prim's Algorithm | Minimum spanning transportation network |
| Bellman–Ford Algorithm | Shortest paths with negative-weight support |
| Min Heap / Priority Queue | Efficient route selection |
| Max Heap | Alert prioritization and profit recommendations |
| Hash Table | Fast shipment and entity lookup |
| Binary Search Tree (BST) | Organized shipment/event indexing |
| AVL Tree | Balanced event indexing |
| Merge Sort | Sorting shipment and investigation records |
| Doubly Linked List | Shipment history and event navigation |
| Queue | Processing investigation and relationship requests |

## How It Works

The simulation uses a space-based environment to represent a conventional logistics system.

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

## Example Simulation

A shipment, `S-101`, is created to transport 10 units of Iron from Earth to Mars using vehicle `V-05`.

1. The system identifies the cheapest available route: Earth → Moon → Mars.
2. The Moon → Mars route becomes unavailable.
3. TraceOrbit calculates an alternative route: Earth → Nova → Mars.
4. A shipment arrival event is recorded with an unusually short delivery duration.
5. The system generates an investigation alert based on the suspicious event.
6. Investigators discover another shipment, `S-107`, connected through vehicle `V-05`.
7. The investigation results can be exported into a CSV report.

This scenario demonstrates how multiple data structures and algorithms work together to solve a connected problem.

## Technology Stack

- **Language:** C++
- **C++ Standard:** C++17
- **Visualization:** Raylib
- **Version Control:** Git & GitHub
- **Data Export:** CSV

## Project Structure

```text
TraceOrbit/
│
├── src/
│   ├── graph/
│   ├── shipment/
│   ├── tracking/
│   ├── investigation/
│   ├── structures/
│   ├── algorithms/
│   └── main.cpp
│
├── include/
│
├── assets/
│
├── data/
│
├── reports/
│
├── tests/
│
├── docs/
│
├── README.md
└── .gitignore
```

*The directory structure represents the proposed organization and may evolve during development.*

## Team

Developed collaboratively as an academic Data Structures and Algorithms project.

| Team Member | Primary Responsibility |
|---|---|
| Fahad Mehmood | Transportation Graph & Route Optimization |
| Eshal Ayub | Shipment, Cargo & Economic Management |
| Momna Khalid | Tracking, Timeline & Investigation Intelligence |
| Ayan Asif Hashmi | Relationship Graph & Visualization |

## Project Objectives

- Apply theoretical DSA concepts to a practical simulation.
- Implement custom data structures and algorithms in C++.
- Demonstrate algorithmic efficiency through real-world-inspired scenarios.
- Integrate multiple modules into one cohesive application.
- Develop an interactive and understandable representation of complex logistics operations.

## Development Status

TraceOrbit is an academic project under development. Features and implementation details may evolve as individual modules are integrated and tested.

---

**TraceOrbit — Track. Optimize. Investigate.**
