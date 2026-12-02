// Copyright (c) 2026 Ender Erol. MIT License.

#include "Placement/AnnealingPlacementStrategy.h"

#include "Math/RandomStream.h"
#include "Placement/CoverageObjective.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace GeoSight::Placement
{
	FAnnealingPlacementStrategy::FAnnealingPlacementStrategy(const IObserverPlacementStrategy& InInitial, const FSettings& InSettings)
		: Initial(InInitial)
		, Settings(InSettings)
	{
	}

	FPlacementResult FAnnealingPlacementStrategy::Place(const FCoverageObjective& Objective, int32 Count) const
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(GeoSight_AnnealingPlacement);

		FPlacementResult Best = Initial.Place(Objective, Count);
		const int32 NumChosen = Best.Sites.Num();
		const int32 NumUnchosen = Objective.NumSites() - NumChosen;
		if (NumChosen == 0 || NumUnchosen == 0 || Settings.Iterations <= 0)
		{
			return Best;  // no swap is possible
		}

		TArray<int32> Current = Best.Sites;
		TArray<int32> Others;
		for (int32 Site = 0; Site < Objective.NumSites(); ++Site)
		{
			if (!Current.Contains(Site))
			{
				Others.Add(Site);
			}
		}

		FRandomStream Random(Settings.Seed);
		double CurrentCoverage = Best.Coverage;
		const double StartTemperature = FMath::Max(Settings.InitialTemperatureFraction * Best.Coverage, UE_DOUBLE_SMALL_NUMBER);
		const double Cooling = FMath::Pow(FMath::Clamp(Settings.FinalTemperatureRatio, 1e-12, 1.0), 1.0 / Settings.Iterations);
		double Temperature = StartTemperature;

		for (int32 Iteration = 0; Iteration < Settings.Iterations; ++Iteration, Temperature *= Cooling)
		{
			const int32 OutSlot = Random.RandRange(0, NumChosen - 1);
			const int32 InSlot = Random.RandRange(0, NumUnchosen - 1);
			Swap(Current[OutSlot], Others[InSlot]);

			const double Candidate = Objective.Evaluate(Current);
			++Best.GainEvaluations;
			const double Delta = Candidate - CurrentCoverage;
			const double Roll = Random.GetFraction();  // always drawn: keeps the stream aligned

			if (Delta >= 0.0 || Roll < FMath::Exp(Delta / Temperature))
			{
				CurrentCoverage = Candidate;
				if (Candidate > Best.Coverage)
				{
					Best.Sites = Current;
					Best.Coverage = Candidate;
				}
			}
			else
			{
				Swap(Current[OutSlot], Others[InSlot]);  // undo
			}
		}

		Best.CoverageFraction = Objective.EvaluateFraction(Best.Sites);
		return Best;
	}
}
