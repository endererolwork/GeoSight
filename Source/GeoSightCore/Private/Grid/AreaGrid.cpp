// Copyright (c) 2026 Ender Erol. MIT License.

#include "Grid/AreaGrid.h"

namespace GeoSight::Grid
{
	FAreaGrid::FAreaGrid(const FVector2D& InMinCornerMeters, double InCellSizeMeters, int32 InCellsX, int32 InCellsY)
		: MinCornerMeters(InMinCornerMeters)
		, CellSizeMeters(InCellSizeMeters)
		, CellsX(InCellsX)
		, CellsY(InCellsY)
	{
		check(CellSizeMeters > 0.0);
		check(CellsX > 0 && CellsY > 0);
	}

	FAreaGrid FAreaGrid::Centered(const FVector2D& CenterMeters, double CellSizeMeters, int32 CellsX, int32 CellsY)
	{
		const FVector2D HalfExtent(0.5 * CellsX * CellSizeMeters, 0.5 * CellsY * CellSizeMeters);
		return FAreaGrid(CenterMeters - HalfExtent, CellSizeMeters, CellsX, CellsY);
	}

	FIntPoint FAreaGrid::ToCoordinates(int32 Index) const
	{
		check(IsValidIndex(Index));
		return FIntPoint(Index % CellsX, Index / CellsX);
	}

	int32 FAreaGrid::ToIndex(const FIntPoint& Coordinates) const
	{
		check(Coordinates.X >= 0 && Coordinates.X < CellsX && Coordinates.Y >= 0 && Coordinates.Y < CellsY);
		return Coordinates.Y * CellsX + Coordinates.X;
	}

	FVector2D FAreaGrid::GetCellMinMeters(int32 Index) const
	{
		const FIntPoint Coordinates = ToCoordinates(Index);
		return MinCornerMeters + FVector2D(Coordinates.X * CellSizeMeters, Coordinates.Y * CellSizeMeters);
	}

	FVector2D FAreaGrid::GetCellCenterMeters(int32 Index) const
	{
		return GetCellMinMeters(Index) + FVector2D(0.5 * CellSizeMeters);
	}
}
