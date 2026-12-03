// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Visualization::Palette
{
	/**
	 * Every categorical colour of the tool in one place, so the 3D view, the
	 * Play-mode legend and the docs cannot drift apart. Scenario A is always
	 * cyan and scenario B always magenta; neither occurs in the colour maps.
	 */
	inline const FColor ScenarioA(0, 215, 255);        // cyan: towers and route of A
	inline const FColor ScenarioB(255, 40, 200);       // magenta: towers and route of B
	inline const FColor SuggestedSite(255, 150, 0);    // orange: towers placed by the optimiser
	inline const FColor LeastVisibleRoute(255, 255, 255);  // white: route planner result
	inline const FColor ShortestRoute(255, 60, 30);    // red: shortest path, for comparison
	inline const FColor AreaFrame(255, 255, 255);      // white: border of the analysed area

	// FFadedColorMap opacities (the material scales them): unseen ground and
	// "no change" cells stay see-through, the interesting cells stand out.
	inline constexpr double UnseenOpacity = 0.45;
	inline constexpr double NoChangeOpacity = 0.10;
	inline constexpr double FullOpacity = 1.0;

	/** Pieces are at most this wide, so overlays follow the terrain inside large cells. */
	inline constexpr double MaxDrapePieceMeters = 12.5;

	inline int32 SubdivisionsFor(double CellSizeMeters)
	{
		return FMath::Clamp(FMath::CeilToInt32(CellSizeMeters / MaxDrapePieceMeters), 1, 8);
	}
}
