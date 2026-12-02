# GeoSight

**Where should the observation posts go, and which route stays out of sight?**
GeoSight answers both on real terrain around Ankara, using Monte Carlo line-of-sight sampling in Unreal Engine 5 (C++) with Cesium for Unreal.

![GeoSight demo](Docs/media/demo.gif)
*(GIF placeholder: added at milestone M7)*

## What it does
- Streams real terrain and imagery of the **Elmadağ** area (Ankara) through Cesium for Unreal.
- Estimates the **probability of being seen** for every cell of an area, with sensor noise and terrain sampling instead of a single ray.
- **Optimises observer placement** (greedy, lazy evaluation on a submodular coverage objective).
- Finds the **least-visible route** with A* on a visibility-cost grid.
- **What-if comparison** of two scenarios (coverage %, route exposure, difference map). In Play you click on the terrain to add posts and tune the sensor with sliders. Only the observers that changed are re-estimated.

Design: [GDD.md](GDD.md) · Workflow (Turkish): [WORKFLOW.md](WORKFLOW.md)

## Status
| Milestone | State |
|---|---|
| M1 Cesium terrain + geo-anchored marker | done |
| M2 Line-of-sight service | done (12/12 Automation tests passing) |
| M3 Monte Carlo visibility heatmap | done (11 new Automation tests passing, 23 in total) |
| M4 Observer placement optimiser | done (8 new Automation tests + 2 benchmarks passing, 33 in total) |
| M5 Least-visible route (A*) | done (8 new Automation tests + 1 benchmark passing, 42 in total) |
| M6 UI / what-if tools | done (5 new Automation tests passing, 47 in total) |
| M7 Profiling, tests, polish | planned |

## Performance
**Analytic-terrain benchmark** (headless, no Cesium, no physics): `GeoSight.Perf.AnalyticTerrain` ray-marches a three-hill `FGaussianHillHeightField` at 1 m steps and reports the best of several runs. Intel Core i7-13700HX, 32 GB, UE 5.3.2 Development editor, 22 worker threads.

| Scenario | Size | Serial | Parallel (`ParallelFor`) | Notes |
|---|---|---|---|---|
| Heatmap, 1 observer | 48×48 cells × 16 samples = 36,864 sight lines | 155.9 ms | 13.2 ms (×11.8) | parallel result is bit-identical; mesh build 0.10 ms |
| Placement coverage matrix | 30 candidates × 32×32 cells × 8 samples = 245,760 sight lines | – | 79.4 ms | dominated by the line-of-sight tests |
| Greedy placement, K = 5 of 30 | – | 0.105 ms lazy (79 gains) / 0.166 ms plain (140 gains) | – | same sites; coverage 86.7 % |
| Heatmap / placement on live Cesium terrain | – | TBD (editor) | – | shown as `LastComputeMilliseconds` / `LastCoverageMatrixMilliseconds` in the Details panel |
| A* route, 512×512 grid, corner to corner | 262,144 cells, 8-neighbour, exposure + slope cost | 47.9 ms | – | 232,678 nodes expanded, path of 682 cells |

Run it with `Automation RunTests GeoSight.Perf` (see WORKFLOW.md). Full Unreal Insights captures come in M7.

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

## Cesium ion token safety
This repository is public, so **no Cesium ion access token is ever committed**.
- Cesium for Unreal 2.x stores the project token in `Content/CesiumSettings/CesiumIonServers/`. That folder is **git-ignored**; Cesium recreates it when you sign in.
- `Config/DefaultGame.ini` must not contain a token value.
- `Tools/hooks/pre-commit` rejects any staged file containing a JWT-shaped token or a `DefaultIonAccessToken` setting with a value, and blocks the server-asset folder.
- If a token ever leaks, revoke it at https://ion.cesium.com/tokens and create a new one.

## License
MIT. Terrain and imagery are © their providers via Cesium ion and are not part of this repository.
