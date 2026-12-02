// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Placement/IObserverPlacementStrategy.h"

namespace GeoSight::Placement
{
	/**
	 * Tries every combination of Count sites and keeps the best one.
	 * Exact but C(n, k) evaluations, so only for small problems: it is the
	 * reference the heuristics are tested against.
	 */
	class GEOSIGHTCORE_API FExhaustivePlacementStrategy final : public IObserverPlacementStrategy
	{
	public:
		/** Refuses (checks) problems with more combinations than this. */
		static constexpr int64 MaxCombinations = 2'000'000;

		virtual FPlacementResult Place(const FCoverageObjective& Objective, int32 Count) const override;
	};
}
