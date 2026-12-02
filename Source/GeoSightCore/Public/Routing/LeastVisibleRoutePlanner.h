// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Routing/IPathfinder.h"
#include "Routing/RouteEvaluation.h"

namespace GeoSight::Routing
{
	class FGridRouteGraph;

	struct FRoutePlan
	{
		FPathResult Path;
		FRouteEvaluation Evaluation;  // empty when no path was found
	};

	/**
	 * Least-visible route between two points: maps them to grid cells, runs
	 * the injected pathfinder on the route graph and evaluates the result.
	 * Points outside the grid give a plan with Path.bFound == false.
	 */
	class GEOSIGHTCORE_API FLeastVisibleRoutePlanner
	{
	public:
		/** Graph and pathfinder must outlive the planner. */
		FLeastVisibleRoutePlanner(const FGridRouteGraph& InGraph, const IPathfinder& InPathfinder);

		FRoutePlan Plan(const FVector2D& StartMeters, const FVector2D& GoalMeters) const;

	private:
		const FGridRouteGraph& Graph;
		const IPathfinder& Pathfinder;
	};
}
