// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Grid { class FAreaGrid; }

namespace GeoSight::Routing
{
	/** How long and how exposed a route is, with a per-point profile. */
	struct FRouteEvaluation
	{
		TArray<FVector> PointsMeters;        // cell centres on the terrain
		TArray<double> DistanceAlongMeters;  // cumulative 3D distance at each point
		TArray<double> Exposure;             // probability of being seen at each point

		double LengthMeters = 0.0;
		/** Integral of exposure over distance: metres walked in sight (expected). */
		double ExposedMeters = 0.0;
		double MaxExposure = 0.0;
		/** ExposedMeters / LengthMeters. */
		double MeanExposure = 0.0;
	};

	class GEOSIGHTCORE_API FRouteEvaluator
	{
	public:
		/** Path = cell indices of Grid; exposure is taken as linear along each segment. */
		static FRouteEvaluation Evaluate(const Grid::FAreaGrid& Grid, TConstArrayView<double> CellHeightsMeters,
			TConstArrayView<double> CellExposure, TConstArrayView<int32> Path);
	};
}
