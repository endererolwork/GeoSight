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

Design: [GDD.md](GDD.md) · Workflow (Turkish): [WORKFLOW.md](WORKFLOW.md)

## Status
| Milestone | State |
|---|---|
| M1 Cesium terrain + geo-anchored marker | done |
| M2 Line-of-sight service | done (12/12 Automation tests passing) |
| M3 Monte Carlo visibility heatmap | done (11 new Automation tests passing, 23 in total) |
| M4 Observer placement optimiser | planned |
| M5 Least-visible route (A*) | planned |
| M6 UI / what-if tools | planned |
| M7 Profiling, tests, polish | planned |

## Performance
*(Full table at M7 from Unreal Insights captures. Hardware: TBD.)*

The heatmap reports its own wall-clock time (`LastComputeMilliseconds` in the Details panel and the log); traces run on the game thread by default (see GDD §2.2).

| Scenario | Cells | Observers | Samples/cell | Time | Notes |
|---|---|---|---|---|---|
| Heatmap, 1 observer | 48×48 = 2,304 | 1 | 16 | – ms | ≈ 36,900 LOS traces + height traces, game thread |
| Heatmap, 5 observers | – | 5 | – | – ms | |
| Placement, N=5 of 200 candidates | – | – | – | – ms | |
| A* route, 512×512 grid | – | – | – | – ms | |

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
