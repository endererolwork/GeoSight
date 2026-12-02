// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Routing/IRouteCostModel.h"

namespace GeoSight::Routing
{
	/**
	 * Distance, weighted by how exposed and how steep the step is:
	 *
	 *     cost = d * (1 + ExposureWeight * E + SlopeWeight * |slope|)
	 *
	 * with d the horizontal length, E the exposure and slope = rise / d.
	 * Steps steeper than MaxSlope are impassable. With both weights at 0 the
	 * cost is plain distance, so the route is the shortest path.
	 */
	class GEOSIGHTCORE_API FExposureRouteCostModel final : public IRouteCostModel
	{
	public:
		struct FWeights
		{
			double ExposureWeight = 10.0;
			double SlopeWeight = 2.0;
			double MaxSlope = 1.0;  // 45 degrees
		};

		explicit FExposureRouteCostModel(const FWeights& InWeights);

		virtual double StepCost(const FTerrainStep& Step) const override;
		virtual double MinimumCostPerMeter() const override { return 1.0; }

	private:
		FWeights Weights;
	};
}
