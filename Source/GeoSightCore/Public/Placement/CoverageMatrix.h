// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Placement
{
	/**
	 * P[site][cell]: probability that an observer at a candidate site sees a
	 * target in a grid cell. Dense, row-major (one row per site).
	 */
	class GEOSIGHTCORE_API FCoverageMatrix
	{
	public:
		FCoverageMatrix(int32 InNumSites, int32 InNumCells);

		int32 NumSites() const { return NumSitesValue; }
		int32 NumCells() const { return NumCellsValue; }

		double Get(int32 Site, int32 Cell) const { return Values[Offset(Site, Cell)]; }

		/** Probabilities are clamped to [0, 1]. */
		void Set(int32 Site, int32 Cell, double Probability);

		TConstArrayView<double> GetRow(int32 Site) const;
		TArrayView<double> GetMutableRow(int32 Site);

	private:
		int32 Offset(int32 Site, int32 Cell) const;

		int32 NumSitesValue;
		int32 NumCellsValue;
		TArray<double> Values;
	};
}
