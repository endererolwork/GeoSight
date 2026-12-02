// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/HeatmapMeshBuilder.h"

#include "Grid/AreaGrid.h"
#include "Terrain/IHeightField.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visualization/ColorMap.h"

namespace GeoSight::Visualization
{
	FHeatmapMesh FHeatmapMeshBuilder::Build(
		const Grid::FAreaGrid& Grid,
		const Terrain::IHeightField& Terrain,
		TConstArrayView<Visibility::FCellVisibility> Cells,
		const IColorMap& ColorMap,
		double HoverMeters)
	{
		check(Cells.Num() == Grid.Num());

		const int32 CornersX = Grid.GetCellsX() + 1;
		const int32 CornersY = Grid.GetCellsY() + 1;
		const double CellSize = Grid.GetCellSizeMeters();
		const FVector2D GridMin = Grid.GetCellMinMeters(0);

		// Sample each lattice corner once; cells share them.
		TArray<FVector> Corners;
		Corners.Reserve(CornersX * CornersY);
		for (int32 Y = 0; Y < CornersY; ++Y)
		{
			for (int32 X = 0; X < CornersX; ++X)
			{
				const FVector2D Point = GridMin + FVector2D(X * CellSize, Y * CellSize);
				Corners.Emplace(Point.X, Point.Y, Terrain.HeightAt(Point.X, Point.Y) + HoverMeters);
			}
		}

		FHeatmapMesh Mesh;
		Mesh.VerticesMeters.Reserve(Grid.Num() * 4);
		Mesh.Normals.Reserve(Grid.Num() * 4);
		Mesh.Colors.Reserve(Grid.Num() * 4);
		Mesh.Triangles.Reserve(Grid.Num() * 6);

		for (int32 CellIndex = 0; CellIndex < Grid.Num(); ++CellIndex)
		{
			const FIntPoint Cell = Grid.ToCoordinates(CellIndex);
			const int32 First = Mesh.VerticesMeters.Num();

			// Separate vertices per cell keep every cell one solid colour.
			Mesh.VerticesMeters.Add(Corners[Cell.Y * CornersX + Cell.X]);
			Mesh.VerticesMeters.Add(Corners[Cell.Y * CornersX + Cell.X + 1]);
			Mesh.VerticesMeters.Add(Corners[(Cell.Y + 1) * CornersX + Cell.X + 1]);
			Mesh.VerticesMeters.Add(Corners[(Cell.Y + 1) * CornersX + Cell.X]);

			// One upward normal per quad (flat shading matches the flat colour).
			const FVector& V0 = Mesh.VerticesMeters[First];
			FVector Normal = FVector::CrossProduct(Mesh.VerticesMeters[First + 1] - V0, Mesh.VerticesMeters[First + 3] - V0).GetSafeNormal();
			if (Normal.Z < 0.0)
			{
				Normal = -Normal;
			}
			Mesh.Normals.Append({Normal, Normal, Normal, Normal});

			const FColor Color = ColorMap.Map(Cells[CellIndex].Probability);
			Mesh.Colors.Append({Color, Color, Color, Color});

			// Two triangles per quad. The heatmap material is two-sided, so the
			// winding only decides which side is the front face.
			Mesh.Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
		}

		return Mesh;
	}
}
