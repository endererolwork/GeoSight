// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/IDetectionModel.h"
#include "Detection/LogisticDetectionModel.h"
#include "Grid/AreaGrid.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"
#include "Sampling/StratifiedCellSampler.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;

namespace
{
	/**
	 * Observer at the origin, a 100 m hill (sigma 50 m) at x = 500 m.
	 * Cells behind the hill (x > ~650 m) are in its shadow.
	 */
	struct FHillScenario
	{
		Terrain::FGaussianHillHeightField HillTerrain{0.0};
		Visibility::FHeightFieldLineOfSightQuery LineOfSight{HillTerrain};
		Sampling::FStratifiedCellSampler Sampler;
		Detection::FPerfectDetectionModel DetectionModel;
		Visibility::FMonteCarloVisibilityEstimator Estimator{LineOfSight, HillTerrain, Sampler, DetectionModel};

		FHillScenario()
		{
			HillTerrain.AddHill(Terrain::FGaussianHill{FVector2D(500.0, 0.0), 100.0, 50.0});
		}
	};

	Visibility::FCellVisibility EstimateSingleCell(const Visibility::FMonteCarloVisibilityEstimator& Estimator,
		const FVector2D& CellCenter, double CellSize, const Visibility::FMonteCarloSettings& Settings)
	{
		const Grid::FAreaGrid OneCell = Grid::FAreaGrid::Centered(CellCenter, CellSize, 1, 1);
		return Estimator.Estimate(OneCell, FVector2D::ZeroVector, Settings)[0];
	}

	bool AreIdentical(const TArray<Visibility::FCellVisibility>& A, const TArray<Visibility::FCellVisibility>& B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < A.Num(); ++Index)
		{
			if (A[Index].Probability != B[Index].Probability || A[Index].StandardError != B[Index].StandardError)
			{
				return false;
			}
		}
		return true;
	}
}

BEGIN_DEFINE_SPEC(FMonteCarloVisibilitySpec, "GeoSight.Core.Visibility.MonteCarlo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FMonteCarloVisibilitySpec)

void FMonteCarloVisibilitySpec::Define()
{
	Describe("FAreaGrid", [this]()
	{
		It("centres the grid and maps indices row-major", [this]()
		{
			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 10.0, 4, 2);
			TestEqual("Num", AreaGrid.Num(), 8);
			TestTrue("Min corner", AreaGrid.GetCellMinMeters(0) == FVector2D(-20.0, -10.0));
			TestTrue("First centre", AreaGrid.GetCellCenterMeters(0) == FVector2D(-15.0, -5.0));
			TestEqual("Index of (3, 1)", AreaGrid.ToIndex(FIntPoint(3, 1)), 7);
			TestTrue("Coordinates of 7", AreaGrid.ToCoordinates(7) == FIntPoint(3, 1));
		});
	});

	Describe("FStratifiedCellSampler", [this]()
	{
		It("returns the requested number of points, all inside the cell", [this]()
		{
			const Sampling::FStratifiedCellSampler Sampler;
			FRandomStream Random(42);
			TArray<FVector2D> Points;
			Sampler.Sample(FVector2D(100.0, 200.0), 10.0, 13, Random, Points);

			TestEqual("Count", Points.Num(), 13);
			for (const FVector2D& Point : Points)
			{
				TestTrue("Inside", Point.X >= 100.0 && Point.X <= 110.0 && Point.Y >= 200.0 && Point.Y <= 210.0);
			}
		});

		It("is deterministic for a fixed seed", [this]()
		{
			const Sampling::FStratifiedCellSampler Sampler;
			FRandomStream RandomA(7);
			FRandomStream RandomB(7);
			TArray<FVector2D> A;
			TArray<FVector2D> B;
			Sampler.Sample(FVector2D::ZeroVector, 25.0, 16, RandomA, A);
			Sampler.Sample(FVector2D::ZeroVector, 25.0, 16, RandomB, B);
			TestTrue("Same points", A == B);
		});
	});

	Describe("FLogisticDetectionModel", [this]()
	{
		It("is 50 % at the half-probability range and falls with distance", [this]()
		{
			const Detection::FLogisticDetectionModel Model(1500.0, 250.0);
			TestNearlyEqual("Pd(R50)", Model.Probability(1500.0), 0.5, 1e-12);
			TestTrue("Close range is near certain", Model.Probability(0.0) > 0.99);
			TestTrue("Far range is near zero", Model.Probability(3000.0) < 0.01);
			TestTrue("Monotonic", Model.Probability(1000.0) > Model.Probability(2000.0));
		});
	});

	Describe("FMonteCarloVisibilityEstimator", [this]()
	{
		It("gives probability 1 everywhere on flat ground without noise", [this]()
		{
			const Terrain::FGaussianHillHeightField Flat(0.0);
			const Visibility::FHeightFieldLineOfSightQuery LineOfSight(Flat);
			const Sampling::FStratifiedCellSampler Sampler;
			const Detection::FPerfectDetectionModel DetectionModel;
			const Visibility::FMonteCarloVisibilityEstimator Estimator(LineOfSight, Flat, Sampler, DetectionModel);

			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D(300.0, 0.0), 50.0, 6, 6);
			for (const Visibility::FCellVisibility& Cell : Estimator.Estimate(AreaGrid, FVector2D::ZeroVector, {}))
			{
				TestEqual("Probability", Cell.Probability, 1.0);
				TestEqual("Standard error", Cell.StandardError, 0.0);
			}
		});

		It("gives low probability in the shadow behind a hill and 1 in front of it", [this]()
		{
			const FHillScenario Scenario;
			Visibility::FMonteCarloSettings Settings;
			Settings.SamplesPerCell = 64;
			Settings.Noise = Visibility::FSensorNoise{5.0, 0.2};

			const Visibility::FCellVisibility InFront = EstimateSingleCell(Scenario.Estimator, FVector2D(200.0, 0.0), 20.0, Settings);
			const Visibility::FCellVisibility Behind = EstimateSingleCell(Scenario.Estimator, FVector2D(800.0, 0.0), 20.0, Settings);

			TestEqual("In front of the hill", InFront.Probability, 1.0);
			TestTrue(FString::Printf(TEXT("Behind the hill (P = %.3f)"), Behind.Probability), Behind.Probability < 0.05);
		});

		It("is deterministic for a fixed seed, serial or parallel", [this]()
		{
			const FHillScenario Scenario;
			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D(500.0, 0.0), 40.0, 16, 8);

			Visibility::FMonteCarloSettings Settings;
			Settings.SamplesPerCell = 16;
			Settings.Seed = 1234;
			Settings.Noise = Visibility::FSensorNoise{10.0, 0.5};

			const TArray<Visibility::FCellVisibility> First = Scenario.Estimator.Estimate(AreaGrid, FVector2D::ZeroVector, Settings);
			const TArray<Visibility::FCellVisibility> Second = Scenario.Estimator.Estimate(AreaGrid, FVector2D::ZeroVector, Settings);
			Settings.bParallel = true;
			const TArray<Visibility::FCellVisibility> Parallel = Scenario.Estimator.Estimate(AreaGrid, FVector2D::ZeroVector, Settings);

			TestTrue("Repeat run is identical", AreIdentical(First, Second));
			TestTrue("Parallel run is identical", AreIdentical(First, Parallel));

			Settings.Seed = 4321;
			const TArray<Visibility::FCellVisibility> OtherSeed = Scenario.Estimator.Estimate(AreaGrid, FVector2D::ZeroVector, Settings);
			TestFalse("Another seed gives another sample", AreIdentical(First, OtherSeed));
		});

		It("converges: the standard error shrinks as the sample count grows", [this]()
		{
			// Flat ground, logistic sensor, a wide cell centred on the 50 % range:
			// per-sample values spread across (0, 1), so the mean is genuinely uncertain.
			const Terrain::FGaussianHillHeightField Flat(0.0);
			const Visibility::FHeightFieldLineOfSightQuery LineOfSight(Flat);
			const Sampling::FStratifiedCellSampler Sampler;
			const Detection::FLogisticDetectionModel DetectionModel(1500.0, 100.0);
			const Visibility::FMonteCarloVisibilityEstimator Estimator(LineOfSight, Flat, Sampler, DetectionModel);

			auto Run = [&](int32 Samples)
			{
				Visibility::FMonteCarloSettings Settings;
				Settings.SamplesPerCell = Samples;
				Settings.Heights = Visibility::FSightHeights{0.0, 0.0};
				return EstimateSingleCell(Estimator, FVector2D(1500.0, 0.0), 400.0, Settings);
			};

			const Visibility::FCellVisibility Few = Run(4);
			const Visibility::FCellVisibility Many = Run(256);

			TestTrue(FString::Printf(TEXT("SE(256) = %.4f < SE(4) = %.4f / 4"), Many.StandardError, Few.StandardError),
				Many.StandardError < Few.StandardError / 4.0);
			TestNearlyEqual("Mean is close to 0.5 by symmetry", Many.Probability, 0.5, 0.05);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
