// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Grid { class FAreaGrid; }
namespace GeoSight::Terrain { class IHeightField; }

namespace GeoSight::Visualization
{
	/** Border of an analysed area, draped on the terrain (one point per cell corner). */
	class GEOSIGHTCORE_API FAreaOutline
	{
	public:
		/** Closed polyline in metres: the last point repeats the first. Points on unknown terrain are left out. */
		static TArray<FVector> Build(const Grid::FAreaGrid& Grid, const Terrain::IHeightField& HeightField);
	};
}
