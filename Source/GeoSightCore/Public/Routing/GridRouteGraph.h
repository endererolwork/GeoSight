// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Grid/AreaGrid.h"
#include "Routing/IPathfinder.h"

namespace GeoSight::Terrain { class IHeightField; }

namespace GeoSight::Routing
{
	class IRouteCostModel;

	/**
	 * The area grid as a search graph: every cell is a node connected to its
	 * 8 neighbours. Edge costs come from an IRouteCostModel using the cell
	 * heights (slope) and the mean exposure of the two cells.
	 * The heuristic is the octile distance times the model's minimum cost per
	 * metre: it never overestimates and is consistent, so A* is optimal.
	 *
	 * The cost model must outlive the graph.
	 */
	class GEOSIGHTCORE_API FGridRouteGraph final : public ISearchGraph
	{
	public:
		FGridRouteGraph(const Grid::FAreaGrid& InGrid, TArray<double> InCellHeightsMeters, TArray<double> InCellExposure,
			const IRouteCostModel& InCostModel);

		/** Terrain height at every cell centre, for the constructor. */
		static TArray<double> SampleHeights(const Grid::FAreaGrid& Grid, const Terrain::IHeightField& Terrain);

		virtual int32 NumNodes() const override { return AreaGrid.Num(); }
		virtual void ForEachNeighbour(int32 Node, TFunctionRef<void(int32 Neighbour, double Cost)> Visit) const override;
		virtual double EstimateCost(int32 Node, int32 Goal) const override;

		const Grid::FAreaGrid& GetGrid() const { return AreaGrid; }
		TConstArrayView<double> GetCellHeights() const { return CellHeightsMeters; }
		TConstArrayView<double> GetCellExposure() const { return CellExposure; }

	private:
		Grid::FAreaGrid AreaGrid;
		TArray<double> CellHeightsMeters;
		TArray<double> CellExposure;
		const IRouteCostModel& CostModel;
	};
}
