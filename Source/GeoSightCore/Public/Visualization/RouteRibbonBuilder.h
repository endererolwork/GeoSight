// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visualization/HeatmapMeshBuilder.h"

namespace GeoSight::Visualization
{
	class IColorMap;

	/**
	 * A ribbon along a polyline with mitred joints, lifted by HoverMeters.
	 * Uses the same renderer-agnostic mesh type as the heatmap.
	 */
	class GEOSIGHTCORE_API FRouteRibbonBuilder
	{
	public:
		/** One flat quad per segment, level across, coloured per point (e.g. by exposure). */
		static FHeatmapMesh Build(TConstArrayView<FVector> PointsMeters, TConstArrayView<double> Values,
			const IColorMap& ColorMap, double WidthMeters, double HoverMeters);

		/**
		 * One colour, laid on the terrain: segments are split into pieces of at most MaxStepMeters and
		 * both edges follow the height field, so the line neither cuts through bumps nor sinks into slopes.
		 * Where the terrain is unknown, the straight line between the points is kept.
		 */
		static FHeatmapMesh BuildDraped(TConstArrayView<FVector> PointsMeters, const Terrain::IHeightField& HeightField,
			const FColor& Color, double WidthMeters, double HoverMeters, double MaxStepMeters = 10.0);
	};
}
