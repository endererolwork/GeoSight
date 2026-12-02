// Copyright (c) 2026 Ender Erol. MIT License.

#include "Routing/LeastVisibleRoutePlanner.h"

#include "Routing/GridRouteGraph.h"

namespace GeoSight::Routing
{
	FLeastVisibleRoutePlanner::FLeastVisibleRoutePlanner(const FGridRouteGraph& InGraph, const IPathfinder& InPathfinder)
		: Graph(InGraph)
		, Pathfinder(InPathfinder)
	{
	}

	FRoutePlan FLeastVisibleRoutePlanner::Plan(const FVector2D& StartMeters, const FVector2D& GoalMeters) const
	{
		FRoutePlan Result;
		const int32 Start = Graph.GetGrid().FindCell(StartMeters);
		const int32 Goal = Graph.GetGrid().FindCell(GoalMeters);
		if (Start == INDEX_NONE || Goal == INDEX_NONE)
		{
			return Result;
		}

		Result.Path = Pathfinder.FindPath(Graph, Start, Goal);
		if (Result.Path.bFound)
		{
			Result.Evaluation = FRouteEvaluator::Evaluate(Graph.GetGrid(), Graph.GetCellHeights(), Graph.GetCellExposure(), Result.Path.Nodes);
		}
		return Result;
	}
}
