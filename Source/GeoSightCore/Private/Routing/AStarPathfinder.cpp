// Copyright (c) 2026 Ender Erol. MIT License.

#include "Routing/AStarPathfinder.h"

#include "Algo/Reverse.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace GeoSight::Routing
{
	namespace
	{
		struct FOpenEntry
		{
			double F;
			double G;
			int32 Node;
		};

		/** Min-heap on f; larger g first, then lower index, on ties. */
		struct FOpenOrder
		{
			bool operator()(const FOpenEntry& A, const FOpenEntry& B) const
			{
				if (A.F != B.F)
				{
					return A.F < B.F;
				}
				if (A.G != B.G)
				{
					return A.G > B.G;
				}
				return A.Node < B.Node;
			}
		};
	}

	FPathResult FAStarPathfinder::FindPath(const ISearchGraph& Graph, int32 Start, int32 Goal) const
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(GeoSight_AStar);

		FPathResult Result;
		const int32 NumNodes = Graph.NumNodes();
		if (Start < 0 || Start >= NumNodes || Goal < 0 || Goal >= NumNodes)
		{
			return Result;
		}

		TArray<double> BestCost;
		BestCost.Init(TNumericLimits<double>::Max(), NumNodes);
		TArray<int32> Parent;
		Parent.Init(INDEX_NONE, NumNodes);
		TArray<bool> Closed;
		Closed.Init(false, NumNodes);

		TArray<FOpenEntry> Open;
		BestCost[Start] = 0.0;
		Open.HeapPush(FOpenEntry{Graph.EstimateCost(Start, Goal), 0.0, Start}, FOpenOrder());

		while (Open.Num() > 0)
		{
			FOpenEntry Current;
			Open.HeapPop(Current, FOpenOrder(), /*bAllowShrinking*/ false);
			if (Closed[Current.Node] || Current.G > BestCost[Current.Node])
			{
				continue;  // stale entry
			}
			Closed[Current.Node] = true;
			++Result.ExpandedNodes;

			if (Current.Node == Goal)
			{
				Result.bFound = true;
				Result.Cost = Current.G;
				for (int32 Node = Goal; Node != INDEX_NONE; Node = Parent[Node])
				{
					Result.Nodes.Add(Node);
				}
				Algo::Reverse(Result.Nodes);
				return Result;
			}

			Graph.ForEachNeighbour(Current.Node, [&](int32 Neighbour, double StepCost)
			{
				if (Closed[Neighbour])
				{
					return;
				}
				const double Tentative = Current.G + StepCost;
				if (Tentative < BestCost[Neighbour])
				{
					BestCost[Neighbour] = Tentative;
					Parent[Neighbour] = Current.Node;
					Open.HeapPush(FOpenEntry{Tentative + Graph.EstimateCost(Neighbour, Goal), Tentative, Neighbour}, FOpenOrder());
				}
			});
		}

		return Result;  // Goal unreachable
	}
}
