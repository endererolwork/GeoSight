// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Placement
{
	class FCoverageObjective;

	struct FPlacementResult
	{
		/** Chosen candidate site indices, in the order they were picked. */
		TArray<int32> Sites;
		double Coverage = 0.0;          // F(Sites), in cell-weight units
		double CoverageFraction = 0.0;  // F(Sites) / total weight
		int32 GainEvaluations = 0;      // marginal-gain or objective evaluations, for profiling
	};

	/** Chooses up to Count observer sites that maximise an FCoverageObjective. */
	class IObserverPlacementStrategy
	{
	public:
		virtual ~IObserverPlacementStrategy() = default;

		virtual FPlacementResult Place(const FCoverageObjective& Objective, int32 Count) const = 0;
	};
}
