// Copyright (c) 2026 Ender Erol. MIT License.

#include "Placement/ExhaustivePlacementStrategy.h"

#include "Placement/CoverageObjective.h"

namespace GeoSight::Placement
{
	namespace
	{
		int64 Binomial(int32 N, int32 K)
		{
			int64 Value = 1;
			for (int32 I = 1; I <= K; ++I)
			{
				Value = Value * (N - K + I) / I;
			}
			return Value;
		}
	}

	FPlacementResult FExhaustivePlacementStrategy::Place(const FCoverageObjective& Objective, int32 Count) const
	{
		const int32 NumSites = Objective.NumSites();
		const int32 K = FMath::Clamp(Count, 0, NumSites);
		checkf(Binomial(NumSites, K) <= MaxCombinations, TEXT("C(%d, %d) is too large for exhaustive search"), NumSites, K);

		FPlacementResult Best;
		Best.Coverage = -1.0;

		// Lexicographic walk over K-subsets: 0..K-1, then advance the rightmost index that can move.
		TArray<int32> Subset;
		for (int32 I = 0; I < K; ++I)
		{
			Subset.Add(I);
		}

		int32 Evaluations = 0;
		while (true)
		{
			const double Coverage = Objective.Evaluate(Subset);
			++Evaluations;
			if (Coverage > Best.Coverage)
			{
				Best.Sites = Subset;
				Best.Coverage = Coverage;
			}

			int32 Position = K - 1;
			while (Position >= 0 && Subset[Position] == NumSites - K + Position)
			{
				--Position;
			}
			if (Position < 0)
			{
				break;
			}
			++Subset[Position];
			for (int32 Next = Position + 1; Next < K; ++Next)
			{
				Subset[Next] = Subset[Next - 1] + 1;
			}
		}

		Best.CoverageFraction = Objective.EvaluateFraction(Best.Sites);
		Best.GainEvaluations = Evaluations;
		return Best;
	}
}
