#pragma once

// TraceOrbit shared build configuration.
//
// STATUS: PROPOSED BASELINE — pending team ratification at the Stage 2 interface
// freeze (see docs/architecture/PROJECT_ARCHITECTURE.md, "Unresolved decisions").
//
// All four individual implementation guides reproduce:
//     struct RouteResult { ... int path[MAX_PLANETS]; ... };
// and state: "Use fixed capacity only if MAX_PLANETS is centrally defined;
// otherwise use the team's agreed custom dynamic sequence" and
// "Agree MAX_PLANETS / container policy and status types before coding."
//
// Defining MAX_PLANETS centrally here allows the exact RouteResult declaration
// from the guides to compile unchanged. If the team instead chooses a custom
// dynamic sequence, change this header in an interface-change PR before any
// module implements RouteResult.

constexpr int MAX_PLANETS = 128;
