// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/AreaOutline.h"

#include "Grid/AreaGrid.h"
#include "Terrain/IHeightField.h"

namespace GeoSight::Visualization
{
	TArray<FVector> FAreaOutline::Build(const Grid::FAreaGrid& Grid, const Terrain::IHeightField& HeightField)
	{
		const FVector2D Min = Grid.GetCellMinMeters(0);
		const double CellSize = Grid.GetCellSizeMeters();
		const int32 CellsX = Grid.GetCellsX();
		const int32 CellsY = Grid.GetCellsY();

		TArray<FVector> Points;
		Points.Reserve(2 * (CellsX + CellsY) + 1);
		const auto AddCorner = [&](int32 X, int32 Y)
		{
			const FVector2D Point = Min + FVector2D(X * CellSize, Y * CellSize);
			if (const TOptional<double> Height = HeightField.TryHeightAt(Point.X, Point.Y))
			{
				Points.Add(FVector(Point, *Height));
			}
		};

		// Counter-clockwise; each side leaves its end corner to the next one.
		for (int32 X = 0; X < CellsX; ++X) { AddCorner(X, 0); }
		for (int32 Y = 0; Y < CellsY; ++Y) { AddCorner(CellsX, Y); }
		for (int32 X = CellsX; X > 0; --X) { AddCorner(X, CellsY); }
		for (int32 Y = CellsY; Y > 0; --Y) { AddCorner(0, Y); }
		AddCorner(0, 0);
		return Points;
	}
}
