// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Routing/IPathfinder.h"

namespace GeoSight::Routing
{
	/**
	 * A* search with a binary heap and lazy deletion of stale entries.
	 * Optimal when the graph's EstimateCost never overestimates (admissible);
	 * with a zero estimate it is Dijkstra's algorithm.
	 * Ties on f are broken by larger g (deeper first), then by lower node
	 * index, so the same graph always gives the same path.
	 */
	class GEOSIGHTCORE_API FAStarPathfinder final : public IPathfinder
	{
	public:
		virtual FPathResult FindPath(const ISearchGraph& Graph, int32 Start, int32 Goal) const override;
	};
}
