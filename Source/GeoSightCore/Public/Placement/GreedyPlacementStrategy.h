// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Placement/IObserverPlacementStrategy.h"

namespace GeoSight::Placement
{
	/**
	 * Greedy maximum coverage: repeatedly add the site with the largest
	 * marginal gain. For a monotone submodular objective the result is at
	 * least (1 - 1/e) ~ 63 % of the optimum.
	 *
	 * Lazy mode (CELF, Leskovec et al. 2007) keeps stale gains in a max-heap:
	 * by submodularity a stale gain is an upper bound, so a site whose
	 * refreshed gain still tops the heap is the true best. It picks exactly
	 * the same sites as the plain loop with far fewer gain evaluations.
	 * Ties are broken by the lower site index, so results are deterministic.
	 */
	class GEOSIGHTCORE_API FGreedyPlacementStrategy final : public IObserverPlacementStrategy
	{
	public:
		explicit FGreedyPlacementStrategy(bool bInLazy = true) : bLazy(bInLazy) {}

		virtual FPlacementResult Place(const FCoverageObjective& Objective, int32 Count) const override;

	private:
		FPlacementResult PlacePlain(const FCoverageObjective& Objective, int32 Count) const;
		FPlacementResult PlaceLazy(const FCoverageObjective& Objective, int32 Count) const;

		bool bLazy;
	};
}
