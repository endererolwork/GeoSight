// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Grid
{
	/**
	 * Regular axis-aligned grid over the area of interest, in metres.
	 * Cells are indexed row-major: Index = Y * CellsX + X.
	 */
	class GEOSIGHTCORE_API FAreaGrid
	{
	public:
		/** Grid whose minimum corner is MinCornerMeters. */
		FAreaGrid(const FVector2D& InMinCornerMeters, double InCellSizeMeters, int32 InCellsX, int32 InCellsY);

		/** Grid of CellsX x CellsY cells centred on CenterMeters. */
		static FAreaGrid Centered(const FVector2D& CenterMeters, double CellSizeMeters, int32 CellsX, int32 CellsY);

		int32 GetCellsX() const { return CellsX; }
		int32 GetCellsY() const { return CellsY; }
		int32 Num() const { return CellsX * CellsY; }
		double GetCellSizeMeters() const { return CellSizeMeters; }

		FIntPoint ToCoordinates(int32 Index) const;
		int32 ToIndex(const FIntPoint& Coordinates) const;
		bool IsValidIndex(int32 Index) const { return Index >= 0 && Index < Num(); }

		FVector2D GetCellMinMeters(int32 Index) const;
		FVector2D GetCellCenterMeters(int32 Index) const;

		/** Index of the cell containing PointMeters, or INDEX_NONE outside the grid. */
		int32 FindCell(const FVector2D& PointMeters) const;

	private:
		FVector2D MinCornerMeters;
		double CellSizeMeters;
		int32 CellsX;
		int32 CellsY;
	};
}
