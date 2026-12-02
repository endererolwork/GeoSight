// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/LogisticDetectionModel.h"
#include "Grid/AreaGrid.h"
#include "Misc/AutomationTest.h"
#include "Routing/GridRouteGraph.h"
#include "Sampling/StratifiedCellSampler.h"
#include "Scenario/ScenarioEvaluator.h"
#include "Scenario/VisibilityRowCache.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visualization/ColorMap.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;

namespace
{
	/** Two hills in a 1.2 km square, logistic sensor, the full Monte Carlo stack. */
	struct FWhatIfTerrain
	{
		Terrain::FGaussianHillHeightField HillTerrain{0.0};
		Visibility::FHeightFieldLineOfSightQuery LineOfSight{HillTerrain};
		Sampling::FStratifiedCellSampler Sampler;
		Detection::FLogisticDetectionModel DetectionModel{900.0, 150.0};
		Visibility::FMonteCarloVisibilityEstimator Estimator{LineOfSight, HillTerrain, Sampler, DetectionModel};
		Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 50.0, 24, 24);
		Visibility::FMonteCarloSettings Settings;
		TArray<double> Heights;

		FWhatIfTerrain()
		{
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D(-200.0, 100.0), 70.0, 120.0});
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D(250.0, -200.0), 50.0, 100.0});
			Settings.SamplesPerCell = 4;
			Settings.bParallel = true;  // analytic terrain is read-only
			Heights = Routing::FGridRouteGraph::SampleHeights(AreaGrid, HillTerrain);
		}
	};
}

BEGIN_DEFINE_SPEC(FScenarioSpec, "GeoSight.Core.Scenario",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FScenarioSpec)

void FScenarioSpec::Define()
{
	Describe("FVisibilityRowCache", [this]()
	{
		It("estimates each observer position once and only re-estimates moved observers", [this]()
		{
			const FWhatIfTerrain World;
			Scenario::FVisibilityRowCache Cache(World.Estimator, World.AreaGrid, World.Settings);

			TArray<FVector2D> Observers{FVector2D(-500.0, -500.0), FVector2D(0.0, 400.0), FVector2D(450.0, 0.0)};
			Scenario::FScenarioEvaluator::Evaluate(Cache, Observers, World.Heights, nullptr);
			TestEqual("Three rows for three observers", Cache.GetEstimatedRowCount(), 3);

			Scenario::FScenarioEvaluator::Evaluate(Cache, Observers, World.Heights, nullptr);
			TestEqual("Unchanged scenario costs nothing", Cache.GetEstimatedRowCount(), 3);

			Observers[1] = FVector2D(50.0, 380.0);
			Scenario::FScenarioEvaluator::Evaluate(Cache, Observers, World.Heights, nullptr);
			TestEqual("Moving one observer re-estimates one row", Cache.GetEstimatedRowCount(), 4);
			TestEqual("The old position was dropped", Cache.NumCachedRows(), 3);

			const TArray<double>& Row = Cache.GetRow(Observers[0]);
			const TArray<Visibility::FCellVisibility> Direct = World.Estimator.Estimate(World.AreaGrid, Observers[0], World.Settings);
			bool bSame = Row.Num() == Direct.Num();
			for (int32 Cell = 0; bSame && Cell < Row.Num(); ++Cell)
			{
				bSame = Row[Cell] == Direct[Cell].Probability;
			}
			TestTrue("A cached row equals a direct estimate", bSame);
		});
	});

	Describe("FScenarioEvaluator", [this]()
	{
		It("never loses coverage when an observer is added", [this]()
		{
			const FWhatIfTerrain World;
			Scenario::FVisibilityRowCache Cache(World.Estimator, World.AreaGrid, World.Settings);

			const TArray<FVector2D> Candidates{FVector2D(-200.0, 100.0), FVector2D(250.0, -200.0), FVector2D(-500.0, 500.0), FVector2D(500.0, 500.0)};
			TArray<FVector2D> Observers;
			double Previous = 0.0;
			for (const FVector2D& Candidate : Candidates)
			{
				Observers.Add(Candidate);
				const double Coverage = Scenario::FScenarioEvaluator::Evaluate(Cache, Observers, World.Heights, nullptr).CoverageFraction;
				TestTrue(FString::Printf(TEXT("%d observers: %.3f >= %.3f"), Observers.Num(), Coverage, Previous), Coverage >= Previous);
				Previous = Coverage;
			}
		});

		It("compares B against A: zero for identical scenarios, signed otherwise", [this]()
		{
			const FWhatIfTerrain World;
			Scenario::FVisibilityRowCache Cache(World.Estimator, World.AreaGrid, World.Settings);
			Scenario::FRouteRequest Route;
			Route.StartMeters = FVector2D(-550.0, -550.0);
			Route.GoalMeters = FVector2D(550.0, 550.0);

			const TArray<FVector2D> Base{FVector2D(-500.0, 0.0)};
			const TArray<FVector2D> More{FVector2D(-500.0, 0.0), FVector2D(0.0, -550.0)};
			const Scenario::FScenarioResult A = Scenario::FScenarioEvaluator::Evaluate(Cache, Base, World.Heights, &Route);
			const Scenario::FScenarioResult SameAsA = Scenario::FScenarioEvaluator::Evaluate(Cache, Base, World.Heights, &Route);
			const Scenario::FScenarioResult B = Scenario::FScenarioEvaluator::Evaluate(Cache, More, World.Heights, &Route);

			const Scenario::FScenarioComparison None = Scenario::FScenarioEvaluator::Compare(A, SameAsA);
			TestEqual("Same scenario: coverage delta", None.CoverageDelta, 0.0);
			TestEqual("Same scenario: route delta", None.RouteExposedMetersDelta, 0.0);

			const Scenario::FScenarioComparison Delta = Scenario::FScenarioEvaluator::Compare(A, B);
			TestTrue(FString::Printf(TEXT("B adds an observer: coverage delta %.3f > 0"), Delta.CoverageDelta), Delta.CoverageDelta > 0.0);
			TestNearlyEqual("Coverage delta = B - A", Delta.CoverageDelta, B.CoverageFraction - A.CoverageFraction, 1e-12);
			bool bNonNegative = true;
			for (const double Difference : Delta.SeenDifference)
			{
				bNonNegative &= Difference >= -1e-12;
			}
			TestTrue("No cell is seen less after adding an observer", bNonNegative);
			TestTrue("Both routes found", A.Route.Path.bFound && B.Route.Path.bFound);
		});

		It("with no observers, sees nothing and routes along the shortest path", [this]()
		{
			const FWhatIfTerrain World;
			Scenario::FVisibilityRowCache Cache(World.Estimator, World.AreaGrid, World.Settings);
			Scenario::FRouteRequest Route;
			Route.StartMeters = FVector2D(-575.0, -25.0);
			Route.GoalMeters = FVector2D(575.0, -25.0);
			Route.Weights.SlopeWeight = 0.0;

			const Scenario::FScenarioResult Empty = Scenario::FScenarioEvaluator::Evaluate(Cache, {}, World.Heights, &Route);
			TestEqual("Coverage", Empty.CoverageFraction, 0.0);
			TestEqual("Exposed metres", Empty.Route.Evaluation.ExposedMeters, 0.0);
			TestEqual("Path cells: one straight row", Empty.Route.Path.Nodes.Num(), 24);
		});
	});

	Describe("FDivergingColorMap", [this]()
	{
		It("maps -1 to blue, 0 to neutral and +1 to red", [this]()
		{
			const Visualization::FDivergingColorMap Map;
			TestEqual("Less", Map.Map(Visualization::FDivergingColorMap::FromDifference(-1.0)), FColor(33, 102, 172));
			TestEqual("No change", Map.Map(Visualization::FDivergingColorMap::FromDifference(0.0)), FColor(247, 247, 247));
			TestEqual("More", Map.Map(Visualization::FDivergingColorMap::FromDifference(1.0)), FColor(178, 24, 43));
			TestEqual("Clamped", Visualization::FDivergingColorMap::FromDifference(-5.0), 0.0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
