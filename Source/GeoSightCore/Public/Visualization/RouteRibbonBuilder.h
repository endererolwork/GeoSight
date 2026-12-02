// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visualization/HeatmapMeshBuilder.h"

namespace GeoSight::Visualization
{
	class IColorMap;

	/**
	 * A flat ribbon along a polyline (one quad per segment, horizontal width),
	 * lifted by HoverMeters and coloured per point, e.g. by exposure.
	 * Uses the same renderer-agnostic mesh type as the heatmap.
	 */
	class GEOSIGHTCORE_API FRouteRibbonBuilder
	{
	public:
		static FHeatmapMesh Build(TConstArrayView<FVector> PointsMeters, TConstArrayView<double> Values,
			const IColorMap& ColorMap, double WidthMeters, double HoverMeters);
	};
}
