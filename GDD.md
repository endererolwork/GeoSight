# GeoSight — Design Document

> Decision support on real terrain: **where to place observation posts** and **which route is least visible**, answered with Monte Carlo line-of-sight sampling over Cesium-streamed terrain of Ankara.

| | |
|---|---|
| Engine | Unreal Engine 5.3, C++ (upgrade to 5.5 planned) |
| Terrain | Cesium for Unreal v2.17.0 (Cesium World Terrain + satellite imagery) |
| Area | Elmadağ massif, south-east of Ankara, Türkiye |
| Author | Ender Erol ([@endererolwork](https://github.com/endererolwork)) |
| Status | M3 done — Monte Carlo visibility heatmap; next: M4 observer placement |

---

## 1. Scenario

A defending unit must hold a sector around **Elmadağ** (≈ 39.82 N, 33.01 E, ridge tops around 1,700–1,900 m) that overlooks the eastern approaches to Ankara. The commander has a limited number of observation posts (OPs) and needs two answers:

1. **Observer placement** — given *N* posts and a set of candidate positions, which combination sees the most of the area of interest (AOI), weighted by how important each part of the AOI is?
2. **Covert route** — given a start and a goal, which path minimises the chance of being seen by the current (or a hypothetical) observer set?

The tool does not claim tactical truth. It is a transparent, reproducible model whose assumptions (sensor range, noise, terrain resolution) are visible and adjustable, so a user can ask *what if*.

## 2. Features

### 2.1 Line-of-sight service (M2, done)
- `FLineOfSightService` lifts observer and target by `FSightHeights` (e.g. 1.8 m standing, 0.5 m prone, 2.5 m vehicle) and asks an injected `ILineOfSightQuery` whether the segment is clear.
- `FWorldLineOfSightQuery` answers with a physics line trace against the streamed Cesium terrain tiles; `FHeightFieldLineOfSightQuery` ray-marches an `IHeightField` (analytic terrain for tests).
- Returns `FLineOfSightResult` (visible / blocked + first blocking point).
- `ULineOfSightDebugComponent` draws the result in the editor and in Play: green = visible, red = eye to obstruction, grey = hidden remainder.

### 2.2 Monte Carlo visibility (M3, done)
Real sensors and real maps are uncertain, so a single ray is not the answer. For each AOI cell the visibility is estimated as a **probability**:

- **Terrain sampling** — *k* jittered target points inside the cell instead of the cell centre.
- **Sensor noise** — observer position error (GPS σ), eye-height variation and a range-dependent detection probability `Pd(r)` (e.g. logistic fall-off).
- **Estimator** — `P(visible) = mean(Pd(r_i) · LOS_i)` over samples, with the standard error reported so the user sees how converged a cell is.
- Deterministic seeds so results are reproducible and testable: every cell owns an `FRandomStream` seeded from `HashCombine(Seed, CellIndex)`, so the result does not depend on cell order or thread scheduling.
- Sampling is stratified: the cell is split into ⌈√k⌉² strata and one jittered point is drawn per stratum (`FStratifiedCellSampler`), which lowers variance compared with plain uniform sampling.
- **Threading.** `FMonteCarloVisibilityEstimator` uses `ParallelFor` over cells. The core is thread-safe (const strategies, per-cell RNG, per-cell output slot), so tests run it in parallel and check it matches the serial result bit for bit. In the editor, `AVisibilityHeatmap` keeps `bParallelTraces = false` by default: the Unreal adapters call `UWorld::LineTraceSingleByChannel`, and while scene queries are safe from worker threads once physics is idle, Cesium can add or remove tile colliders on the game thread at the same time. Parallel traces are an opt-in (advanced) setting; M7 profiling decides whether to move the work to an async task over a snapshot of the tiles.

### 2.3 Heatmap overlay (M3, done)
- `AVisibilityHeatmap` builds one quad per cell on a `UProceduralMeshComponent`, draped a few metres above the terrain (corner heights from `FWorldHeightField`, a downward trace on the Cesium tiles). Vertex colours come from the Viridis palette (perceptually uniform, colour-blind safe) and a translucent vertex-colour material.
- **Compute Heatmap** / **Clear Heatmap** buttons in the Details panel (`CallInEditor`); read-only results show compute time, mean probability, worst standard error and terrain misses (cells whose tiles had not loaded).
- Legend and per-observer toggle come with the UI in M6.

### 2.4 Observer placement optimiser (M4)
- Input: candidate positions (manual picks or auto-generated on ridges/peaks), number of posts *N*, AOI weights.
- Objective: maximise weighted coverage `Σ w_c · (1 − Π_o (1 − P_o,c))` (probability at least one observer sees cell *c*).
- Greedy algorithm with lazy evaluation (submodular objective → (1 − 1/e) guarantee), optional local-search refinement.

### 2.5 Least-visible route (M5)
- Grid over the AOI; each cell cost = `distance · (1 + α · P(seen)) + slope penalty`.
- A* with an admissible heuristic (straight-line distance × minimum cost factor).
- Outputs the path, total exposure and a per-segment exposure profile.

### 2.6 UI / what-if tools (M6)
- Place, drag, delete observers on the terrain; re-run incrementally.
- Sliders for sensor range, noise, sample count, α.
- Compare two scenarios side by side (coverage %, route exposure).

### 2.7 Quality (M7)
- Unreal Automation tests for core algorithms; Unreal Insights traces; README with GIF and performance table.

## 3. Architecture

### 3.1 Principles
- **C++ first, no gameplay logic in Blueprints.** Classes are written in C++ following OOP and SOLID; the editor is used only to place actors and edit data in the Details panel. Blueprint exposure is added only where a UI binding truly needs it (M6).
- **Small value types** for domain data (e.g. `GeoSight::Geo::FGeodeticPosition`): immutable, validated on creation, independent of `UObject`.
- **Core logic is plain C++** (no `UObject`), so it is fast, deterministic and unit-testable without a world.
- **Unreal-facing code is thin adapters**: actors and components translate between the engine/Cesium and the core.
- **Interfaces for the things that vary**: how we test LOS, how we sample, how we score — swap implementations without touching callers (Open/Closed, Dependency Inversion).

### 3.2 Modules

| Module | Type | Contents |
|---|---|---|
| `GeoSightCore` | Runtime, no UObjects | geodetic types, height fields, line-of-sight service, area grid, sampling, detection models, Monte Carlo estimator, colour map + heatmap mesh; later: optimiser, A* |
| `GeoSight` | Runtime | actors/components, Cesium adapters, heatmap rendering |
| `GeoSightTests` | Editor | Automation specs for the core (`GeoSight.Core.*`) |
| `GeoSightEditor` *(M6, optional)* | Editor | tools/panels |

`GeoSightEditor` is added only when there is editor tooling to put in it.

### 3.3 Key types (built through M3, then planned)

```text
// GeoSightCore (plain C++) - built
FGeodeticPosition          // M1: immutable WGS84 value type
ILineOfSightQuery          // M2: virtual FLineOfSightResult Trace(FromMeters, ToMeters) const = 0
FLineOfSightService        // M2: applies FSightHeights, delegates to ILineOfSightQuery
IHeightField, FGaussianHillHeightField, FHeightFieldLineOfSightQuery  // M2: analytic terrain + ray march
FAreaGrid                  // M3: row-major grid of square cells in metres
ICellSampler               // M3: Sample(CellMin, CellSize, Count, FRandomStream&, Out); FStratifiedCellSampler
IDetectionModel            // M3: Probability(RangeMeters); FPerfectDetectionModel, FLogisticDetectionModel
FMonteCarloVisibilityEstimator // M3: ILineOfSightQuery + IHeightField + ICellSampler + IDetectionModel -> FCellVisibility{P, SE}
IColorMap, FViridisColorMap, FHeatmapMeshBuilder // M3: probability -> coloured, draped mesh (metres)

// GeoSightCore - planned
class  ICoverageScorer     { virtual double Score(const FCoverageMatrix&, TConstArrayView<int32> Chosen) const = 0; }
class  FGreedyPlacementOptimiser // uses ICoverageScorer
class  FAStarRouter        // uses a cost grid built from visibility

// GeoSight (Unreal) - built
AGeoAnchoredMarker         // M1: actor pinned by lat/lon/height via UCesiumGlobeAnchorComponent
FWorldLineOfSightQuery     // M2: ILineOfSightQuery backed by UWorld line traces on Cesium tiles
ULineOfSightDebugComponent // M2: green/red sight lines
FWorldHeightField          // M3: IHeightField backed by a downward trace on the Cesium tiles
AVisibilityHeatmap         // M3: Compute Heatmap button, procedural mesh overlay

// GeoSight - planned
AObserverPost, ARoutePlanner
```

Tests inject `FHeightFieldLineOfSightQuery` over an analytic `FGaussianHillHeightField` so every algorithm is verified without streaming terrain.

### 3.4 Coordinates
- All user-facing positions are **WGS84 latitude/longitude + ellipsoidal height**.
- `ACesiumGeoreference` defines the Unreal origin near Elmadağ to keep float precision high.
- Conversion goes through Cesium (`UCesiumGlobeAnchorComponent`, `ACesiumGeoreference::TransformLongitudeLatitudeHeightPositionToUnreal`).

## 4. Milestones

| # | Goal | Done when |
|---|---|---|
| **M1** | Cesium terrain + geo-anchored marker | Level shows Cesium World Terrain + imagery around Elmadağ; `AGeoAnchoredMarker` cube appears at the given lat/lon/height on Play |
| **M2** ✓ | Line-of-sight service | `ILineOfSightQuery` + terrain trace implementation; debug draw of rays; Automation tests with an analytic heightfield |
| **M3** ✓ | Monte Carlo visibility heatmap | Per-cell probability with sensor noise + terrain sampling; overlay on terrain; seedable, converges with sample count |
| **M4** | Observer placement optimiser | Greedy (lazy) optimiser picks *N* posts; coverage % shown; tested against brute force on small cases |
| **M5** | Least-visible route | A* on visibility-cost grid; route drawn on terrain with exposure profile |
| **M6** | UI / what-if tools | Interactive placement, parameter sliders, scenario comparison |
| **M7** | Profiling, tests, polish | Unreal Insights captures, performance table, full Automation suite, README GIF |

## 5. Non-goals
- No real classified data, no weapon effects, no multiplayer.
- No claim of operational accuracy: terrain is a public global DEM; the model is a teaching/portfolio tool.

## 6. Risks
| Risk | Mitigation |
|---|---|
| Tile streaming makes traces depend on loaded LOD | Force a minimum LOD around the AOI before sampling; record LOD in results |
| Monte Carlo cost (cells × observers × samples) | Async tasks, early termination on converged cells, cache LOS per (observer, cell) |
| Cesium ion token leaking in a public repo | Token asset git-ignored + pre-commit hook (see WORKFLOW.md) |
