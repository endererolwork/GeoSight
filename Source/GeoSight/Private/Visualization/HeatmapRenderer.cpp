// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/HeatmapRenderer.h"

#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Visualization/HeatmapMeshBuilder.h"

namespace GeoSight::Visualization
{
	namespace
	{
		constexpr double CentimetersPerMeter = 100.0;
	}

	void FHeatmapRenderer::Apply(UProceduralMeshComponent& Target, const FHeatmapMesh& Mesh, UMaterialInterface* Material)
	{
		Upload(Target, Mesh, Target.GetComponentTransform(), Material);
	}

	void FHeatmapRenderer::ApplyLocal(UProceduralMeshComponent& Target, const FHeatmapMesh& Mesh, UMaterialInterface* Material)
	{
		Upload(Target, Mesh, FTransform::Identity, Material);
	}

	void FHeatmapRenderer::Upload(UProceduralMeshComponent& Target, const FHeatmapMesh& Mesh, const FTransform& MeshToLocal, UMaterialInterface* Material)
	{
		TArray<FVector> LocalVertices;
		LocalVertices.Reserve(Mesh.VerticesMeters.Num());
		for (const FVector& Vertex : Mesh.VerticesMeters)
		{
			LocalVertices.Add(MeshToLocal.InverseTransformPosition(Vertex * CentimetersPerMeter));
		}

		TArray<FVector> LocalNormals;
		LocalNormals.Reserve(Mesh.Normals.Num());
		for (const FVector& Normal : Mesh.Normals)
		{
			LocalNormals.Add(MeshToLocal.InverseTransformVectorNoScale(Normal));
		}

		Target.ClearAllMeshSections();
		const TArray<FVector2D> NoUVs;
		const TArray<FProcMeshTangent> NoTangents;
		Target.CreateMeshSection(0, LocalVertices, Mesh.Triangles, LocalNormals, NoUVs, Mesh.Colors, NoTangents, /*bCreateCollision*/ false);
		if (Material)
		{
			Target.SetMaterial(0, Material);
		}
	}
}
