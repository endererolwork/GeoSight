// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Grid { class FAreaGrid; }
namespace GeoSight::Terrain { class IHeightField; }
namespace GeoSight::Visibility { struct FCellVisibility; }

namespace GeoSight::Visualization
{
	class IColorMap;

	/** Renderer-agnostic triangle mesh, in metres. */
	struct FHeatmapMesh
	{
		TArray<FVector> VerticesMeters;
		TArray<FVector> Normals;  // unit, upward-facing
		TArray<int32> Triangles;
		TArray<FColor> Colors;
	};

	/**
	 * Builds a terrain-draped heatmap: one flat-coloured quad per grid cell
	 * whose corners follow the height field, lifted by HoverMeters to avoid
	 * z-fighting with the terrain. Corner heights are shared between
	 * neighbouring cells, so the surface has no cracks. A cell with a corner
	 * where the terrain is unknown (IHeightField::TryHeightAt unset) is left
	 * out instead of being drawn at a made-up height.
	 *
	 * Subdivisions > 1 splits every cell into that many pieces per axis (all in
	 * the cell's colour), so large cells follow ridges and gullies inside them.
	 */
	class GEOSIGHTCORE_API FHeatmapMeshBuilder
	{
	public:
		static FHeatmapMesh Build(
			const Grid::FAreaGrid& Grid,
			const Terrain::IHeightField& Terrain,
			TConstArrayView<Visibility::FCellVisibility> Cells,
			const IColorMap& ColorMap,
			double HoverMeters,
			int32 Subdivisions = 1);
	};
}
