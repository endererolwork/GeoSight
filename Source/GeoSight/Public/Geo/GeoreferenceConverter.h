// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

class ACesiumGeoreference;
class UObject;
class UWorld;

namespace GeoSight::Geo
{
	/** Longitude/latitude <-> world XY in metres, through the level's ACesiumGeoreference. */
	class GEOSIGHT_API FGeoreferenceConverter
	{
	public:
		/** Unset if the level has no georeference (see FindLevelGeoreference). */
		static TOptional<FGeoreferenceConverter> ForWorldOf(const UObject& WorldContext);

		/**
		 * The georeference already in the world: the one tagged as Cesium's default, else the first one.
		 * Never spawns one. ACesiumGeoreference::GetDefaultGeoreference spawns a new georeference at
		 * Cesium's default origin (Denver) when none is tagged, which silently moves anchored actors
		 * thousands of kilometres away.
		 */
		static ACesiumGeoreference* FindLevelGeoreference(const UWorld* World);

		/** X = longitude, Y = latitude (degrees) -> world X, Y in metres (Unreal cm / 100). */
		FVector2D ToWorldMeters(const FVector2D& LongitudeLatitude) const;

		/** World position in metres (Unreal cm / 100) -> X = longitude, Y = latitude (degrees, WGS84). */
		FVector2D ToLongitudeLatitude(const FVector& WorldMeters) const;

	private:
		explicit FGeoreferenceConverter(const ACesiumGeoreference& InGeoreference) : Georeference(&InGeoreference) {}

		const ACesiumGeoreference* Georeference;
	};
}
