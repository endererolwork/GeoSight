# GeoSight — Design Document

> Decision support on real terrain: **where to place observation posts** and **which route is least visible**, answered with Monte Carlo line-of-sight sampling over Cesium-streamed terrain of Ankara.

| | |
|---|---|
| Engine | Unreal Engine 5.3, C++ (upgrade to 5.5 planned) |
| Terrain | Cesium for Unreal v2.17.0 (Cesium World Terrain + satellite imagery) |
| Area | Elmadağ massif, south-east of Ankara, Türkiye |
| Author | Ender Erol ([@endererolwork](https://github.com/endererolwork)) |
| Status | M1 — terrain + geo-anchored marker |

---

## 1. Scenario

A defending unit must hold a sector around **Elmadağ** (≈ 39.82 N, 33.01 E, ridge tops around 1,700–1,900 m) that overlooks the eastern approaches to Ankara. The commander has a limited number of observation posts (OPs) and needs two answers:

1. **Observer placement** — given *N* posts and a set of candidate positions, which combination sees the most of the area of interest (AOI), weighted by how important each part of the AOI is?
2. **Covert route** — given a start and a goal, which path minimises the chance of being seen by the current (or a hypothetical) observer set?

The tool does not claim tactical truth. It is a transparent, reproducible model whose assumptions (sensor range, noise, terrain resolution) are visible and adjustable, so a user can ask *what if*.

## 2. Features

### 2.1 Line-of-sight service (M2)
- Ray-marches from an observer eye point to a target point against the streamed Cesium terrain (physics line traces against tile collision).
- Returns a `FLosResult` (visible / blocked, blocking point, clearance margin).
- Observer eye height and target height are parameters (e.g. 1.8 m standing, 0.5 m prone, 2.5 m vehicle).

### 2.2 Monte Carlo visibility (M3)
Real sensors and real maps are uncertain, so a single ray is not the answer. For each AOI cell the visibility is estimated as a **probability**:

- **Terrain sampling** — *k* jittered target points inside the cell instead of the cell centre.
- **Sensor noise** — observer position error (GPS σ), eye-height variation and a range-dependent detection probability `Pd(r)` (e.g. logistic fall-off).
- **Estimator** — `P(visible) = mean(Pd(r_i) · LOS_i)` over samples, with the standard error reported so the user sees how converged a cell is.
- Deterministic seeds so results are reproducible and testable.

### 2.3 Heatmap overlay (M3)
- Visibility probability per cell rendered as a coloured overlay draped on the terrain (dynamic texture or instanced decals).
- Perceptually uniform sequential palette, legend, toggle per observer.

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
| `GeoSightCore` *(M2+)* | Runtime, no UObjects | grid, sampling, Monte Carlo estimator, optimiser, A* |
| `GeoSight` | Runtime | actors/components, Cesium adapters, heatmap rendering |
| `GeoSightTests` *(M2+)* | Editor/Developer | Automation specs for the core |
| `GeoSightEditor` *(M6, optional)* | Editor | tools/panels |

M1 ships only the `GeoSight` module; the others are added when there is code to put in them.

### 3.3 Key types (planned)

```text
// GeoSightCore (plain C++)
struct FGeoCell            { FVector2D Center; double Weight; }
class  IVisibilityQuery    { virtual bool HasLineOfSight(const FVector& From, const FVector& To) const = 0; }
class  ISampler            { virtual void Sample(const FGeoCell&, FRandomStream&, TArray<FVector>& Out) const = 0; }
class  IDetectionModel     { virtual double Probability(double RangeMeters) const = 0; }
class  FMonteCarloVisibility   // uses IVisibilityQuery + ISampler + IDetectionModel
class  ICoverageScorer     { virtual double Score(const FCoverageMatrix&, TConstArrayView<int32> Chosen) const = 0; }
class  FGreedyPlacementOptimiser // uses ICoverageScorer
class  FAStarRouter        // uses a cost grid built from visibility

// GeoSight (Unreal)
FGeodeticPosition          // M1: immutable WGS84 value type (plain C++)
AGeoAnchoredMarker         // M1: actor pinned by lat/lon/height via UCesiumGlobeAnchorComponent
FTerrainLineTraceQuery     // IVisibilityQuery backed by UWorld line traces on Cesium tiles
UVisibilityHeatmapComponent
AObserverPost, ARoutePlanner
```

Tests inject a fake `IVisibilityQuery` (e.g. analytic heightfield) so every algorithm is verified without streaming terrain.

### 3.4 Coordinates
- All user-facing positions are **WGS84 latitude/longitude + ellipsoidal height**.
- `ACesiumGeoreference` defines the Unreal origin near Elmadağ to keep float precision high.
- Conversion goes through Cesium (`UCesiumGlobeAnchorComponent`, `ACesiumGeoreference::TransformLongitudeLatitudeHeightPositionToUnreal`).

## 4. Milestones

| # | Goal | Done when |
|---|---|---|
| **M1** | Cesium terrain + geo-anchored marker | Level shows Cesium World Terrain + imagery around Elmadağ; `AGeoAnchoredMarker` cube appears at the given lat/lon/height on Play |
| **M2** | Line-of-sight service | `IVisibilityQuery` + terrain trace implementation; debug draw of rays; Automation tests with an analytic heightfield |
| **M3** | Monte Carlo visibility heatmap | Per-cell probability with sensor noise + terrain sampling; overlay on terrain; seedable, converges with sample count |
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
