// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/IDetectionModel.h"
#include "Grid/AreaGrid.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"
#include "Placement/AnnealingPlacementStrategy.h"
#include "Placement/CoverageMatrix.h"
#include "Placement/CoverageMatrixBuilder.h"
#include "Placement/CoverageObjective.h"
#include "Placement/ExhaustivePlacementStrategy.h"
#include "Placement/GreedyPlacementStrategy.h"
#include "Placement/HilltopSiteGenerator.h"
#include "Sampling/StratifiedCellSampler.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;

namespace
{
	/** Random coverage matrix with a sparse-ish structure, like real visibility. */
	Placement::FCoverageMatrix MakeRandomMatrix(int32 NumSites, int32 NumCells, int32 Seed)
	{
		FRandomStream Random(Seed);
		Placement::FCoverageMatrix Matrix(NumSites, NumCells);
		for (int32 Site = 0; Site < NumSites; ++Site)
		{
			for (int32 Cell = 0; Cell < NumCells; ++Cell)
			{
				Matrix.Set(Site, Cell, Random.GetFraction() < 0.35 ? Random.GetFraction() : 0.0);
			}
		}
		return Matrix;
	}

	/**
	 * One Gaussian hill (peak 100 m, sigma 80 m) in the middle of a
	 * 3 km x 3 km area, with the full Monte Carlo stack on top.
	 * From the summit only the dead ground on the hill's own shoulders is
	 * hidden; from the low ground the hill hides a wide wedge behind it.
	 */
	struct FSingleHillScenario
	{
		Terrain::FGaussianHillHeightField HillTerrain{0.0};
		Visibility::FHeightFieldLineOfSightQuery LineOfSight{HillTerrain};
		Sampling::FStratifiedCellSampler Sampler;
		Detection::FPerfectDetectionModel DetectionModel;
		Visibility::FMonteCarloVisibilityEstimator Estimator{LineOfSight, HillTerrain, Sampler, DetectionModel};
		Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 187.5, 16, 16);
		Visibility::FMonteCarloSettings Settings;

		FSingleHillScenario()
		{
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D::ZeroVector, 100.0, 80.0});
			Settings.SamplesPerCell = 4;
			Settings.bParallel = true;  // the analytic terrain is read-only, so this is safe
		}
	};
}

BEGIN_DEFINE_SPEC(FObserverPlacementSpec, "GeoSight.Core.Placement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FObserverPlacementSpec)

void FObserverPlacementSpec::Define()
{
	Describe("FCoverageObjective", [this]()
	{
		It("is the weighted probability that at least one observer sees each cell", [this]()
		{
			Placement::FCoverageMatrix Matrix(2, 2);
			Matrix.Set(0, 0, 0.5);
			Matrix.Set(1, 0, 0.5);
			Matrix.Set(1, 1, 1.0);
			const Placement::FCoverageObjective Objective(Matrix, {1.0, 2.0});

			const TArray<int32> None;
			const TArray<int32> Both{0, 1};
			TestEqual("Empty set", Objective.Evaluate(None), 0.0);
			const TArray<int32> First{0};
			TestNearlyEqual("Site 0 only", Objective.Evaluate(First), 0.5, 1e-12);
			TestNearlyEqual("Both: 1 * (1 - 0.5 * 0.5) + 2 * 1", Objective.Evaluate(Both), 2.75, 1e-12);
			TestNearlyEqual("Fraction", Objective.EvaluateFraction(Both), 2.75 / 3.0, 1e-12);

			TArray<double> Miss = Objective.MakeEmptyMissProbability();
			Objective.Include(0, Miss);
			TestNearlyEqual("Marginal gain of site 1 after site 0", Objective.MarginalGain(1, Miss),
				Objective.Evaluate(Both) - Objective.Evaluate(First), 1e-12);
		});
	});

	Describe("FGreedyPlacementStrategy", [this]()
	{
		It("lazy and plain greedy pick the same sites, lazy with fewer evaluations", [this]()
		{
			const Placement::FGreedyPlacementStrategy Lazy(true);
			const Placement::FGreedyPlacementStrategy Plain(false);
			for (int32 Seed = 1; Seed <= 5; ++Seed)
			{
				const Placement::FCoverageMatrix Matrix = MakeRandomMatrix(40, 200, Seed);
				const Placement::FCoverageObjective Objective(Matrix);
				const Placement::FPlacementResult A = Lazy.Place(Objective, 6);
				const Placement::FPlacementResult B = Plain.Place(Objective, 6);
				TestTrue(FString::Printf(TEXT("Seed %d: same sites"), Seed), A.Sites == B.Sites);
				TestTrue(FString::Printf(TEXT("Seed %d: lazy %d <= plain %d evaluations"), Seed, A.GainEvaluations, B.GainEvaluations),
					A.GainEvaluations <= B.GainEvaluations);
			}
		});

		It("is within (1 - 1/e) of the exhaustive optimum on small problems", [this]()
		{
			const Placement::FGreedyPlacementStrategy Greedy;
			const Placement::FExhaustivePlacementStrategy Exhaustive;
			const double Bound = 1.0 - 1.0 / UE_DOUBLE_EULERS_NUMBER;
			for (int32 Seed = 1; Seed <= 8; ++Seed)
			{
				const Placement::FCoverageMatrix Matrix = MakeRandomMatrix(10, 30, Seed);
				const Placement::FCoverageObjective Objective(Matrix);
				const double GreedyCoverage = Greedy.Place(Objective, 3).Coverage;
				const double Optimum = Exhaustive.Place(Objective, 3).Coverage;
				TestTrue(FString::Printf(TEXT("Seed %d: greedy %.3f <= optimum %.3f"), Seed, GreedyCoverage, Optimum), GreedyCoverage <= Optimum + 1e-9);
				TestTrue(FString::Printf(TEXT("Seed %d: greedy %.3f >= %.3f * optimum"), Seed, GreedyCoverage, Bound), GreedyCoverage >= Bound * Optimum);
			}
		});

		It("gives coverage that never decreases as observers are added", [this]()
		{
			const Placement::FCoverageMatrix Matrix = MakeRandomMatrix(30, 150, 99);
			const Placement::FCoverageObjective Objective(Matrix);
			const Placement::FGreedyPlacementStrategy Greedy;
			double Previous = 0.0;
			for (int32 Count = 1; Count <= 8; ++Count)
			{
				const double Coverage = Greedy.Place(Objective, Count).Coverage;
				TestTrue(FString::Printf(TEXT("K = %d: %.3f >= %.3f"), Count, Coverage, Previous), Coverage >= Previous);
				Previous = Coverage;
			}
		});
	});

	Describe("FAnnealingPlacementStrategy", [this]()
	{
		It("is never worse than its initial strategy, never better than the optimum, and repeatable", [this]()
		{
			const Placement::FGreedyPlacementStrategy Greedy;
			const Placement::FExhaustivePlacementStrategy Exhaustive;
			const Placement::FAnnealingPlacementStrategy Annealing(Greedy, Placement::FAnnealingPlacementStrategy::FSettings{3000, 0.05, 1e-3, 7});
			for (int32 Seed = 1; Seed <= 5; ++Seed)
			{
				const Placement::FCoverageMatrix Matrix = MakeRandomMatrix(12, 40, 100 + Seed);
				const Placement::FCoverageObjective Objective(Matrix);
				const double GreedyCoverage = Greedy.Place(Objective, 4).Coverage;
				const Placement::FPlacementResult Refined = Annealing.Place(Objective, 4);
				const double Optimum = Exhaustive.Place(Objective, 4).Coverage;

				TestTrue(FString::Printf(TEXT("Seed %d: annealed %.4f >= greedy %.4f"), Seed, Refined.Coverage, GreedyCoverage), Refined.Coverage >= GreedyCoverage);
				TestTrue(FString::Printf(TEXT("Seed %d: annealed %.4f <= optimum %.4f"), Seed, Refined.Coverage, Optimum), Refined.Coverage <= Optimum + 1e-9);
				TestTrue(FString::Printf(TEXT("Seed %d: same result twice"), Seed), Annealing.Place(Objective, 4).Sites == Refined.Sites);
			}
		});
	});

	Describe("FHilltopSiteGenerator", [this]()
	{
		It("puts the first candidates on the hilltops and keeps them apart", [this]()
		{
			Terrain::FGaussianHillHeightField TwoHills(0.0);
			TwoHills.AddHill(Terrain::FGaussianHill{FVector2D(-300.0, 0.0), 80.0, 120.0});
			TwoHills.AddHill(Terrain::FGaussianHill{FVector2D(350.0, 200.0), 120.0, 120.0});
			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 50.0, 24, 24);

			const Placement::FHilltopSiteGenerator Generator(Placement::FHilltopSiteGenerator::FSettings{10, 150.0});
			const TArray<FVector2D> Sites = Generator.Generate(AreaGrid, TwoHills);

			TestEqual("Count", Sites.Num(), 10);
			TestTrue("Highest hill first", FVector2D::Distance(Sites[0], FVector2D(350.0, 200.0)) <= 50.0);
			TestTrue("Lower hill second", FVector2D::Distance(Sites[1], FVector2D(-300.0, 0.0)) <= 50.0);
			for (int32 A = 0; A < Sites.Num(); ++A)
			{
				for (int32 B = A + 1; B < Sites.Num(); ++B)
				{
					TestTrue("Separated", FVector2D::Distance(Sites[A], Sites[B]) >= 150.0);
				}
			}
			TestTrue("Deterministic", Generator.Generate(AreaGrid, TwoHills) == Sites);
		});
	});

	Describe("End to end on analytic terrain", [this]()
	{
		It("picks the hilltop on a single Gaussian hill", [this]()
		{
			const FSingleHillScenario Scenario;
			// Hilltop is candidate 2; the others stand on the low ground around the hill.
			const TArray<FVector2D> Sites{
				FVector2D(-1300.0, 0.0), FVector2D(1300.0, 0.0), FVector2D::ZeroVector, FVector2D(0.0, -1300.0), FVector2D(0.0, 1300.0)};

			const Placement::FCoverageMatrix Matrix =
				Placement::FCoverageMatrixBuilder::Build(Scenario.Estimator, Scenario.AreaGrid, Sites, Scenario.Settings);
			const Placement::FCoverageObjective Objective(Matrix);
			const Placement::FPlacementResult Result = Placement::FGreedyPlacementStrategy().Place(Objective, 1);

			TestEqual("Chosen site", Result.Sites.Num() == 1 ? Result.Sites[0] : INDEX_NONE, 2);
			TestTrue(FString::Printf(TEXT("Hilltop sees most of the area (%.1f %%)"), Result.CoverageFraction * 100.0), Result.CoverageFraction > 0.9);
			for (const int32 Low : {0, 1, 3, 4})
			{
				const TArray<int32> LowSite{Low};
				const double LowCoverage = Objective.EvaluateFraction(LowSite);
				TestTrue(FString::Printf(TEXT("Low site %d sees less (%.1f %%)"), Low, LowCoverage * 100.0), LowCoverage < Result.CoverageFraction);
			}
		});

		It("is deterministic from candidates to chosen sites", [this]()
		{
			const FSingleHillScenario Scenario;
			const Placement::FHilltopSiteGenerator Generator(Placement::FHilltopSiteGenerator::FSettings{8, 200.0});
			const Placement::FGreedyPlacementStrategy Greedy;
			const Placement::FAnnealingPlacementStrategy Annealing(Greedy, Placement::FAnnealingPlacementStrategy::FSettings{500, 0.02, 1e-3, 3});

			auto Run = [&]()
			{
				const TArray<FVector2D> Sites = Generator.Generate(Scenario.AreaGrid, Scenario.HillTerrain);
				const Placement::FCoverageMatrix Matrix =
					Placement::FCoverageMatrixBuilder::Build(Scenario.Estimator, Scenario.AreaGrid, Sites, Scenario.Settings);
				return Annealing.Place(Placement::FCoverageObjective(Matrix), 3);
			};

			const Placement::FPlacementResult First = Run();
			const Placement::FPlacementResult Second = Run();
			TestTrue("Same sites", First.Sites == Second.Sites);
			TestEqual("Same coverage", First.Coverage, Second.Coverage);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
