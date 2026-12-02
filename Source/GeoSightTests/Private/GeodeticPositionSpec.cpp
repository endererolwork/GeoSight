// Copyright (c) 2026 Ender Erol. MIT License.

#include "Geo/GeodeticPosition.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

using GeoSight::Geo::FGeodeticPosition;

BEGIN_DEFINE_SPEC(FGeodeticPositionSpec, "GeoSight.Core.Geo.GeodeticPosition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FGeodeticPositionSpec)

void FGeodeticPositionSpec::Define()
{
	Describe("MakeClamped", [this]()
	{
		It("keeps valid coordinates unchanged", [this]()
		{
			const FGeodeticPosition Position = FGeodeticPosition::MakeClamped(39.8167, 33.0061, 1900.0);
			TestEqual("Latitude", Position.GetLatitude(), 39.8167);
			TestEqual("Longitude", Position.GetLongitude(), 33.0061);
			TestEqual("Height", Position.GetHeightMeters(), 1900.0);
		});

		It("clamps latitude and longitude into range", [this]()
		{
			const FGeodeticPosition Position = FGeodeticPosition::MakeClamped(123.0, -200.0, 0.0);
			TestEqual("Latitude", Position.GetLatitude(), FGeodeticPosition::MaxLatitude);
			TestEqual("Longitude", Position.GetLongitude(), FGeodeticPosition::MinLongitude);
		});

		It("does not clamp height (below-ellipsoid heights are valid)", [this]()
		{
			const FGeodeticPosition Position = FGeodeticPosition::MakeClamped(0.0, 0.0, -50.0);
			TestEqual("Height", Position.GetHeightMeters(), -50.0);
		});
	});

	Describe("ToLongitudeLatitudeHeight", [this]()
	{
		It("uses Cesium's axis order X = longitude, Y = latitude, Z = height", [this]()
		{
			const FVector LonLatHeight = FGeodeticPosition::MakeClamped(39.0, 33.0, 1900.0).ToLongitudeLatitudeHeight();
			TestEqual("X", LonLatHeight.X, 33.0);
			TestEqual("Y", LonLatHeight.Y, 39.0);
			TestEqual("Z", LonLatHeight.Z, 1900.0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
