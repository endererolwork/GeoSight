// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Routing
{
	/** A weighted directed graph with an optional distance estimate, for path search. */
	class ISearchGraph
	{
	public:
		virtual ~ISearchGraph() = default;

		virtual int32 NumNodes() const = 0;

		/** Calls Visit(Neighbour, Cost) for every passable edge out of Node (finite, non-negative cost). */
		virtual void ForEachNeighbour(int32 Node, TFunctionRef<void(int32 Neighbour, double Cost)> Visit) const = 0;

		/** Lower bound of the cost from Node to Goal (0 is always admissible). */
		virtual double EstimateCost(int32 Node, int32 Goal) const = 0;
	};

	struct FPathResult
	{
		bool bFound = false;
		TArray<int32> Nodes;     // Start..Goal inclusive, empty when not found
		double Cost = 0.0;
		int32 ExpandedNodes = 0; // for profiling
	};

	/** Finds a least-cost path in an ISearchGraph. */
	class IPathfinder
	{
	public:
		virtual ~IPathfinder() = default;

		virtual FPathResult FindPath(const ISearchGraph& Graph, int32 Start, int32 Goal) const = 0;
	};
}
