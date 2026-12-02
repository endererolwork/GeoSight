// Copyright (c) 2026 Ender Erol. MIT License.

#include "Placement/CoverageMatrix.h"

namespace GeoSight::Placement
{
	FCoverageMatrix::FCoverageMatrix(int32 InNumSites, int32 InNumCells)
		: NumSitesValue(InNumSites)
		, NumCellsValue(InNumCells)
	{
		check(InNumSites >= 0 && InNumCells >= 0);
		Values.SetNumZeroed(InNumSites * InNumCells);
	}

	void FCoverageMatrix::Set(int32 Site, int32 Cell, double Probability)
	{
		Values[Offset(Site, Cell)] = FMath::Clamp(Probability, 0.0, 1.0);
	}

	TConstArrayView<double> FCoverageMatrix::GetRow(int32 Site) const
	{
		return TConstArrayView<double>(Values.GetData() + Offset(Site, 0), NumCellsValue);
	}

	TArrayView<double> FCoverageMatrix::GetMutableRow(int32 Site)
	{
		return TArrayView<double>(Values.GetData() + Offset(Site, 0), NumCellsValue);
	}

	int32 FCoverageMatrix::Offset(int32 Site, int32 Cell) const
	{
		checkSlow(Site >= 0 && Site < NumSitesValue && Cell >= 0 && Cell <= NumCellsValue);
		return Site * NumCellsValue + Cell;
	}
}
