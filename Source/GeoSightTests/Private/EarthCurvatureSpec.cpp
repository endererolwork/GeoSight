// Copyright (c) 2026 Ender Erol. MIT License.

#include "Misc/AutomationTest.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/EarthCurvatureLineOfSightQuery.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visibility/LineOfSightService.h"

#if WITH_DEV_AUTOMATION_TESTS

using GeoSight::Terrain::FGaussianHill;
using GeoSight::Terrain::FGaussianHillHeightField;
using GeoSight::Visibility::FEarthCurvatureLineOfSightQuery;
using GeoSight::Visibility::FEarthCurvatureModel;
using GeoSight::Visibility::FHeightFieldLineOfSightQuery;
using GeoSight::Visibility::FLineOfSightService;
using GeoSight::Visibility::FSightHeights;

BEGIN_DEFINE_SPEC(FEarthCurvatureSpec, "GeoSight.Core.Visibility.EarthCurvature",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FEarthCurvatureSpec)

void FEarthCurvatureSpec::Define()
{
	// Standing observer (1.8 m) and a 1 m target on flat ground, 10 km apart.
	// With R_eff = R / (1 - 0.13) the horizons are 5.1 km and 3.8 km: 8.9 km < 10 km.
	const FVector Observer(0.0, 0.0, 0.0);
	const FVector FarTarget(10000.0, 0.0, 0.0);
	const FSightHeights Standing{1.8, 1.0};

	It("drops a 10 km line by about 7 m with the effective Earth radius, and only refracts on curved terrain", [this]()
	{
		const double R = FEarthCurvatureModel::EarthRadiusMeters;
		TestNearlyEqual("Flat terrain: curvature minus refraction", FEarthCurvatureModel::ForFlatTerrain().ApparentDropMeters(10000.0),
			(1.0 - 0.13) * 1e8 / (2.0 * R), 1e-9);
		TestNearlyEqual("About 6.8 m", FEarthCurvatureModel::ForFlatTerrain().ApparentDropMeters(10000.0), 6.83, 0.01);
		TestNearlyEqual("Curved (Cesium) terrain: refraction only, the line bends with the Earth",
			FEarthCurvatureModel::ForCurvedTerrain().ApparentDropMeters(10000.0), -0.13 * 1e8 / (2.0 * R), 1e-9);
		TestEqual("None", FEarthCurvatureModel::None().ApparentDropMeters(10000.0), 0.0);
	});

	It("hides a low target about 10 km away behind the horizon", [this, Observer, FarTarget, Standing]()
	{
		const FGaussianHillHeightField Flat(0.0);
		const FHeightFieldLineOfSightQuery Plain(Flat);
		const FEarthCurvatureLineOfSightQuery Curved(Plain, FEarthCurvatureModel::ForFlatTerrain());

		TestTrue("Flat world: visible", FLineOfSightService(Plain).Evaluate(Observer, FarTarget, Standing).IsVisible());
		TestFalse("Curved world: hidden", FLineOfSightService(Curved).Evaluate(Observer, FarTarget, Standing).IsVisible());
	});

	It("still sees a 30 m mast at the same distance", [this, Observer, FarTarget]()
	{
		const FGaussianHillHeightField Flat(0.0);
		const FHeightFieldLineOfSightQuery Plain(Flat);
		const FEarthCurvatureLineOfSightQuery Curved(Plain, FEarthCurvatureModel::ForFlatTerrain());

		TestTrue("Visible", FLineOfSightService(Curved).Evaluate(Observer, FarTarget, FSightHeights{1.8, 30.0}).IsVisible());
	});

	It("does not change short sight lines", [this]()
	{
		FGaussianHillHeightField Terrain(0.0);
		Terrain.AddHill(FGaussianHill{FVector2D(300.0, 200.0), 40.0, 80.0});
		Terrain.AddHill(FGaussianHill{FVector2D(600.0, 500.0), 25.0, 60.0});
		Terrain.AddHill(FGaussianHill{FVector2D(150.0, 650.0), 15.0, 40.0});
		const FHeightFieldLineOfSightQuery Plain(Terrain);
		const FEarthCurvatureLineOfSightQuery Curved(Plain, FEarthCurvatureModel::ForFlatTerrain());
		const FLineOfSightService PlainService(Plain);
		const FLineOfSightService CurvedService(Curved);

		int32 Pairs = 0;
		int32 Differences = 0;
		int32 Blocked = 0;
		for (int32 From = 0; From < 6; ++From)
		{
			for (int32 To = 0; To < 6; ++To)
			{
				const FVector A(From * 130.0, 40.0, 0.0);
				const FVector B(80.0, To * 140.0 + 10.0, 0.0);
				const FVector GroundA(A.X, A.Y, Terrain.HeightAt(A.X, A.Y));
				const FVector GroundB(B.X, B.Y, Terrain.HeightAt(B.X, B.Y));
				const bool bPlain = PlainService.Evaluate(GroundA, GroundB, FSightHeights{}).IsVisible();
				const bool bCurved = CurvedService.Evaluate(GroundA, GroundB, FSightHeights{}).IsVisible();
				++Pairs;
				Differences += bPlain != bCurved ? 1 : 0;
				Blocked += bPlain ? 0 : 1;
			}
		}
		TestEqual("Same answer for every pair under 1 km", Differences, 0);
		TestTrue("The terrain blocks some of the pairs (the test is not trivial)", Blocked > 0 && Blocked < Pairs);
	});

	It("adds only refraction on curved terrain, so it never hides what the plain trace sees", [this, Observer, FarTarget, Standing]()
	{
		// Stand-in for the Cesium world trace: the decorator must not add the
		// curvature drop again on terrain that already has it.
		const FGaussianHillHeightField Flat(0.0);
		const FHeightFieldLineOfSightQuery Plain(Flat);
		const FEarthCurvatureLineOfSightQuery RefractionOnly(Plain, FEarthCurvatureModel::ForCurvedTerrain());

		TestTrue("Visible", FLineOfSightService(RefractionOnly).Evaluate(Observer, FarTarget, Standing).IsVisible());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
