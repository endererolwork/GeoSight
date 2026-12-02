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
		const FTransform& ComponentTransform = Target.GetComponentTransform();

		TArray<FVector> LocalVertices;
		LocalVertices.Reserve(Mesh.VerticesMeters.Num());
		for (const FVector& Vertex : Mesh.VerticesMeters)
		{
			LocalVertices.Add(ComponentTransform.InverseTransformPosition(Vertex * CentimetersPerMeter));
		}

		TArray<FVector> LocalNormals;
		LocalNormals.Reserve(Mesh.Normals.Num());
		for (const FVector& Normal : Mesh.Normals)
		{
			LocalNormals.Add(ComponentTransform.InverseTransformVectorNoScale(Normal));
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
