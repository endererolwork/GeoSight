// Copyright (c) 2026 Ender Erol. MIT License.

#include "Terrain/TerrainReadiness.h"

#include "Grid/AreaGrid.h"
#include "Terrain/IHeightField.h"

namespace GeoSight::Terrain
{
	TOptional<TArray<double>> FTerrainReadiness::Probe(const IHeightField& HeightField, const Grid::FAreaGrid& Area, int32 ProbesPerAxis)
	{
		check(ProbesPerAxis >= 2);

		// Probe the centres of the outermost cells rather than the exact outer edge,
		// so a probe never lands on a tile seam just outside the area.
		const FVector2D First = Area.GetCellCenterMeters(0);
		const FVector2D Last = Area.GetCellCenterMeters(Area.Num() - 1);
		TArray<double> Heights;
		Heights.Reserve(ProbesPerAxis * ProbesPerAxis);
		for (int32 Y = 0; Y < ProbesPerAxis; ++Y)
		{
			for (int32 X = 0; X < ProbesPerAxis; ++X)
			{
				const FVector2D Alpha(double(X) / (ProbesPerAxis - 1), double(Y) / (ProbesPerAxis - 1));
				const FVector2D Point = First + (Last - First) * Alpha;
				const TOptional<double> Height = HeightField.TryHeightAt(Point.X, Point.Y);
				if (!Height)
				{
					return {};
				}
				Heights.Add(*Height);
			}
		}
		return Heights;
	}

	bool FTerrainReadiness::IsSettled(const TOptional<TArray<double>>& Previous, const TOptional<TArray<double>>& Current, double ToleranceMeters)
	{
		if (!Previous || !Current || Previous->Num() != Current->Num())
		{
			return false;
		}
		for (int32 Index = 0; Index < Current->Num(); ++Index)
		{
			if (FMath::Abs((*Current)[Index] - (*Previous)[Index]) > ToleranceMeters)
			{
				return false;
			}
		}
		return true;
	}
}
