// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visualization/HeatmapMeshBuilder.h"

namespace GeoSight::Visualization
{
	/**
	 * Observation tower: four braced legs, a platform with a railing, a cabin
	 * with a window band, a roof and an antenna. The real tower is 14.5 m tall
	 * with the observer's eyes at 10 m (the default observer height of the
	 * visibility model); Scale enlarges it so it can be found from a distance.
	 */
	class GEOSIGHTCORE_API FTowerMeshBuilder
	{
	public:
		static constexpr double EyeHeightMeters = 10.0;
		static constexpr double HeightMeters = 14.5;

		/** Appends one tower standing on GroundMeters; the cabin and platform take the accent colour. */
		static void Append(FHeatmapMesh& Mesh, const FVector& GroundMeters, const FColor& Accent, double Scale = 1.0);
	};
}
