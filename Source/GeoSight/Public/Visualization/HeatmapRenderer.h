// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UProceduralMeshComponent;

namespace GeoSight::Visualization
{
	struct FHeatmapMesh;

	/** Uploads a core FHeatmapMesh (world metres) to a procedural mesh component (local centimetres). */
	class GEOSIGHT_API FHeatmapRenderer
	{
	public:
		static void Apply(UProceduralMeshComponent& Target, const FHeatmapMesh& Mesh, UMaterialInterface* Material);
	};
}
