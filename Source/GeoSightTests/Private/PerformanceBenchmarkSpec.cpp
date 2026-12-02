// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/LogisticDetectionModel.h"
#include "Grid/AreaGrid.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"
#include "Placement/CoverageMatrixBuilder.h"
#include "Placement/CoverageObjective.h"
#include "Placement/GreedyPlacementStrategy.h"
#include "Placement/HilltopSiteGenerator.h"
#include "Routing/AStarPathfinder.h"
#include "Routing/ExposureRouteCostModel.h"
#include "Routing/GridRouteGraph.h"
#include "Sampling/StratifiedCellSampler.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visualization/ColorMap.h"
#include "Visualization/HeatmapMeshBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;

DEFINE_LOG_CATEGORY_STATIC(LogGeoSightBenchmark, Log, All);

namespace
{
	/**
	 * Headless benchmark on analytic terrain (no Cesium, no physics): a
	 * 1.2 km x 1.2 km area with three hills, ray-marched at 1 m steps.
	 * Reports the best of a few runs; numbers go into the README table.
	 */
	struct FBenchmarkScenario
	{
		Terrain::FGaussianHillHeightField HillTerrain{0.0};
		Visibility::FHeightFieldLineOfSightQuery LineOfSight{HillTerrain};
		Sampling::FStratifiedCellSampler Sampler;
		Detection::FLogisticDetectionModel DetectionModel{1500.0, 250.0};
		Visibility::FMonteCarloVisibilityEstimator Estimator{LineOfSight, HillTerrain, Sampler, DetectionModel};

		FBenchmarkScenario()
		{
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D(150.0, 100.0), 90.0, 120.0});
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D(-300.0, -250.0), 60.0, 150.0});
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D(-200.0, 350.0), 70.0, 90.0});
		}
	};

	template <typename FunctionType>
	double BestMilliseconds(int32 Runs, FunctionType&& Function)
	{
		double Best = TNumericLimits<double>::Max();
		for (int32 Run = 0; Run < Runs; ++Run)
		{
			const double Start = FPlatformTime::Seconds();
			Function();
			Best = FMath::Min(Best, (FPlatformTime::Seconds() - Start) * 1000.0);
		}
		return Best;
	}
}

BEGIN_DEFINE_SPEC(FPerformanceBenchmarkSpec, "GeoSight.Perf.AnalyticTerrain",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::PerfFilter)
END_DEFINE_SPEC(FPerformanceBenchmarkSpec)

void FPerformanceBenchmarkSpec::Define()
{
	It("times the heatmap (48 x 48 cells, 16 samples) serial and parallel", [this]()
	{
		const FBenchmarkScenario Scenario;
		const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 25.0, 48, 48);
		const Visualization::FViridisColorMap ColorMap;
		const FVector2D Observer(150.0, 100.0);

		Visibility::FMonteCarloSettings Settings;
		Settings.SamplesPerCell = 16;
		Settings.Noise = Visibility::FSensorNoise{5.0, 0.2};

		TArray<Visibility::FCellVisibility> Serial;
		const double SerialMs = BestMilliseconds(3, [&]() { Serial = Scenario.Estimator.Estimate(AreaGrid, Observer, Settings); });

		Settings.bParallel = true;
		TArray<Visibility::FCellVisibility> Parallel;
		const double ParallelMs = BestMilliseconds(3, [&]() { Parallel = Scenario.Estimator.Estimate(AreaGrid, Observer, Settings); });

		const double MeshMs = BestMilliseconds(3, [&]()
		{
			Visualization::FHeatmapMeshBuilder::Build(AreaGrid, Scenario.HillTerrain, Parallel, ColorMap, 3.0);
		});

		const FString Line = FString::Printf(
			TEXT("BENCHMARK heatmap: %d cells x %d samples = %d sight lines | serial %.1f ms | parallel %.1f ms (%d worker threads, x%.1f) | mesh %.2f ms"),
			AreaGrid.Num(), Settings.SamplesPerCell, AreaGrid.Num() * Settings.SamplesPerCell, SerialMs, ParallelMs,
			FPlatformMisc::NumberOfWorkerThreadsToSpawn(), SerialMs / FMath::Max(ParallelMs, 1e-6), MeshMs);
		UE_LOG(LogGeoSightBenchmark, Display, TEXT("%s"), *Line);
		AddInfo(Line);

		bool bIdentical = Serial.Num() == Parallel.Num();
		for (int32 Index = 0; bIdentical && Index < Serial.Num(); ++Index)
		{
			bIdentical = Serial[Index].Probability == Parallel[Index].Probability;
		}
		TestTrue("Serial and parallel results are identical", bIdentical);
	});

	It("times observer placement (30 candidates, 32 x 32 cells, 8 samples)", [this]()
	{
		const FBenchmarkScenario Scenario;
		const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 37.5, 32, 32);
		const Placement::FHilltopSiteGenerator Generator(Placement::FHilltopSiteGenerator::FSettings{30, 120.0});
		const TArray<FVector2D> Sites = Generator.Generate(AreaGrid, Scenario.HillTerrain);

		Visibility::FMonteCarloSettings Settings;
		Settings.SamplesPerCell = 8;
		Settings.Noise = Visibility::FSensorNoise{5.0, 0.2};
		Settings.bParallel = true;

		TOptional<Placement::FCoverageMatrix> Matrix;
		const double MatrixMs = BestMilliseconds(1, [&]()
		{
			Matrix.Emplace(Placement::FCoverageMatrixBuilder::Build(Scenario.Estimator, AreaGrid, Sites, Settings));
		});

		const Placement::FCoverageObjective Objective(Matrix.GetValue());
		Placement::FPlacementResult Lazy;
		Placement::FPlacementResult Plain;
		const double LazyMs = BestMilliseconds(5, [&]() { Lazy = Placement::FGreedyPlacementStrategy(true).Place(Objective, 5); });
		const double PlainMs = BestMilliseconds(5, [&]() { Plain = Placement::FGreedyPlacementStrategy(false).Place(Objective, 5); });

		const FString Line = FString::Printf(
			TEXT("BENCHMARK placement: %d candidates x %d cells x %d samples | matrix (parallel) %.1f ms | lazy greedy K=5 %.3f ms (%d gains) | plain greedy %.3f ms (%d gains) | coverage %.1f %%"),
			Sites.Num(), AreaGrid.Num(), Settings.SamplesPerCell, MatrixMs, LazyMs, Lazy.GainEvaluations, PlainMs, Plain.GainEvaluations,
			Lazy.CoverageFraction * 100.0);
		UE_LOG(LogGeoSightBenchmark, Display, TEXT("%s"), *Line);
		AddInfo(Line);

		TestTrue("Lazy and plain greedy agree", Lazy.Sites == Plain.Sites);
	});

	It("times A* on a 512 x 512 visibility-cost grid, corner to corner", [this]()
	{
		// 5 m cells over 2.56 km: hills give slope, a smooth blob field stands in for exposure.
		const Grid::FAreaGrid AreaGrid(FVector2D(-1280.0, -1280.0), 5.0, 512, 512);
		Terrain::FGaussianHillHeightField Hills(0.0);
		Terrain::FGaussianHillHeightField Blobs(0.0);
		FRandomStream Random(2026);
		for (int32 Index = 0; Index < 12; ++Index)
		{
			const FVector2D Center(Random.FRandRange(-1200.0, 1200.0), Random.FRandRange(-1200.0, 1200.0));
			Hills.AddHill(Terrain::FGaussianHill{Center, Random.FRandRange(20.0, 80.0), Random.FRandRange(80.0, 250.0)});
			Blobs.AddHill(Terrain::FGaussianHill{Center + FVector2D(150.0, 0.0), Random.FRandRange(0.4, 1.0), 300.0});
		}
		TArray<double> Exposure = Routing::FGridRouteGraph::SampleHeights(AreaGrid, Blobs);
		for (double& Value : Exposure)
		{
			Value = FMath::Clamp(Value, 0.0, 1.0);
		}

		const Routing::FExposureRouteCostModel CostModel(Routing::FExposureRouteCostModel::FWeights{10.0, 2.0, 1.0});
		const Routing::FGridRouteGraph Graph(AreaGrid, Routing::FGridRouteGraph::SampleHeights(AreaGrid, Hills), MoveTemp(Exposure), CostModel);
		const Routing::FAStarPathfinder AStar;

		Routing::FPathResult Path;
		const double SearchMs = BestMilliseconds(3, [&]()
		{
			Path = AStar.FindPath(Graph, AreaGrid.ToIndex(FIntPoint(0, 0)), AreaGrid.ToIndex(FIntPoint(511, 511)));
		});

		const FString Line = FString::Printf(
			TEXT("BENCHMARK route: A* on %d x %d cells (8-neighbour) | %.1f ms | %d of %d nodes expanded | path %d cells"),
			AreaGrid.GetCellsX(), AreaGrid.GetCellsY(), SearchMs, Path.ExpandedNodes, AreaGrid.Num(), Path.Nodes.Num());
		UE_LOG(LogGeoSightBenchmark, Display, TEXT("%s"), *Line);
		AddInfo(Line);

		TestTrue("Route found", Path.bFound);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
