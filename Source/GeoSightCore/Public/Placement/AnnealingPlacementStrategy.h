// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Placement/IObserverPlacementStrategy.h"

namespace GeoSight::Placement
{
	/**
	 * Refines another strategy's answer with simulated annealing (decorator).
	 *
	 * A move swaps one chosen site for an unchosen one. Better moves are always
	 * accepted, worse ones with probability exp(delta / T), where the
	 * temperature T cools geometrically. The best set seen is returned, so the
	 * result is never worse than the initial strategy's. Seeded: the same
	 * settings give the same sites.
	 */
	class GEOSIGHTCORE_API FAnnealingPlacementStrategy final : public IObserverPlacementStrategy
	{
	public:
		struct FSettings
		{
			int32 Iterations = 2000;
			/** Starting temperature as a fraction of the initial coverage. */
			double InitialTemperatureFraction = 0.02;
			/** Final temperature = initial * this. */
			double FinalTemperatureRatio = 1e-3;
			int32 Seed = 1;
		};

		/** Initial must outlive this strategy. */
		FAnnealingPlacementStrategy(const IObserverPlacementStrategy& InInitial, const FSettings& InSettings);

		virtual FPlacementResult Place(const FCoverageObjective& Objective, int32 Count) const override;

	private:
		const IObserverPlacementStrategy& Initial;
		FSettings Settings;
	};
}
