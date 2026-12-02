// Copyright (c) 2026 Ender Erol. MIT License.

#include "Routing/GridRouteGraph.h"

#include "Routing/IRouteCostModel.h"
#include "Terrain/IHeightField.h"

namespace GeoSight::Routing
{
	FGridRouteGraph::FGridRouteGraph(const Grid::FAreaGrid& InGrid, TArray<double> InCellHeightsMeters, TArray<double> InCellExposure,
		const IRouteCostModel& InCostModel)
		: AreaGrid(InGrid)
		, CellHeightsMeters(MoveTemp(InCellHeightsMeters))
		, CellExposure(MoveTemp(InCellExposure))
		, CostModel(InCostModel)
	{
		check(CellHeightsMeters.Num() == AreaGrid.Num());
		check(CellExposure.Num() == AreaGrid.Num());
	}

	TArray<double> FGridRouteGraph::SampleHeights(const Grid::FAreaGrid& Grid, const Terrain::IHeightField& Terrain)
	{
		TArray<double> Heights;
		Heights.SetNumUninitialized(Grid.Num());
		for (int32 Index = 0; Index < Grid.Num(); ++Index)
		{
			const FVector2D Center = Grid.GetCellCenterMeters(Index);
			Heights[Index] = Terrain.HeightAt(Center.X, Center.Y);
		}
		return Heights;
	}

	void FGridRouteGraph::ForEachNeighbour(int32 Node, TFunctionRef<void(int32 Neighbour, double Cost)> Visit) const
	{
		const FIntPoint Cell = AreaGrid.ToCoordinates(Node);
		const double CellSize = AreaGrid.GetCellSizeMeters();

		// Fixed order (row by row) keeps the search deterministic.
		for (int32 DY = -1; DY <= 1; ++DY)
		{
			for (int32 DX = -1; DX <= 1; ++DX)
			{
				const FIntPoint Next(Cell.X + DX, Cell.Y + DY);
				if ((DX == 0 && DY == 0) || Next.X < 0 || Next.Y < 0 || Next.X >= AreaGrid.GetCellsX() || Next.Y >= AreaGrid.GetCellsY())
				{
					continue;
				}

				const int32 Neighbour = AreaGrid.ToIndex(Next);
				FTerrainStep Step;
				Step.HorizontalMeters = (DX != 0 && DY != 0) ? CellSize * UE_DOUBLE_SQRT_2 : CellSize;
				Step.RiseMeters = CellHeightsMeters[Neighbour] - CellHeightsMeters[Node];
				Step.Exposure = 0.5 * (CellExposure[Node] + CellExposure[Neighbour]);

				const double Cost = CostModel.StepCost(Step);
				if (FMath::IsFinite(Cost))
				{
					Visit(Neighbour, Cost);
				}
			}
		}
	}

	double FGridRouteGraph::EstimateCost(int32 Node, int32 Goal) const
	{
		const FIntPoint A = AreaGrid.ToCoordinates(Node);
		const FIntPoint B = AreaGrid.ToCoordinates(Goal);
		const double DX = FMath::Abs(A.X - B.X);
		const double DY = FMath::Abs(A.Y - B.Y);
		const double Octile = FMath::Max(DX, DY) + (UE_DOUBLE_SQRT_2 - 1.0) * FMath::Min(DX, DY);
		return Octile * AreaGrid.GetCellSizeMeters() * CostModel.MinimumCostPerMeter();
	}
}
