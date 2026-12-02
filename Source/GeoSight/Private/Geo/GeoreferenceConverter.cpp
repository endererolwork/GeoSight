// Copyright (c) 2026 Ender Erol. MIT License.

#include "Geo/GeoreferenceConverter.h"

#include "CesiumGeoreference.h"

namespace GeoSight::Geo
{
	namespace
	{
		constexpr double CentimetersPerMeter = 100.0;
	}

	TOptional<FGeoreferenceConverter> FGeoreferenceConverter::ForWorldOf(const UObject& WorldContext)
	{
		const ACesiumGeoreference* Georeference = ACesiumGeoreference::GetDefaultGeoreference(&WorldContext);
		if (!Georeference)
		{
			return {};
		}
		return FGeoreferenceConverter(*Georeference);
	}

	FVector2D FGeoreferenceConverter::ToWorldMeters(const FVector2D& LongitudeLatitude) const
	{
		const FVector Unreal = Georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(LongitudeLatitude, 0.0));
		return FVector2D(Unreal) / CentimetersPerMeter;
	}
}
