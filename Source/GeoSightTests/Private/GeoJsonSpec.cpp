// Copyright (c) 2026 Ender Erol. MIT License.

#include "Dom/JsonObject.h"
#include "Export/GeoJsonWriter.h"
#include "Grid/AreaGrid.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

using GeoSight::Export::FGeoJsonFeatureCollection;
using GeoSight::Export::FGeoJsonProperties;
using GeoSight::Grid::FAreaGrid;

namespace
{
	TSharedPtr<FJsonObject> Parse(const FString& Text)
	{
		TSharedPtr<FJsonObject> Root;
		FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root);
		return Root;
	}

	const TArray<TSharedPtr<FJsonValue>>& Coordinates(const TSharedPtr<FJsonValue>& Feature)
	{
		return Feature->AsObject()->GetObjectField(TEXT("geometry"))->GetArrayField(TEXT("coordinates"));
	}

	/** Elmadag: longitude 33.0061 east, latitude 39.8167 north. */
	const FVector2D Elmadag(33.0061, 39.8167);
}

BEGIN_DEFINE_SPEC(FGeoJsonSpec, "GeoSight.Core.Export.GeoJson",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FGeoJsonSpec)

void FGeoJsonSpec::Define()
{
	It("writes a FeatureCollection that parses as JSON, with Point, LineString and Polygon features", [this]()
	{
		FGeoJsonFeatureCollection Collection;
		Collection.AddPoint(Elmadag, FGeoJsonProperties().Add(TEXT("name"), TEXT("Observer \"1\"")).Add(TEXT("coverage_percent"), 41.25));
		Collection.AddLineString({Elmadag, Elmadag + FVector2D(0.01, 0.005)},
			FGeoJsonProperties().Add(TEXT("length_m"), 1234.5).Add(TEXT("exposed_m"), 106.0));
		Collection.AddPolygon({Elmadag, Elmadag + FVector2D(0.001, 0.0), Elmadag + FVector2D(0.001, 0.001)},
			FGeoJsonProperties().Add(TEXT("probability"), 0.5));
		Collection.AddLineString({Elmadag}, FGeoJsonProperties());  // too short: skipped

		const TSharedPtr<FJsonObject> Root = Parse(Collection.ToString());
		if (!TestTrue("Valid JSON", Root.IsValid()))
		{
			return;
		}
		TestEqual("Type", Root->GetStringField(TEXT("type")), FString(TEXT("FeatureCollection")));
		const TArray<TSharedPtr<FJsonValue>>& Features = Root->GetArrayField(TEXT("features"));
		if (!TestEqual("Features", Features.Num(), 3))
		{
			return;
		}
		const TCHAR* Types[] = {TEXT("Point"), TEXT("LineString"), TEXT("Polygon")};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			TestEqual("Geometry type", Features[Index]->AsObject()->GetObjectField(TEXT("geometry"))->GetStringField(TEXT("type")), FString(Types[Index]));
		}
		const TSharedPtr<FJsonObject> Properties = Features[0]->AsObject()->GetObjectField(TEXT("properties"));
		TestEqual("Escaped text survives", Properties->GetStringField(TEXT("name")), FString(TEXT("Observer \"1\"")));
		TestEqual("Number", Properties->GetNumberField(TEXT("coverage_percent")), 41.25);
	});

	It("puts longitude before latitude (RFC 7946)", [this]()
	{
		FGeoJsonFeatureCollection Collection;
		Collection.AddPoint(Elmadag, FGeoJsonProperties());
		const TSharedPtr<FJsonObject> Root = Parse(Collection.ToString());
		if (!TestTrue("Valid JSON", Root.IsValid()))
		{
			return;
		}
		const TArray<TSharedPtr<FJsonValue>>& Position = Coordinates(Root->GetArrayField(TEXT("features"))[0]);
		TestNearlyEqual("First: longitude", Position[0]->AsNumber(), 33.0061, 1e-7);
		TestNearlyEqual("Second: latitude", Position[1]->AsNumber(), 39.8167, 1e-7);
	});

	It("closes every grid cell polygon and winds it counter-clockwise", [this]()
	{
		// Unreal's Y axis points south in a Cesium level, so world -> lon/lat flips the winding.
		const FAreaGrid Grid(FVector2D::ZeroVector, 100.0, 3, 2);
		const auto ToLongitudeLatitude = [](const FVector2D& Meters) { return Elmadag + FVector2D(Meters.X, -Meters.Y) * 1e-5; };

		FGeoJsonFeatureCollection Collection;
		Collection.AddGridCells(Grid, ToLongitudeLatitude, [](int32 Cell) { return FGeoJsonProperties().Add(TEXT("probability"), Cell * 0.1); });
		TestEqual("One polygon per cell", Collection.Num(), Grid.Num());

		const TSharedPtr<FJsonObject> Root = Parse(Collection.ToString());
		if (!TestTrue("Valid JSON", Root.IsValid()))
		{
			return;
		}
		for (const TSharedPtr<FJsonValue>& Feature : Root->GetArrayField(TEXT("features")))
		{
			const TArray<TSharedPtr<FJsonValue>>& Ring = Coordinates(Feature)[0]->AsArray();
			if (!TestEqual("Four corners plus the closing point", Ring.Num(), 5))
			{
				return;
			}
			double TwiceArea = 0.0;
			for (int32 Index = 0; Index + 1 < Ring.Num(); ++Index)
			{
				const TArray<TSharedPtr<FJsonValue>>& A = Ring[Index]->AsArray();
				const TArray<TSharedPtr<FJsonValue>>& B = Ring[Index + 1]->AsArray();
				TwiceArea += A[0]->AsNumber() * B[1]->AsNumber() - B[0]->AsNumber() * A[1]->AsNumber();
			}
			TestTrue("Counter-clockwise", TwiceArea > 0.0);
			TestEqual("Closed", Ring[0]->AsArray()[0]->AsNumber(), Ring[4]->AsArray()[0]->AsNumber());
		}
	});

	It("writes null for numbers JSON cannot hold", [this]()
	{
		FGeoJsonFeatureCollection Collection;
		Collection.AddPoint(Elmadag, FGeoJsonProperties().Add(TEXT("coverage_percent"), std::numeric_limits<double>::quiet_NaN()));
		const TSharedPtr<FJsonObject> Root = Parse(Collection.ToString());
		if (!TestTrue("Valid JSON", Root.IsValid()))
		{
			return;
		}
		const TSharedPtr<FJsonObject> Properties = Root->GetArrayField(TEXT("features"))[0]->AsObject()->GetObjectField(TEXT("properties"));
		TestTrue("null", Properties->HasTypedField<EJson::Null>(TEXT("coverage_percent")));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
