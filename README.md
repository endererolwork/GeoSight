# GeoSight

**Where should the observation posts go, and which route stays out of sight?**

GeoSight is a decision-support tool for defence planning on real terrain. It streams the Elmadağ massif near Ankara, estimates how likely every patch of ground is to be seen, places observation towers where they cover the most, and finds the route that is seen the least. It is written in **C++ for Unreal Engine 5.3** with **Cesium for Unreal**, using **Monte Carlo** line-of-sight sampling, submodular optimisation and **A\***.

![What-if comparison in Play mode: one added tower raises coverage from 52.6 % to 69.0 %](Docs/media/06_play_change_map.jpg)
*Play mode: adding one tower (magenta) raises coverage from 52.6 % to 69.0 %. Red ground is seen more than before, and the least-visible route bends away from the new tower.*

`Unreal Engine 5.3` · `C++` · `Cesium for Unreal` · `Monte Carlo` · `A*` · `Slate UI` · `Automation tests` · `Unreal Insights`

## Highlights
- **Visibility as a probability.** Every cell gets many sight lines with sensor noise and range-dependent detection, not a single yes/no ray.
- **Observer placement.** Lazy greedy on a submodular coverage objective, refined by simulated annealing. Three towers cover 91.7 % of the test area.
- **Least-visible route.** A\* on exposure and slope: 106 m in sight, against 2,148 m on the shortest path.
- **Live what-if.** Click to add or remove towers. Only the towers that changed are re-estimated, so one new tower takes about 0.1 s.
- **Tested core.** The algorithms are plain C++ with no engine objects, covered by 51 tests and 3 benchmarks.

| Probability of being seen from one tower | Three towers placed by the optimiser |
|---|---|
| ![Visibility heatmap](Docs/media/01_visibility_heatmap.jpg) | ![Observer placement](Docs/media/02_observer_placement.jpg) |
| **Least-visible route** (white) and shortest path (red) | **Observation tower** on the streamed terrain |
| ![Least-visible route](Docs/media/03_least_visible_route.jpg) | ![Observation tower](Docs/media/07_tower.jpg) |

## How it works
1. **Sample.** The area is a grid. Each cell gets stratified random target points, and each sight line gets observer position and eye-height noise.
2. **Estimate.** A cell's value is the mean of *line of sight × detection probability*, with its standard error. Every cell has its own seed, so results are reproducible and identical in serial and parallel.
3. **Optimise.** One visibility row per candidate hilltop feeds the coverage objective. Greedy is within (1 − 1/e) of the best possible answer, and lazy evaluation picks the same sites with fewer evaluations.
4. **Route.** The same rows give the exposure of every cell. A\* minimises distance weighted by exposure and slope, with an admissible heuristic.
5. **Compare.** Scenarios A and B share a row cache, so a comparison only pays for what changed.

### Architecture
Dependencies point one way: Unreal actors are thin adapters around `GeoSightCore`, which knows nothing about worlds, physics or Cesium.

```mermaid
flowchart LR
  subgraph GeoSight["GeoSight module (Unreal adapters)"]
    A1[AVisibilityHeatmap]
    A2[AObserverPlacementPlanner]
    A3[ARoutePlanner]
    A4[AScenarioComparer]
    UI[AGeoSightPlayerController · AGeoSightPawn · SWhatIfPanel]
    TS[UAreaStreamingComponent · UTerrainSnapComponent<br/>UObservationTowerComponent]
    W[FWorldVisibilityModel<br/>FWorldHeightField · FWorldLineOfSightQuery]
    G[FGeoreferenceConverter]
  end
  subgraph Core["GeoSightCore (plain C++, no UObjects)"]
    T[IHeightField · ILineOfSightQuery]
    V[FMonteCarloVisibilityEstimator<br/>ICellSampler · IDetectionModel]
    P[FCoverageObjective<br/>IObserverPlacementStrategy: greedy, annealing, exhaustive]
    R[IPathfinder: FAStarPathfinder<br/>IRouteCostModel · FGridRouteGraph]
    S[FVisibilityRowCache · FScenarioEvaluator]
    Z[FHeatmapMeshBuilder · FRouteRibbonBuilder<br/>FTowerMeshBuilder · IColorMap]
  end
  Cesium[(Cesium tiles<br/>+ colliders)]
  A1 & A2 & A3 & A4 --> W
  UI --> A4
  A4 --> TS
  TS --> Cesium
  TS --> Z
  A3 & A4 --> G
  W -->|implements| T
  W --> Cesium
  A1 & A2 & A3 & A4 --> Z
  V --> T
  P --> V
  R --> V
  S --> V
  S --> R
```

How SOLID shows up in the code:
- **Single responsibility:** sampling, detection, estimation, optimisation, routing and mesh building are separate classes.
- **Open/closed:** greedy, annealing and exhaustive placement sit behind `IObserverPlacementStrategy`; annealing is a decorator over any other strategy.
- **Liskov and interface segregation:** small interfaces such as `IHeightField` and `ILineOfSightQuery` have both a Cesium and an analytic version.
- **Dependency inversion:** the core receives its terrain and sight-line queries, so tests run it on analytic hills without loading a world.
- There is no Blueprint logic. The UI is Slate in C++.

More detail: [design document](GDD.md) · [workflow notes (Turkish)](WORKFLOW.md)

## Controls
Press **Play**. Once the terrain has loaded, the tool compares by itself. Scenario **A** is today's set of towers. Scenario **B** is your proposal and starts as a copy of A. The same guide is in the game (H or F1).

![Start view in Play mode with the in-game guide](Docs/media/05_play_start.jpg)

| Key | What it does |
|---|---|
| Left click | Put a tower for B exactly where you click (edit mode) |
| Right click | Take the nearest tower within 100 m out of B (edit mode) |
| Tab | Switch between edit mode (cursor) and look mode (mouse turns the camera) |
| W A S D / arrows | Fly at 36 m/s; hold **Shift** for 5× |
| E / Q (or Space / Ctrl) | Up / down |
| 1 / 2 / 3 | Map of A / map of B / change from A to B |
| C | Compare again (also runs at the start and after every edit) |
| R | Reset B to the towers of A |
| H or F1 | Hide or show the guide |

| Colour | Meaning |
|---|---|
| Yellow → teal → dark purple | A or B map: almost surely seen → seen about half the time → hidden (behind a ridge or too far away) |
| Red / blue / no tint | Change map: B sees this ground more / less / the same |
| Cyan | Tower of A, and the least-visible route for A (wide line) |
| Magenta | Tower added to B, and the least-visible route for B (narrow line, on top) |
| Orange | Towers chosen by **Optimise Observers** (editor tool) |
| White line / red line | Editor tool **Plan Route**: least-visible route / shortest path. The thin white frame in Play is the border of the analysed 2 × 2 km area |

| Term | Meaning |
|---|---|
| Coverage | Average chance of being seen over the whole area; higher is better for the towers |
| Route in sight | Expected metres of the route that the towers see |
| Detection range | Distance at which a target in plain view is spotted half the time |
| Route avoids being seen | 0 = shortest way; higher = longer detours to stay hidden |

A tower's eyes are 10 m above the ground. Towers are drawn 6× larger than life so they can be found from a kilometre away; the calculation uses the real height. A click uses exactly the point you clicked, so a tower in a valley sees little; **Optimise Observers** picks hilltops by itself.

## Performance
Intel Core i7-13700HX, 32 GB RAM, UE 5.3.2 Development editor.

**Live Cesium terrain** (editor with a window; the terrain streamed in 8 s). Traces are physics line traces against the tile colliders on the game thread, because Cesium adds and removes colliders while streaming. No trace missed the terrain.

| Tool | Size | Time | Result |
|---|---|---|---|
| Heatmap (Compute Heatmap) | 48×48 cells of 25 m × 16 samples = 36,864 sight lines | 213 ms | mean seen probability 57.9 % |
| Placement coverage matrix (Optimise Observers) | 30 hilltop candidates × 32×32 cells × 8 samples = 245,760 sight lines | 1,464 ms | |
| Greedy + annealing, K = 3 | 30 candidates | 11.7 ms | 91.7 % weighted coverage |
| Route exposure field (Plan Route) | 101×73 cells of 30 m | 370 ms | |
| A* least-visible route | 7,373 cells | 0.78 ms (3,623 nodes expanded) | **106 m in sight over 3,279 m**, against 2,148 m in sight on the 2,804 m shortest path |
| What-if compare, first run | A: one tower; B: the same + one site from the three-tower plan above | 298 ms (3 rows estimated) | coverage 52.6 % → 60.9 % |
| What-if compare, nothing changed | | 8.1 ms (0 rows) | everything from `FVisibilityRowCache` |

One live sight line costs about 6 µs, against about 4 µs in the serial analytic benchmark. The placement matrix is the expensive step (a quarter of a million sight lines).

**Analytic-terrain benchmark** (headless, no Cesium, no physics): `GeoSight.Perf.AnalyticTerrain` ray-marches a three-hill `FGaussianHillHeightField` at 1 m steps and reports the best of several runs. 22 worker threads.

| Scenario | Size | Serial | Parallel (`ParallelFor`) | Notes |
|---|---|---|---|---|
| Heatmap, 1 observer | 48×48 cells × 16 samples = 36,864 sight lines | 155.9 ms | 13.2 ms (×11.8) | parallel result is bit-identical; mesh build 0.10 ms |
| Placement coverage matrix | 30 candidates × 32×32 cells × 8 samples = 245,760 sight lines | – | 79.4 ms | dominated by the line-of-sight tests |
| Greedy placement, K = 5 of 30 | – | 0.105 ms lazy (79 gains) / 0.166 ms plain (140 gains) | – | same sites; coverage 86.7 % |
| A* route, 512×512 grid, corner to corner | 262,144 cells, 8-neighbour, exposure + slope cost | 47.9 ms | – | 232,678 nodes expanded, path of 682 cells |

<details>
<summary>Profiling with Unreal Insights</summary>

The core algorithms carry `TRACE_CPUPROFILER_EVENT_SCOPE` markers (`GeoSight_MonteCarloVisibility`, `GeoSight_CoverageMatrix`, `GeoSight_GreedyPlacement`, `GeoSight_AnnealingPlacement`, `GeoSight_AStar`, `GeoSight_ScenarioEvaluate`). Capture and export headlessly:
```powershell
UnrealEditor-Cmd.exe GeoSight.uproject -ExecCmds="Automation RunTests GeoSight.Perf; Quit" -trace=cpu -tracefile=Saved/Profiling/perf.utrace -unattended -nullrhi
UnrealInsights.exe -OpenTraceFile=Saved/Profiling/perf.utrace -NoUI -AutoQuit -ExecOnAnalysisCompleteCmd="TimingInsights.ExportTimerStatistics C:/full/path/timers.csv -threads=*"
```
The export of the benchmark run is in [Docs/profiling/perf_benchmarks_timers.csv](Docs/profiling/perf_benchmarks_timers.csv): A* 48.1 ms average over 3 runs, coverage matrix 81.2 ms, greedy 0.10–0.16 ms per call, which matches the numbers in the table above.

</details>

## Tests
54 Automation specs (51 tests and 3 benchmarks), all passing. They run headlessly in about 4 s:
```powershell
UnrealEditor-Cmd.exe GeoSight.uproject -ExecCmds="Automation RunTests GeoSight; Quit" -unattended -nullrhi -nosplash -nopause
```
| Filter | Tests | Covers |
|---|---|---|
| `GeoSight.Core.Geo` | 4 | geodetic clamping, Cesium axis order |
| `GeoSight.Core.Visibility.LineOfSight` | 8 | ray marching against analytic hills, eye/target heights |
| `GeoSight.Core.Visibility.MonteCarlo` | 8 | sampler, logistic detection, convergence, determinism (serial = parallel) |
| `GeoSight.Core.Visualization` | 11 | heatmap mesh and unknown cells, colour maps, draped route ribbons, tower mesh, area border, terrain readiness |
| `GeoSight.Core.Placement` | 8 | coverage objective, greedy within (1 − 1/e) of exhaustive, lazy = plain, annealing bounds, hilltop picked |
| `GeoSight.Core.Routing` | 7 | cost model, A* = Dijkstra cost, unreachable goals, route leaves the observer's side of a hill, determinism |
| `GeoSight.Core.Scenario` | 5 | row cache re-estimates only moved observers, A/B deltas, diverging colour map |
| `GeoSight.Perf.AnalyticTerrain` | 3 | the benchmarks above |

The live timings and the four editor screenshots come from a script instead, because that run needs a rendering editor with network access: `UnrealEditor.exe GeoSight.uproject -ExecutePythonScript="<repo>/Tools/Editor/capture_showcase.py"` opens a window, waits for the terrain, presses every tool's button, writes `Saved/Showcase/results.json` and four screenshots, and quits (about a minute).

## Build

Requirements
- Windows 10/11, Visual Studio 2022 with **Game development with C++**
- Unreal Engine **5.3** (an upgrade to 5.5 is planned)
- **Cesium for Unreal v2.17.0** for UE 5.3, the last release for 5.3. Fab no longer installs it into 5.3, so `Tools/Setup-Cesium.ps1` downloads the prebuilt package from the [official GitHub release](https://github.com/CesiumGS/cesium-unreal/releases/tag/v2.17.0) into `Plugins/CesiumForUnreal/` (git-ignored).
- Git + Git LFS
- A free [Cesium ion](https://ion.cesium.com) account

Steps
```powershell
git clone https://github.com/endererolwork/GeoSight.git
cd GeoSight
git lfs pull
git config core.hooksPath Tools/hooks   # token-safety pre-commit hook
powershell -ExecutionPolicy Bypass -File Tools/Setup-Cesium.ps1   # ~1 GB download
```
1. Right-click `GeoSight.uproject` → *Generate Visual Studio project files*.
2. Open `GeoSight.sln`, configuration **Development Editor | Win64**, build.
3. Open the project, open the **Cesium** panel, *Connect to Cesium ion* and sign in.
4. Open the main level and press **Play**.

<details>
<summary>Cesium ion token safety</summary>

This repository is public, so **no Cesium ion access token is ever committed**.
- Cesium for Unreal 2.x stores the project token in `Content/CesiumSettings/CesiumIonServers/`. That folder is **git-ignored**; Cesium recreates it when you sign in.
- `Config/DefaultGame.ini` must not contain a token value.
- `Tools/hooks/pre-commit` rejects any staged file containing a JWT-shaped token or a `DefaultIonAccessToken` setting with a value, and blocks the server-asset folder.
- If a token ever leaks, revoke it at https://ion.cesium.com/tokens and create a new one.

</details>

## Roadmap
- Upgrade to Unreal Engine 5.5 and the matching Cesium for Unreal release
- Estimate on a snapshot of the terrain in a background task, for larger areas
- Importance weights for parts of the area in the editor (the objective already supports them)

## Limits
This is a portfolio project, not an operational planning tool. The terrain is a public global elevation model without buildings or vegetation, and the sensor model is deliberately simple.

## License
MIT. Terrain and imagery are © their providers via Cesium ion and are not part of this repository.
