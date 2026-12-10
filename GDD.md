# GeoSight — Design Document

> Decision support on real terrain: **where to place observation posts** and **which route is least visible**, answered with Monte Carlo line-of-sight sampling over Cesium-streamed terrain of Ankara.

| | |
|---|---|
| Engine | Unreal Engine 5.3, C++ (upgrade to 5.5 planned) |
| Terrain | Cesium for Unreal v2.17.0 (Cesium World Terrain + satellite imagery) |
| Area | Elmadağ massif, south-east of Ankara, Türkiye |
| Author | Ender Erol ([@endererolwork](https://github.com/endererolwork)) |
| Status | M7 done — profiling, full test suite (54/54), live Cesium timings, Play-mode polish |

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
- **Threading.** `FMonteCarloVisibilityEstimator` uses `ParallelFor` over cells. The core is thread-safe (const strategies, per-cell RNG, per-cell output slot), so tests run it in parallel and check it matches the serial result bit for bit. In the editor, `AVisibilityHeatmap` keeps `bParallelTraces = false` by default: the Unreal adapters call `UWorld::LineTraceSingleByChannel`, and while scene queries are safe from worker threads once physics is idle, Cesium can add or remove tile colliders on the game thread at the same time. Parallel traces are an opt-in (advanced) setting. M7 profiling kept the game-thread default (see 2.7); an async task over a snapshot of the tiles would be the next step if the areas grow.

### 2.3 Heatmap overlay (M3, done)
- `AVisibilityHeatmap` builds a `UProceduralMeshComponent` draped a few metres above the terrain (heights from `FWorldHeightField`, a downward trace on the Cesium tiles). Each cell is split into pieces of at most 12.5 m so it follows the ground, and cells without terrain are left out instead of being drawn as vertical walls. Vertex colours come from the Viridis palette (perceptually uniform, colour-blind safe) and a translucent vertex-colour material.
- **Compute Heatmap** / **Clear Heatmap** buttons in the Details panel (`CallInEditor`); read-only results show compute time, mean probability, worst standard error and terrain misses (cells whose tiles had not loaded).
- A per-scenario view switch came with M6 (`AScenarioComparer`); M7 added a colour legend to the Play panel that follows the shown overlay (probability or B − A).

### 2.4 Observer placement optimiser (M4, done)
- **Candidates**: `ICandidateSiteGenerator`. `FHilltopSiteGenerator` samples the terrain at every cell centre and ranks local maxima first, then the remaining cells, highest first, keeping a minimum separation so sites spread over the area.
- **Coverage matrix**: `FCoverageMatrixBuilder` runs the M3 Monte Carlo estimator once per candidate to fill `P[site][cell]`. This is the expensive step (sites × cells × samples sight lines); everything after it only reads the matrix.
- **Objective**: `FCoverageObjective`, weighted coverage `F(S) = Σ w_c · (1 − Π_{s∈S} (1 − P_s,c))`, the expected weight of cells seen by at least one observer. Monotone and submodular.
- **Strategies** behind `IObserverPlacementStrategy`:
  - `FGreedyPlacementStrategy`: greedy max coverage, within (1 − 1/e) of the optimum. The lazy mode (CELF) keeps stale gains in a max-heap; by submodularity they are upper bounds, so it picks exactly the same sites with fewer gain evaluations. Ties go to the lower site index.
  - `FAnnealingPlacementStrategy`: a decorator that refines another strategy's answer by simulated annealing (swap one chosen site for an unchosen one, geometric cooling, seeded). It returns the best set seen, so it is never worse than its input.
  - `FExhaustivePlacementStrategy`: exact, C(n, k) evaluations; the reference the heuristics are tested against.
- **Editor**: `AObserverPlacementPlanner` with **Optimise Observers** / **Clear Plan** buttons. It puts orange towers on the chosen sites and small markers on the other candidates, and drapes the combined coverage with the Viridis colour map. Read-only results show coverage %, the greedy coverage before annealing, and the time of the matrix and of the optimisation.
- AOI weights are supported by the objective (not yet exposed in the editor).

### 2.5 Least-visible route (M5, done)
- **Exposure field**: `FExposureField` gives the probability that at least one observer sees each cell. It reuses the M4 coverage matrix and objective with every observer chosen.
- **Cost model**: `IRouteCostModel`. `FExposureRouteCostModel` uses `cost = d · (1 + α · E + β · |slope|)`, where *d* is horizontal step length, *E* is the mean exposure of the two cells, and steps steeper than a maximum slope are impassable. With α = β = 0 the cost is plain distance.
- **Search**: `FGridRouteGraph` exposes the grid as an `ISearchGraph` with 8 neighbours. Its heuristic is octile distance × the cost model's minimum cost per metre, which is admissible and consistent. `FAStarPathfinder` (an `IPathfinder`) uses a binary heap with lazy deletion and deterministic tie-breaks; with a zero heuristic it is Dijkstra, which the tests use as the optimality reference.
- **Evaluation**: `FRouteEvaluator` reports length, *exposed metres* (∫ exposure ds, the expected distance walked in sight), max and mean exposure, plus a per-point profile. `FLeastVisibleRoutePlanner` maps start and goal to cells, runs the search and evaluates the result.
- **Editor**: `ARoutePlanner` takes start and goal as longitude/latitude (through `ACesiumGeoreference`) and a list of observer actors. **Plan Route** draws the least-visible route as a white ribbon and the shortest path as a red one, both 26 m wide and draped on the ground (`FRouteRibbonBuilder`), with the exposure field underneath. Read-only results compare exposed metres and length of both routes.

### 2.6 UI / what-if tools (M6, done)
- **Incremental re-run**: `FVisibilityRowCache` keeps one visibility row per observer position. Moving one of five observers re-estimates one row; an unchanged scenario costs nothing. A sensor change (detection range, noise, samples) or moving the area invalidates the cache.
- **Scenarios**: `FScenarioEvaluator` turns a set of observers (and optionally a route request) into coverage, per-cell seen probability and a least-visible route. `Compare` gives B − A deltas and a per-cell difference, drawn with a diverging blue–white–red map (`FDivergingColorMap`).
- **Editor**: `AScenarioComparer` holds scenarios A and B (observer actors, sensor model, route exposure weight). **Compare Scenarios** computes both; **Show A / Show B / Show Difference** switch the overlay; routes are drawn in cyan (A) and magenta (B). With *Live Update* on, it re-compares by itself while observers are dragged in the viewport. Sensor range, noise, sample count and α are sliders in the Details panel.
- **Play mode** (`AGeoSightGameMode`, `AGeoSightPlayerController`, Slate panel `SWhatIfPanel`, all C++):
  - left click places an `AObserverPost` in scenario B and right click removes one; Tab switches between look mode (WASD + mouse) and edit mode (cursor); C compares; R resets B; 1 / 2 / 3 switch the view; H or F1 shows the guide. The full key and colour tables are in the README and in the game.
  - the comparison runs by itself once the terrain has settled (`FTerrainReadiness`: two probes in a row agree within 0.5 m, none missing) and after every edit.
  - the panel shows posts, coverage, route length and metres in sight for A and B, and has sliders for B's detection range and exposure weight (applied when released).
- **Towers**: observers are drawn as lattice towers (`FTowerMeshBuilder`, `UObservationTowerComponent`), cyan for A, magenta for B, orange for the optimiser's sites. Eyes are 10 m above the ground; the mesh is drawn 6× larger so it is visible from a distance. `UTerrainSnapComponent` puts them on the ground as it streams in.
- **Placement difference**: a manual click uses exactly the clicked point, also in a valley. Only the optimiser looks for hilltops.
- **Streaming**: Cesium unloads tiles that no camera sees, which left holes in the area as soon as the player looked away. `UAreaStreamingComponent` registers a second, fixed Cesium camera over the area so its terrain stays loaded in Play.
- `GeoSightEditor` was not needed: the editor tooling is `CallInEditor` buttons and Details-panel sliders.

### 2.7 Quality (M7, done)
- **Tests**: 54 Automation specs (51 tests + 3 benchmarks) at M7, all passing headlessly in about 4 s; 63 (60 + 3) after M8.
- **Profiling**: `TRACE_CPUPROFILER_EVENT_SCOPE` markers in the core; a CPU trace of the benchmark run is exported with Unreal Insights' `TimingInsights.ExportTimerStatistics` (Docs/profiling).
- **Live measurements**: `Tools/Editor/capture_showcase.py` drives every tool on streamed Cesium terrain, records the timings and takes the README screenshots.
- **Bugs found by the live run and fixed**: (1) the level had no georeference tagged as Cesium's default, so the first lookup spawned a second georeference at Cesium's default origin (Denver) and the marker was anchored 9,000 km away; the level script now tags it, and `FGeoreferenceConverter::FindLevelGeoreference` never spawns one. (2) `CesiumSunSky` kept its default time zone (UTC−5), which put Ankara at night; the level sets UTC+3, 11:00 solar time.
- **Threading decision**: live traces stay on the game thread. On live terrain one sight line costs about 6 µs, so the heatmap takes ~0.2 s and the placement matrix ~1.5 s; this is fast enough for button-driven tools and the what-if cache makes repeated comparisons cheap (8 ms).

### 2.8 Earth curvature and refraction (M8, done)
- Model: effective Earth radius R / (1 − k), k = 0.13; apparent drop d² (1 − k) / 2R (6.8 m at 10 km, 0.27 m at 2 km). `FEarthCurvatureModel` holds k and whether the terrain is already curved.
- `FEarthCurvatureLineOfSightQuery` decorates any `ILineOfSightQuery`: the sight line sags by a(1 − a)·drop(D) and is traced as 250 m chords through the wrapped query. Lines shorter than one chord are passed through unchanged; endpoints never move.
- **No double counting.** Analytic terrain is flat, so tests use curvature + refraction. Cesium terrain in Unreal is a curved globe below a flat tangent-plane frame (measured: −7.85 m at 10 km east, the d² / 2R drop), so a straight world trace already contains curvature. `FWorldVisibilityModel` wraps the world trace with *refraction only*, and only when `FVisibilityModelSettings::bAtmosphericRefraction` is on (off by default).
- Effect in the 2 × 2 km demo area: under 10 cm. Relevant for long lines (5–10 km).
- Known simplification: heights are lifted along the frame's +Z, not the local vertical (0.09° apart at 10 km).

### 2.9 GeoJSON export (M8, done)
- `FGeoJsonFeatureCollection` (core, no engine types) writes RFC 7946 text: Point, LineString, Polygon (closed, counter-clockwise), WGS84 in longitude, latitude order, 7 decimals (~1 cm), `null` for non-finite numbers.
- `AObserverPlacementPlanner`, `ARoutePlanner` and `AScenarioComparer` have an **Export GeoJSON** button. They keep the last run's grid and results, convert world metres to longitude/latitude with `FGeoreferenceConverter::ToLongitudeLatitude` and save through `FGeoJsonFile` to `Saved/Exports/<actor>.geojson`.
- Contents: observers (Point, own coverage + combined coverage), routes (LineString, length, exposed metres), optional cells (Polygon, probability).
- Checked in geojson.io; QGIS opens it with the standard GeoJSON driver.

### 2.10 Patrol (M9, done)
- `FPolylinePath` (arc-length lookup), `FPointExposureEvaluator` (per-tower line of sight and Pd, combined 1 − Π(1 − Pd)), `FDetectionMeter` (fills at P / 4 s, drains 0.15 / s, latches), `FPatrolSimulation` (fixed 0.05 s steps, vehicle snapped to `IHeightField`, exposed metres by the trapezoid rule, seen/unseen trail runs). All plain C++ in GeoSightCore.
- `APatrolVehicle` is the thin adapter: it builds the simulation from B's route, towers, sensor and weather over the world line of sight, then only draws (vehicle, sight-line beams, trail, detection pole). `FPatrolMeshBuilder` makes the meshes.
- Play: P drive, F chase camera, [ / ] playback speed; the Slate panel shows the meter and a DETECTED / UNSEEN banner. `Tools/Editor/capture_patrol.py` drives it in Simulate.
- Measured: 3,221 m route, 2 towers, detected after 4.2 s at 50 m; 719 m driven in sight.

### 2.11 Weather and night (M9, done)
- `FWeatherDetectionModel` decorates any `IDetectionModel`: Pd(r) = Pd_sensor(r / factor), factor clear 1.0, haze 0.6, night 0.4 (no thermal sight), fog 0.3. The curve keeps its shape; a perfect sensor stays perfect.
- `FVisibilityModelSettings::Weather` (`EWeatherCondition`, editor) feeds `FWorldVisibilityModel`, so heatmap, optimiser, route planner, comparer and patrol all use it without change (open/closed). Play: V cycles B's weather and compares again.
- Measured on Elmadağ, same towers: coverage 52.6 % clear, 35.5 % haze, 17.4 % night, 9.6 % fog (`Tools/Editor/measure_weather.py`).

## 3. Architecture

### 3.1 Principles
- **C++ first, no gameplay logic in Blueprints.** Classes are written in C++ following OOP and SOLID; the editor is used only to place actors and edit data in the Details panel. The M6 UI is Slate in C++; the only Blueprint-facing flag is `BlueprintType` on `FWhatIfScenario`, so editor Python scripts can set it.
- **Small value types** for domain data (e.g. `GeoSight::Geo::FGeodeticPosition`): immutable, validated on creation, independent of `UObject`.
- **Core logic is plain C++** (no `UObject`), so it is fast, deterministic and unit-testable without a world.
- **Unreal-facing code is thin adapters**: actors and components translate between the engine/Cesium and the core.
- **Interfaces for the things that vary**: how we test LOS, how we sample, how we score — swap implementations without touching callers (Open/Closed, Dependency Inversion).

### 3.2 Modules

| Module | Type | Contents |
|---|---|---|
| `GeoSightCore` | Runtime, no UObjects | geodetic types, height fields, line-of-sight service, area grid, sampling, detection models, Monte Carlo estimator, colour map + heatmap mesh, candidate sites, coverage objective, placement strategies; least-visible route (exposure field, cost model, A*, route evaluation) |
| `GeoSight` | Runtime | actors/components, Cesium adapters, heatmap rendering |
| `GeoSightTests` | Editor | Automation specs for the core (`GeoSight.Core.*`) |
| `GeoSightEditor` *(not needed)* | Editor | editor tooling lives in `CallInEditor` buttons instead |

`GeoSightEditor` is added only when there is editor tooling to put in it.

### 3.3 Key types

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
FVisibilityRowCache, FScenarioEvaluator, FDivergingColorMap // M6: incremental what-if, A/B comparison

ICandidateSiteGenerator, FHilltopSiteGenerator     // M4: candidate observer sites on high ground
FCoverageMatrix, FCoverageMatrixBuilder            // M4: P[site][cell] from the Monte Carlo estimator
FCoverageObjective                                 // M4: weighted probabilistic coverage, marginal gains
IObserverPlacementStrategy                         // M4: Place(Objective, Count) -> FPlacementResult
FGreedyPlacementStrategy, FAnnealingPlacementStrategy, FExhaustivePlacementStrategy  // M4

FExposureField                                     // M5: P(seen by any observer) per cell
IRouteCostModel, FExposureRouteCostModel           // M5: distance x (1 + a*exposure + b*slope), max slope
ISearchGraph, IPathfinder, FAStarPathfinder        // M5: generic A*, deterministic, Dijkstra with h = 0
FGridRouteGraph                                    // M5: 8-neighbour grid graph, octile heuristic
FRouteEvaluator, FLeastVisibleRoutePlanner         // M5: length, exposed metres, profile
FRouteRibbonBuilder, FConstantColorMap             // M5: route ribbon mesh
FTowerMeshBuilder, OverlayPalette                  // M7: tower mesh, the shared overlay colours
FTerrainReadiness, FMemoizedHeightField            // M7: has streaming settled?, cached heights
FEarthCurvatureModel, FEarthCurvatureLineOfSightQuery  // M8: effective Earth radius, decorator over ILineOfSightQuery
FGeoJsonFeatureCollection, FGeoJsonProperties      // M8: GeoJSON text (lon, lat order)
FPolylinePath, FPointExposureEvaluator, FDetectionMeter, FPatrolSimulation  // M9: patrol along a route
FPatrolMeshBuilder                                 // M9: vehicle, sight-line beam, detection pole
FWeatherDetectionModel, EWeather                   // M9: weather decorator over IDetectionModel

// GeoSight (Unreal) - built
AGeoAnchoredMarker         // M1: actor pinned by lat/lon/height via UCesiumGlobeAnchorComponent
FWorldLineOfSightQuery     // M2: ILineOfSightQuery backed by UWorld line traces on Cesium tiles
ULineOfSightDebugComponent // M2: green/red sight lines
FWorldHeightField          // M3: IHeightField backed by a downward trace on the Cesium tiles
AVisibilityHeatmap         // M3: Compute Heatmap button, procedural mesh overlay
FVisibilityModelSettings   // M4: shared editor parameters of the Monte Carlo model (USTRUCT)
FWorldVisibilityModel      // M4: composition root: world adapters + core strategies -> estimator
FHeatmapRenderer           // M4: core FHeatmapMesh -> UProceduralMeshComponent
AObserverPlacementPlanner  // M4: Optimise Observers button, site markers, coverage overlay

ARoutePlanner              // M5: Plan Route button, lon/lat start/goal, route + shortest-path ribbons
FGeoreferenceConverter     // M6: lon/lat <-> world metres through ACesiumGeoreference (inverse added in M8)
AScenarioComparer          // M6: A/B what-if, difference map, live update on observer moves
AObserverPost              // M6: what-if post placed in Play
AGeoSightGameMode, AGeoSightPlayerController, SWhatIfPanel  // M6: Play-mode tool + Slate panel
AGeoSightPawn              // M7: fly camera, 36 m/s, Shift x5
UObservationTowerComponent, UTerrainSnapComponent, UAreaStreamingComponent  // M7: towers on the ground, area kept loaded
FGeoJsonFile               // M8: writes Saved/Exports/<actor>.geojson
APatrolVehicle             // M9: patrol actor, chase camera
EWeatherCondition          // M9: editor mirror of EWeather in FVisibilityModelSettings
```

Tests inject `FHeightFieldLineOfSightQuery` over an analytic `FGaussianHillHeightField` so every algorithm is verified without streaming terrain.

### 3.4 Coordinates
- All user-facing positions are **WGS84 latitude/longitude + ellipsoidal height**.
- `ACesiumGeoreference` defines the Unreal origin near Elmadağ to keep float precision high.
- Conversion goes through Cesium (`UCesiumGlobeAnchorComponent`, `ACesiumGeoreference::TransformLongitudeLatitudeHeightPositionToUnreal`).

## 4. Milestones

| # | Goal | Done when |
|---|---|---|
| **M1** | Cesium terrain + geo-anchored marker | Level shows Cesium World Terrain + imagery around Elmadağ; `AGeoAnchoredMarker` (a cube then, a tower on the ground since M7) appears at the given lat/lon on Play |
| **M2** ✓ | Line-of-sight service | `ILineOfSightQuery` + terrain trace implementation; debug draw of rays; Automation tests with an analytic heightfield |
| **M3** ✓ | Monte Carlo visibility heatmap | Per-cell probability with sensor noise + terrain sampling; overlay on terrain; seedable, converges with sample count |
| **M4** ✓ | Observer placement optimiser | Greedy (lazy) optimiser picks *N* posts; coverage % shown; tested against brute force on small cases |
| **M5** ✓ | Least-visible route | A* on visibility-cost grid; route drawn on terrain with exposure profile |
| **M6** ✓ | UI / what-if tools | Interactive placement, parameter sliders, scenario comparison |
| **M7** ✓ | Profiling, tests, polish | Unreal Insights captures, performance table, full Automation suite, README screenshots |
| **M8** ✓ | Curvature + GIS export | k = 0.13 curvature/refraction decorator without double counting on Cesium terrain; GeoJSON export of observers, routes and cells |
| **M9** ✓ | Patrol + weather | A vehicle drives the least-visible route with a frame-rate-independent detection meter; clear / haze / night / fog shrink detection ranges through a decorator |

## 5. Non-goals
- No real classified data, no weapon effects, no multiplayer.
- No claim of operational accuracy: terrain is a public global DEM; the model is a teaching/portfolio tool.

## 6. Risks
| Risk | Mitigation |
|---|---|
| Tile streaming makes traces depend on loaded LOD | A fixed Cesium camera keeps the area loaded in Play, and the comparison waits until the terrain has settled; terrain misses are reported |
| Monte Carlo cost (cells × observers × samples) | `ParallelFor` in the core, one cached visibility row per observer, lazy greedy evaluation |
| Cesium ion token leaking in a public repo | Token asset git-ignored + pre-commit hook (see WORKFLOW.md) |
