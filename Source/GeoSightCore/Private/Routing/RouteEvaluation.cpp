// Copyright (c) 2026 Ender Erol. MIT License.

#include "Routing/RouteEvaluation.h"

#include "Grid/AreaGrid.h"

namespace GeoSight::Routing
{
	FRouteEvaluation FRouteEvaluator::Evaluate(const Grid::FAreaGrid& Grid, TConstArrayView<double> CellHeightsMeters,
		TConstArrayView<double> CellExposure, TConstArrayView<int32> Path)
	{
		FRouteEvaluation Result;
		for (const int32 Cell : Path)
		{
			const FVector2D Center = Grid.GetCellCenterMeters(Cell);
			Result.PointsMeters.Add(FVector(Center.X, Center.Y, CellHeightsMeters[Cell]));
			Result.Exposure.Add(CellExposure[Cell]);
			Result.MaxExposure = FMath::Max(Result.MaxExposure, CellExposure[Cell]);
		}

		Result.DistanceAlongMeters.Init(0.0, Path.Num());
		for (int32 Index = 1; Index < Path.Num(); ++Index)
		{
			const double Segment = FVector::Distance(Result.PointsMeters[Index - 1], Result.PointsMeters[Index]);
			Result.LengthMeters += Segment;
			Result.ExposedMeters += Segment * 0.5 * (Result.Exposure[Index - 1] + Result.Exposure[Index]);
			Result.DistanceAlongMeters[Index] = Result.LengthMeters;
		}
		Result.MeanExposure = Result.LengthMeters > 0.0 ? Result.ExposedMeters / Result.LengthMeters : Result.MaxExposure;
		return Result;
	}
}
