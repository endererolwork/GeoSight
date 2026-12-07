// Copyright (c) 2026 Ender Erol. MIT License.

#include "Export/GeoJsonWriter.h"

#include "Algo/Reverse.h"
#include "Grid/AreaGrid.h"

namespace GeoSight::Export
{
	namespace
	{
		/** JSON has no NaN or infinity; write null instead. */
		/** Decimals: 7 for coordinates, otherwise 4. */
		FString Number(double Value, int32 Decimals)
		{
			if (!FMath::IsFinite(Value))
			{
				return TEXT("null");
			}
			FString Text = Decimals >= 7 ? FString::Printf(TEXT("%.7f"), Value) : FString::Printf(TEXT("%.4f"), Value);
			if (Text.Contains(TEXT(".")))
			{
				// Trim trailing zeros: 41.2000 -> 41.2, 3.0000 -> 3.
				int32 End = Text.Len();
				while (End > 0 && Text[End - 1] == TEXT('0'))
				{
					--End;
				}
				if (End > 0 && Text[End - 1] == TEXT('.'))
				{
					--End;
				}
				Text.LeftInline(End);
			}
			return Text == TEXT("-0") ? TEXT("0") : Text;
		}

		FString Quoted(const FString& Text)
		{
			FString Out = TEXT("\"");
			for (const TCHAR Char : Text)
			{
				switch (Char)
				{
				case TEXT('"'): Out += TEXT("\\\""); break;
				case TEXT('\\'): Out += TEXT("\\\\"); break;
				case TEXT('\n'): Out += TEXT("\\n"); break;
				case TEXT('\r'): Out += TEXT("\\r"); break;
				case TEXT('\t'): Out += TEXT("\\t"); break;
				default:
					if (Char < 0x20)
					{
						Out += FString::Printf(TEXT("\\u%04x"), static_cast<int32>(Char));
					}
					else
					{
						Out.AppendChar(Char);
					}
				}
			}
			return Out + TEXT("\"");
		}

		/** 7 decimals of a degree is about 1 cm on the ground. */
		FString Position(const FVector2D& LongitudeLatitude)
		{
			return FString::Printf(TEXT("[%s,%s]"), *Number(LongitudeLatitude.X, 7), *Number(LongitudeLatitude.Y, 7));
		}

		FString Positions(TConstArrayView<FVector2D> Points)
		{
			TArray<FString> Parts;
			Parts.Reserve(Points.Num());
			for (const FVector2D& Point : Points)
			{
				Parts.Add(Position(Point));
			}
			return TEXT("[") + FString::Join(Parts, TEXT(",")) + TEXT("]");
		}

		/** Shoelace formula in degrees: > 0 for a counter-clockwise ring (longitude east, latitude north). */
		double SignedArea(TConstArrayView<FVector2D> Ring)
		{
			double Twice = 0.0;
			for (int32 Index = 0; Index < Ring.Num(); ++Index)
			{
				const FVector2D& A = Ring[Index];
				const FVector2D& B = Ring[(Index + 1) % Ring.Num()];
				Twice += A.X * B.Y - B.X * A.Y;
			}
			return Twice * 0.5;
		}
	}

	FGeoJsonProperties& FGeoJsonProperties::Add(const FString& Key, double Value)
	{
		Entries.Emplace(Key, Number(Value, 4));
		return *this;
	}

	FGeoJsonProperties& FGeoJsonProperties::Add(const FString& Key, int32 Value)
	{
		Entries.Emplace(Key, FString::FromInt(Value));
		return *this;
	}

	FGeoJsonProperties& FGeoJsonProperties::Add(const FString& Key, const FString& Value)
	{
		Entries.Emplace(Key, Quoted(Value));
		return *this;
	}

	FString FGeoJsonProperties::ToJson() const
	{
		TArray<FString> Parts;
		Parts.Reserve(Entries.Num());
		for (const TPair<FString, FString>& Entry : Entries)
		{
			Parts.Add(Quoted(Entry.Key) + TEXT(":") + Entry.Value);
		}
		return TEXT("{") + FString::Join(Parts, TEXT(",")) + TEXT("}");
	}

	void FGeoJsonFeatureCollection::AddPoint(const FVector2D& LongitudeLatitude, const FGeoJsonProperties& Properties)
	{
		AddFeature(FString::Printf(TEXT("{\"type\":\"Point\",\"coordinates\":%s}"), *Position(LongitudeLatitude)), Properties);
	}

	void FGeoJsonFeatureCollection::AddLineString(TConstArrayView<FVector2D> LongitudeLatitude, const FGeoJsonProperties& Properties)
	{
		if (LongitudeLatitude.Num() < 2)
		{
			return;
		}
		AddFeature(FString::Printf(TEXT("{\"type\":\"LineString\",\"coordinates\":%s}"), *Positions(LongitudeLatitude)), Properties);
	}

	void FGeoJsonFeatureCollection::AddPolygon(TConstArrayView<FVector2D> RingLongitudeLatitude, const FGeoJsonProperties& Properties)
	{
		TArray<FVector2D> Ring(RingLongitudeLatitude.GetData(), RingLongitudeLatitude.Num());
		if (Ring.Num() > 1 && Ring[0].Equals(Ring.Last(), 0.0))
		{
			Ring.Pop();  // closed again below
		}
		if (Ring.Num() < 3)
		{
			return;
		}
		if (SignedArea(Ring) < 0.0)
		{
			Algo::Reverse(Ring);
		}
		const FVector2D First = Ring[0];  // copy: Add may reallocate the array it would read from
		Ring.Add(First);
		AddFeature(FString::Printf(TEXT("{\"type\":\"Polygon\",\"coordinates\":[%s]}"), *Positions(Ring)), Properties);
	}

	void FGeoJsonFeatureCollection::AddGridCells(const Grid::FAreaGrid& Grid, FToLongitudeLatitude ToLongitudeLatitude,
		TFunctionRef<FGeoJsonProperties(int32 Cell)> PropertiesOf)
	{
		const double Size = Grid.GetCellSizeMeters();
		for (int32 Cell = 0; Cell < Grid.Num(); ++Cell)
		{
			const FVector2D Min = Grid.GetCellMinMeters(Cell);
			const FVector2D Corners[] = {
				ToLongitudeLatitude(Min),
				ToLongitudeLatitude(Min + FVector2D(Size, 0.0)),
				ToLongitudeLatitude(Min + FVector2D(Size, Size)),
				ToLongitudeLatitude(Min + FVector2D(0.0, Size)),
			};
			AddPolygon(Corners, PropertiesOf(Cell));
		}
	}

	FString FGeoJsonFeatureCollection::ToString() const
	{
		return TEXT("{\"type\":\"FeatureCollection\",\"features\":[\n") + FString::Join(Features, TEXT(",\n")) + TEXT("\n]}\n");
	}

	void FGeoJsonFeatureCollection::AddFeature(const FString& GeometryJson, const FGeoJsonProperties& Properties)
	{
		Features.Add(FString::Printf(TEXT("{\"type\":\"Feature\",\"geometry\":%s,\"properties\":%s}"), *GeometryJson, *Properties.ToJson()));
	}
}
