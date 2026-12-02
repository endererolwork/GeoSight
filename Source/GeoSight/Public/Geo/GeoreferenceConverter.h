// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

class ACesiumGeoreference;
class UObject;

namespace GeoSight::Geo
{
	/** Longitude/latitude <-> world XY in metres, through the level's ACesiumGeoreference. */
	class GEOSIGHT_API FGeoreferenceConverter
	{
	public:
		/** Unset if the level has no georeference. */
		static TOptional<FGeoreferenceConverter> ForWorldOf(const UObject& WorldContext);

		/** X = longitude, Y = latitude (degrees) -> world X, Y in metres (Unreal cm / 100). */
		FVector2D ToWorldMeters(const FVector2D& LongitudeLatitude) const;

	private:
		explicit FGeoreferenceConverter(const ACesiumGeoreference& InGeoreference) : Georeference(&InGeoreference) {}

		const ACesiumGeoreference* Georeference;
	};
}
