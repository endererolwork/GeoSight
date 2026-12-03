// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UProceduralMeshComponent;

namespace GeoSight::Visualization
{
	struct FHeatmapMesh;

	/** Uploads a core FHeatmapMesh (metres) to a procedural mesh component (local centimetres). */
	class GEOSIGHT_API FHeatmapRenderer
	{
	public:
		/** Mesh vertices are world positions. */
		static void Apply(UProceduralMeshComponent& Target, const FHeatmapMesh& Mesh, UMaterialInterface* Material);

		/** Mesh vertices are relative to the component. */
		static void ApplyLocal(UProceduralMeshComponent& Target, const FHeatmapMesh& Mesh, UMaterialInterface* Material);

	private:
		static void Upload(UProceduralMeshComponent& Target, const FHeatmapMesh& Mesh, const FTransform& MeshToLocal, UMaterialInterface* Material);
	};
}
