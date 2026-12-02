// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/IDetectionModel.h"
#include "Grid/AreaGrid.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"
#include "Routing/AStarPathfinder.h"
#include "Routing/ExposureField.h"
#include "Routing/ExposureRouteCostModel.h"
#include "Routing/GridRouteGraph.h"
#include "Routing/LeastVisibleRoutePlanner.h"
#include "Routing/RouteEvaluation.h"
#include "Sampling/StratifiedCellSampler.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visualization/ColorMap.h"
#include "Visualization/RouteRibbonBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;

namespace
{
	/** Decorator that hides the heuristic: A* on it is Dijkstra, the reference for optimality. */
	class FZeroHeuristicGraph final : public Routing::ISearchGraph
	{
	public:
		explicit FZeroHeuristicGraph(const Routing::ISearchGraph& InInner) : Inner(InInner) {}

		virtual int32 NumNodes() const override { return Inner.NumNodes(); }
		virtual void ForEachNeighbour(int32 Node, TFunctionRef<void(int32, double)> Visit) const override { Inner.ForEachNeighbour(Node, Visit); }
		virtual double EstimateCost(int32, int32) const override { return 0.0; }

	private:
		const Routing::ISearchGraph& Inner;
	};

	TArray<double> Zeros(int32 Count)
	{
		TArray<double> Values;
		Values.Init(0.0, Count);
		return Values;
	}

	/** Smooth random exposure: a few random Gaussian blobs, clamped to [0, 1]. */
	TArray<double> RandomExposure(const Grid::FAreaGrid& AreaGrid, int32 Seed)
	{
		FRandomStream Random(Seed);
		Terrain::FGaussianHillHeightField Blobs(0.0);
		const double Size = AreaGrid.GetCellSizeMeters() * AreaGrid.GetCellsX();
		for (int32 Blob = 0; Blob < 6; ++Blob)
		{
			const FVector2D Center = AreaGrid.GetCellMinMeters(0) + FVector2D(Random.FRandRange(0.0, Size), Random.FRandRange(0.0, Size));
			Blobs.AddHill(Terrain::FGaussianHill{Center, Random.FRandRange(0.3, 1.0), Size * 0.12});
		}
		TArray<double> Exposure = Routing::FGridRouteGraph::SampleHeights(AreaGrid, Blobs);
		for (double& Value : Exposure)
		{
			Value = FMath::Clamp(Value, 0.0, 1.0);
		}
		return Exposure;
	}

	/**
	 * A hill (peak 80 m, sigma 150 m) at the origin, watched by an observer
	 * 800 m to the west: its west face is in view, its east face and the
	 * wedge behind it are hidden. Start and goal lie on the observer's side,
	 * so the shortest path runs along the visible west face; the covert route
	 * should cross over to the hidden side. (Start and goal themselves are in
	 * view, so no route can be fully hidden.)
	 */
	struct FHillsideScenario
	{
		Terrain::FGaussianHillHeightField HillTerrain{0.0};
		Visibility::FHeightFieldLineOfSightQuery LineOfSight{HillTerrain};
		Sampling::FStratifiedCellSampler Sampler;
		Detection::FPerfectDetectionModel DetectionModel;
		Visibility::FMonteCarloVisibilityEstimator Estimator{LineOfSight, HillTerrain, Sampler, DetectionModel};
		Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 40.0, 40, 40);
		FVector2D ObserverMeters{-800.0, 0.0};
		FVector2D StartMeters{-150.0, -500.0};
		FVector2D GoalMeters{-150.0, 500.0};
		TArray<double> Exposure;
		TArray<double> Heights;

		FHillsideScenario()
		{
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D::ZeroVector, 80.0, 150.0});
			Visibility::FMonteCarloSettings Settings;
			Settings.SamplesPerCell = 4;
			Settings.bParallel = true;  // analytic terrain is read-only
			const TArray<FVector2D> Observers{ObserverMeters};
			Exposure = Routing::FExposureField::FromObservers(Estimator, AreaGrid, Observers, Settings);
			Heights = Routing::FGridRouteGraph::SampleHeights(AreaGrid, HillTerrain);
		}

		Routing::FRoutePlan Plan(double ExposureWeight) const
		{
			const Routing::FExposureRouteCostModel CostModel(Routing::FExposureRouteCostModel::FWeights{ExposureWeight, 0.0, 10.0});
			const Routing::FGridRouteGraph Graph(AreaGrid, Heights, Exposure, CostModel);
			const Routing::FAStarPathfinder AStar;
			return Routing::FLeastVisibleRoutePlanner(Graph, AStar).Plan(StartMeters, GoalMeters);
		}
	};

	double MeanX(const Routing::FRouteEvaluation& Evaluation)
	{
		double Sum = 0.0;
		for (const FVector& Point : Evaluation.PointsMeters)
		{
			Sum += Point.X;
		}
		return Evaluation.PointsMeters.Num() > 0 ? Sum / Evaluation.PointsMeters.Num() : 0.0;
	}
}

BEGIN_DEFINE_SPEC(FRoutingSpec, "GeoSight.Core.Routing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FRoutingSpec)

void FRoutingSpec::Define()
{
	Describe("FExposureRouteCostModel", [this]()
	{
		It("charges distance weighted by exposure and slope, and blocks steep steps", [this]()
		{
			const Routing::FExposureRouteCostModel Model(Routing::FExposureRouteCostModel::FWeights{10.0, 2.0, 1.0});
			TestNearlyEqual("Flat, hidden", Model.StepCost(Routing::FTerrainStep{10.0, 0.0, 0.0}), 10.0, 1e-12);
			TestNearlyEqual("Flat, half seen", Model.StepCost(Routing::FTerrainStep{10.0, 0.0, 0.5}), 60.0, 1e-12);
			TestNearlyEqual("Slope 0.5, hidden", Model.StepCost(Routing::FTerrainStep{10.0, -5.0, 0.0}), 20.0, 1e-12);
			TestFalse("Steeper than MaxSlope is impassable", FMath::IsFinite(Model.StepCost(Routing::FTerrainStep{10.0, 11.0, 0.0})));
		});
	});

	Describe("FAStarPathfinder", [this]()
	{
		It("finds the straight-line distance on flat ground when exposure weight is 0", [this]()
		{
			const Grid::FAreaGrid AreaGrid(FVector2D::ZeroVector, 10.0, 30, 30);
			const Routing::FExposureRouteCostModel Model(Routing::FExposureRouteCostModel::FWeights{0.0, 0.0, 1.0});
			const Routing::FGridRouteGraph Graph(AreaGrid, Zeros(AreaGrid.Num()), RandomExposure(AreaGrid, 3), Model);
			const Routing::FAStarPathfinder AStar;
			const Routing::FLeastVisibleRoutePlanner Planner(Graph, AStar);

			const Routing::FRoutePlan Row = Planner.Plan(FVector2D(5.0, 55.0), FVector2D(255.0, 55.0));
			TestTrue("Row: found", Row.Path.bFound);
			TestNearlyEqual("Row: length = 250 m", Row.Evaluation.LengthMeters, 250.0, 1e-9);
			TestNearlyEqual("Row: cost = length", Row.Path.Cost, 250.0, 1e-9);

			const Routing::FRoutePlan Diagonal = Planner.Plan(FVector2D(5.0, 5.0), FVector2D(205.0, 205.0));
			TestNearlyEqual("Diagonal: length = 200 * sqrt(2) m", Diagonal.Evaluation.LengthMeters, 200.0 * UE_DOUBLE_SQRT_2, 1e-9);
		});

		It("returns the same cost as Dijkstra (the heuristic is admissible)", [this]()
		{
			const Grid::FAreaGrid AreaGrid(FVector2D::ZeroVector, 20.0, 40, 40);
			const Routing::FExposureRouteCostModel Model(Routing::FExposureRouteCostModel::FWeights{15.0, 0.0, 1.0});
			const Routing::FAStarPathfinder AStar;
			for (int32 Seed = 1; Seed <= 5; ++Seed)
			{
				const Routing::FGridRouteGraph Graph(AreaGrid, Zeros(AreaGrid.Num()), RandomExposure(AreaGrid, Seed), Model);
				const int32 Start = AreaGrid.ToIndex(FIntPoint(1, 2));
				const int32 Goal = AreaGrid.ToIndex(FIntPoint(37, 35));

				const Routing::FPathResult Heuristic = AStar.FindPath(Graph, Start, Goal);
				const Routing::FPathResult Dijkstra = AStar.FindPath(FZeroHeuristicGraph(Graph), Start, Goal);
				TestNearlyEqual(FString::Printf(TEXT("Seed %d: A* cost = Dijkstra cost"), Seed), Heuristic.Cost, Dijkstra.Cost, 1e-6);
				TestTrue(FString::Printf(TEXT("Seed %d: A* expands fewer nodes (%d <= %d)"), Seed, Heuristic.ExpandedNodes, Dijkstra.ExpandedNodes),
					Heuristic.ExpandedNodes <= Dijkstra.ExpandedNodes);
			}
		});

		It("reports unreachable goals and handles start == goal", [this]()
		{
			// A 200 m cliff along column x = 10 cuts the grid in two.
			const Grid::FAreaGrid AreaGrid(FVector2D::ZeroVector, 10.0, 20, 20);
			TArray<double> Heights = Zeros(AreaGrid.Num());
			for (int32 Y = 0; Y < 20; ++Y)
			{
				Heights[AreaGrid.ToIndex(FIntPoint(10, Y))] = 200.0;
			}
			const Routing::FExposureRouteCostModel Model(Routing::FExposureRouteCostModel::FWeights{1.0, 1.0, 1.0});
			const Routing::FGridRouteGraph Graph(AreaGrid, Heights, Zeros(AreaGrid.Num()), Model);
			const Routing::FAStarPathfinder AStar;

			const Routing::FPathResult Blocked = AStar.FindPath(Graph, AreaGrid.ToIndex(FIntPoint(2, 5)), AreaGrid.ToIndex(FIntPoint(17, 5)));
			TestFalse("Across the cliff: not found", Blocked.bFound);
			TestEqual("Across the cliff: no nodes", Blocked.Nodes.Num(), 0);
			TestTrue("Explored the whole reachable side", Blocked.ExpandedNodes == 10 * 20);

			const Routing::FPathResult Same = AStar.FindPath(Graph, 42, 42);
			TestTrue("Start == goal: found", Same.bFound && Same.Nodes.Num() == 1 && Same.Cost == 0.0);

			TestFalse("Invalid node index", AStar.FindPath(Graph, -1, 5).bFound);
			const Routing::FLeastVisibleRoutePlanner Planner(Graph, AStar);
			TestFalse("Goal outside the grid", Planner.Plan(FVector2D(5.0, 5.0), FVector2D(5000.0, 5.0)).Path.bFound);
		});
	});

	Describe("Least-visible route on analytic terrain", [this]()
	{
		It("leaves the observer's side of a hill for its hidden side", [this]()
		{
			const FHillsideScenario Scenario;
			const Routing::FRoutePlan Shortest = Scenario.Plan(0.0);
			const Routing::FRoutePlan Covert = Scenario.Plan(20.0);

			TestTrue("Both found", Shortest.Path.bFound && Covert.Path.bFound);
			TestTrue(FString::Printf(TEXT("Covert route is less exposed (%.0f m < %.0f m in sight)"),
				Covert.Evaluation.ExposedMeters, Shortest.Evaluation.ExposedMeters),
				Covert.Evaluation.ExposedMeters < 0.8 * Shortest.Evaluation.ExposedMeters);
			TestTrue(FString::Printf(TEXT("Covert route detours east, away from the observer (mean x %.0f m vs %.0f m)"),
				MeanX(Covert.Evaluation), MeanX(Shortest.Evaluation)),
				MeanX(Covert.Evaluation) > MeanX(Shortest.Evaluation) + 100.0);
			TestTrue("Covert route is longer", Covert.Evaluation.LengthMeters > Shortest.Evaluation.LengthMeters);
		});

		It("is deterministic", [this]()
		{
			const FHillsideScenario First;
			const FHillsideScenario Second;
			const Routing::FRoutePlan A = First.Plan(20.0);
			const Routing::FRoutePlan B = Second.Plan(20.0);
			TestTrue("Same cells", A.Path.Nodes == B.Path.Nodes);
			TestEqual("Same cost", A.Path.Cost, B.Path.Cost);
		});
	});

	Describe("FRouteEvaluator and FRouteRibbonBuilder", [this]()
	{
		It("measure a known path and build one quad per segment", [this]()
		{
			const Grid::FAreaGrid AreaGrid(FVector2D::ZeroVector, 10.0, 3, 1);
			const TArray<double> Heights{0.0, 0.0, 0.0};
			const TArray<double> Exposure{0.0, 1.0, 1.0};
			const TArray<int32> Path{0, 1, 2};
			const Routing::FRouteEvaluation Evaluation = Routing::FRouteEvaluator::Evaluate(AreaGrid, Heights, Exposure, Path);

			TestNearlyEqual("Length", Evaluation.LengthMeters, 20.0, 1e-12);
			TestNearlyEqual("Exposed metres = 10 * 0.5 + 10 * 1", Evaluation.ExposedMeters, 15.0, 1e-12);
			TestNearlyEqual("Mean exposure", Evaluation.MeanExposure, 0.75, 1e-12);
			TestEqual("Max exposure", Evaluation.MaxExposure, 1.0);
			TestNearlyEqual("Distance along at the end", Evaluation.DistanceAlongMeters.Last(), 20.0, 1e-12);

			const Visualization::FViridisColorMap Map;
			const Visualization::FHeatmapMesh Ribbon = Visualization::FRouteRibbonBuilder::Build(Evaluation.PointsMeters, Evaluation.Exposure, Map, 4.0, 2.0);
			TestEqual("Vertices", Ribbon.VerticesMeters.Num(), 8);
			TestEqual("Triangle indices", Ribbon.Triangles.Num(), 12);
			TestNearlyEqual("Ribbon width", FVector::Distance(Ribbon.VerticesMeters[0], Ribbon.VerticesMeters[1]), 4.0, 1e-9);
			TestNearlyEqual("Hover", Ribbon.VerticesMeters[0].Z, 2.0, 1e-12);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
