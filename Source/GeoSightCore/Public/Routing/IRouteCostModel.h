// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Routing
{
	/** One move between neighbouring grid cells. */
	struct FTerrainStep
	{
		double HorizontalMeters = 0.0;
		double RiseMeters = 0.0;     // signed, + uphill
		double Exposure = 0.0;       // probability of being seen along the step, in [0, 1]
	};

	/**
	 * Cost of moving along the terrain. Implementations must satisfy
	 * StepCost(Step) >= MinimumCostPerMeter() * Step.HorizontalMeters for every
	 * passable step; A* uses that bound for an admissible heuristic.
	 */
	class IRouteCostModel
	{
	public:
		virtual ~IRouteCostModel() = default;

		/** A non-finite cost (e.g. infinity) marks the step as impassable. */
		virtual double StepCost(const FTerrainStep& Step) const = 0;

		virtual double MinimumCostPerMeter() const = 0;
	};
}
