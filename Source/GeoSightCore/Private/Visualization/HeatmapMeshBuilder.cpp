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
		double HoverMeters,
		int32 Subdivisions)
	{
		check(Cells.Num() == Grid.Num());
		check(Subdivisions >= 1);

		const int32 CornersX = Grid.GetCellsX() * Subdivisions + 1;
		const int32 CornersY = Grid.GetCellsY() * Subdivisions + 1;
		const double PieceSize = Grid.GetCellSizeMeters() / Subdivisions;
		const FVector2D GridMin = Grid.GetCellMinMeters(0);

		// Sample each lattice corner once; pieces share them.
		TArray<TOptional<FVector>> Corners;
		Corners.Reserve(CornersX * CornersY);
		for (int32 Y = 0; Y < CornersY; ++Y)
		{
			for (int32 X = 0; X < CornersX; ++X)
			{
				const FVector2D Point = GridMin + FVector2D(X * PieceSize, Y * PieceSize);
				const TOptional<double> Height = Terrain.TryHeightAt(Point.X, Point.Y);
				Corners.Add(Height ? TOptional<FVector>(FVector(Point.X, Point.Y, *Height + HoverMeters)) : TOptional<FVector>());
			}
		}

		const int32 Quads = Grid.Num() * Subdivisions * Subdivisions;
		FHeatmapMesh Mesh;
		Mesh.VerticesMeters.Reserve(Quads * 4);
		Mesh.Normals.Reserve(Quads * 4);
		Mesh.Colors.Reserve(Quads * 4);
		Mesh.Triangles.Reserve(Quads * 6);

		for (int32 CellIndex = 0; CellIndex < Grid.Num(); ++CellIndex)
		{
			const FIntPoint Cell = Grid.ToCoordinates(CellIndex);
			const FColor Color = ColorMap.Map(Cells[CellIndex].Probability);

			const auto CornerAt = [&](int32 OffsetX, int32 OffsetY) -> const TOptional<FVector>&
			{
				return Corners[(Cell.Y * Subdivisions + OffsetY) * CornersX + Cell.X * Subdivisions + OffsetX];
			};
			const auto IsKnown = [&]()
			{
				for (int32 Y = 0; Y <= Subdivisions; ++Y)
				{
					for (int32 X = 0; X <= Subdivisions; ++X)
					{
						if (!CornerAt(X, Y).IsSet())
						{
							return false;
						}
					}
				}
				return true;
			};
			if (!IsKnown())
			{
				continue;  // terrain unknown here: a fallback height would draw a wall
			}

			for (int32 Y = 0; Y < Subdivisions; ++Y)
			{
				for (int32 X = 0; X < Subdivisions; ++X)
				{
					// Separate vertices per piece keep every cell one solid colour.
					const int32 First = Mesh.VerticesMeters.Num();
					Mesh.VerticesMeters.Append({
						CornerAt(X, Y).GetValue(), CornerAt(X + 1, Y).GetValue(),
						CornerAt(X + 1, Y + 1).GetValue(), CornerAt(X, Y + 1).GetValue()});

					// One upward normal per quad (flat shading matches the flat colour).
					const FVector& V0 = Mesh.VerticesMeters[First];
					FVector Normal = FVector::CrossProduct(Mesh.VerticesMeters[First + 1] - V0, Mesh.VerticesMeters[First + 3] - V0).GetSafeNormal();
					if (Normal.Z < 0.0)
					{
						Normal = -Normal;
					}
					Mesh.Normals.Append({Normal, Normal, Normal, Normal});
					Mesh.Colors.Append({Color, Color, Color, Color});

					// Two triangles per quad. The heatmap material is two-sided, so the
					// winding only decides which side is the front face.
					Mesh.Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
				}
			}
		}
		return Mesh;
	}
}
