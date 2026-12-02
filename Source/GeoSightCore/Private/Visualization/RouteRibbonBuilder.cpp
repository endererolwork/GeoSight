// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/RouteRibbonBuilder.h"

#include "Visualization/ColorMap.h"

namespace GeoSight::Visualization
{
	FHeatmapMesh FRouteRibbonBuilder::Build(TConstArrayView<FVector> PointsMeters, TConstArrayView<double> Values,
		const IColorMap& ColorMap, double WidthMeters, double HoverMeters)
	{
		check(PointsMeters.Num() == Values.Num());

		FHeatmapMesh Mesh;
		const FVector Lift(0.0, 0.0, HoverMeters);
		for (int32 Index = 1; Index < PointsMeters.Num(); ++Index)
		{
			const FVector& A = PointsMeters[Index - 1];
			const FVector& B = PointsMeters[Index];
			const FVector2D Direction = FVector2D(B - A).GetSafeNormal();
			if (Direction.IsZero())
			{
				continue;
			}
			const FVector Side = FVector(-Direction.Y, Direction.X, 0.0) * (WidthMeters * 0.5);

			const int32 First = Mesh.VerticesMeters.Num();
			Mesh.VerticesMeters.Append({A - Side + Lift, A + Side + Lift, B + Side + Lift, B - Side + Lift});
			const FColor ColorA = ColorMap.Map(Values[Index - 1]);
			const FColor ColorB = ColorMap.Map(Values[Index]);
			Mesh.Colors.Append({ColorA, ColorA, ColorB, ColorB});
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				Mesh.Normals.Add(FVector::UpVector);
			}
			// Same winding as the heatmap quads, so both face up with the same material.
			Mesh.Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
		}
		return Mesh;
	}
}
