// Copyright (c) 2026 Ender Erol. MIT License.

#include "Misc/AutomationTest.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visibility/LineOfSightService.h"

#if WITH_DEV_AUTOMATION_TESTS

using GeoSight::Terrain::FGaussianHill;
using GeoSight::Terrain::FGaussianHillHeightField;
using GeoSight::Visibility::FHeightFieldLineOfSightQuery;
using GeoSight::Visibility::FLineOfSightResult;
using GeoSight::Visibility::FLineOfSightService;
using GeoSight::Visibility::FSightHeights;

namespace
{
	/** A 100 m high hill (sigma 50 m) centred at x = 500 m on flat ground. */
	FGaussianHillHeightField MakeSingleHillTerrain()
	{
		FGaussianHillHeightField Terrain(0.0);
		Terrain.AddHill(FGaussianHill{FVector2D(500.0, 0.0), 100.0, 50.0});
		return Terrain;
	}
}

BEGIN_DEFINE_SPEC(FLineOfSightSpec, "GeoSight.Core.Visibility.LineOfSight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FLineOfSightSpec)

void FLineOfSightSpec::Define()
{
	Describe("FGaussianHillHeightField", [this]()
	{
		It("returns the peak height at a hill centre", [this]()
		{
			const FGaussianHillHeightField Terrain = MakeSingleHillTerrain();
			TestNearlyEqual("Peak", Terrain.HeightAt(500.0, 0.0), 100.0, 1e-9);
		});

		It("returns the base height far from every hill", [this]()
		{
			const FGaussianHillHeightField Terrain = MakeSingleHillTerrain();
			TestNearlyEqual("Far away", Terrain.HeightAt(5000.0, 5000.0), 0.0, 1e-9);
		});
	});

	Describe("FHeightFieldLineOfSightQuery", [this]()
	{
		It("sees across flat ground", [this]()
		{
			const FGaussianHillHeightField Flat(0.0);
			const FHeightFieldLineOfSightQuery Query(Flat);
			TestTrue("Visible", Query.Trace(FVector(0, 0, 2), FVector(1000, 0, 2)).IsVisible());
		});

		It("is blocked by a hill between observer and target", [this]()
		{
			const FGaussianHillHeightField Terrain = MakeSingleHillTerrain();
			const FHeightFieldLineOfSightQuery Query(Terrain);

			const FLineOfSightResult Result = Query.Trace(FVector(0, 0, 2), FVector(1000, 0, 2));

			TestFalse("Visible", Result.IsVisible());
			const double BlockX = Result.GetBlockingPointMeters().X;
			TestTrue("Blocking point lies on the hill's near flank", BlockX > 300.0 && BlockX < 500.0);
		});

		It("sees over the hill from high enough", [this]()
		{
			const FGaussianHillHeightField Terrain = MakeSingleHillTerrain();
			const FHeightFieldLineOfSightQuery Query(Terrain);
			TestTrue("Visible", Query.Trace(FVector(0, 0, 250), FVector(1000, 0, 2)).IsVisible());
		});

		It("ignores a hill that is not between the two points", [this]()
		{
			const FGaussianHillHeightField Terrain = MakeSingleHillTerrain();
			const FHeightFieldLineOfSightQuery Query(Terrain);
			TestTrue("Visible", Query.Trace(FVector(0, 0, 2), FVector(0, 1000, 2)).IsVisible());
		});

		It("does not let points resting on the ground block themselves", [this]()
		{
			const FGaussianHillHeightField Flat(0.0);
			const FHeightFieldLineOfSightQuery Query(Flat);
			TestTrue("Visible", Query.Trace(FVector(0, 0, 0), FVector(100, 0, 0)).IsVisible());
		});
	});

	Describe("FLineOfSightService", [this]()
	{
		It("lifts observer and target by their heights", [this]()
		{
			// A 3 m ridge at x = 500: hidden for prone observers, visible from a tower.
			FGaussianHillHeightField Terrain(0.0);
			Terrain.AddHill(FGaussianHill{FVector2D(500.0, 0.0), 3.0, 5.0});
			const FHeightFieldLineOfSightQuery Query(Terrain);
			const FLineOfSightService Service(Query);

			const FVector Observer(0, 0, 0);
			const FVector Target(1000, 0, 0);

			TestFalse("Prone (0.5 m / 0.5 m) is blocked",
				Service.Evaluate(Observer, Target, FSightHeights{0.5, 0.5}).IsVisible());
			TestTrue("Tower (10 m / 1 m) sees over the ridge",
				Service.Evaluate(Observer, Target, FSightHeights{10.0, 1.0}).IsVisible());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
