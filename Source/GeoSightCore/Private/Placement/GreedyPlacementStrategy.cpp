// Copyright (c) 2026 Ender Erol. MIT License.

#include "Placement/GreedyPlacementStrategy.h"

#include "Placement/CoverageObjective.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace GeoSight::Placement
{
	namespace
	{
		/** Heap entry: a site's gain as of the round it was last evaluated in. */
		struct FLazyEntry
		{
			double Gain;
			int32 Site;
			int32 Round;
		};

		/** Max-heap order on gain, lower site index first on ties. */
		struct FLazyOrder
		{
			bool operator()(const FLazyEntry& A, const FLazyEntry& B) const
			{
				return A.Gain != B.Gain ? A.Gain > B.Gain : A.Site < B.Site;
			}
		};

		void Finish(const FCoverageObjective& Objective, FPlacementResult& Result)
		{
			Result.Coverage = Objective.Evaluate(Result.Sites);
			Result.CoverageFraction = Objective.EvaluateFraction(Result.Sites);
		}
	}

	FPlacementResult FGreedyPlacementStrategy::Place(const FCoverageObjective& Objective, int32 Count) const
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(GeoSight_GreedyPlacement);
		const int32 Clamped = FMath::Clamp(Count, 0, Objective.NumSites());
		return bLazy ? PlaceLazy(Objective, Clamped) : PlacePlain(Objective, Clamped);
	}

	FPlacementResult FGreedyPlacementStrategy::PlacePlain(const FCoverageObjective& Objective, int32 Count) const
	{
		FPlacementResult Result;
		TArray<double> Miss = Objective.MakeEmptyMissProbability();
		TArray<bool> Chosen;
		Chosen.Init(false, Objective.NumSites());

		for (int32 Round = 0; Round < Count; ++Round)
		{
			int32 BestSite = INDEX_NONE;
			double BestGain = -1.0;
			for (int32 Site = 0; Site < Objective.NumSites(); ++Site)
			{
				if (Chosen[Site])
				{
					continue;
				}
				const double Gain = Objective.MarginalGain(Site, Miss);
				++Result.GainEvaluations;
				if (Gain > BestGain)  // strict: the lower index wins ties
				{
					BestGain = Gain;
					BestSite = Site;
				}
			}

			Chosen[BestSite] = true;
			Objective.Include(BestSite, Miss);
			Result.Sites.Add(BestSite);
		}

		Finish(Objective, Result);
		return Result;
	}

	FPlacementResult FGreedyPlacementStrategy::PlaceLazy(const FCoverageObjective& Objective, int32 Count) const
	{
		FPlacementResult Result;
		TArray<double> Miss = Objective.MakeEmptyMissProbability();

		TArray<FLazyEntry> Heap;
		Heap.Reserve(Objective.NumSites());
		for (int32 Site = 0; Site < Objective.NumSites(); ++Site)
		{
			Heap.Add(FLazyEntry{Objective.MarginalGain(Site, Miss), Site, 0});
			++Result.GainEvaluations;
		}
		Heap.Heapify(FLazyOrder());

		for (int32 Round = 0; Round < Count; ++Round)
		{
			while (true)
			{
				FLazyEntry Top;
				Heap.HeapPop(Top, FLazyOrder(), /*bAllowShrinking*/ false);
				if (Top.Round == Round)
				{
					Objective.Include(Top.Site, Miss);
					Result.Sites.Add(Top.Site);
					break;
				}

				Top.Gain = Objective.MarginalGain(Top.Site, Miss);
				Top.Round = Round;
				++Result.GainEvaluations;
				Heap.HeapPush(Top, FLazyOrder());
			}
		}

		Finish(Objective, Result);
		return Result;
	}
}
