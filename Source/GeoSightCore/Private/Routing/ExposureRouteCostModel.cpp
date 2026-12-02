// Copyright (c) 2026 Ender Erol. MIT License.

#include "Routing/ExposureRouteCostModel.h"

#include <limits>

namespace GeoSight::Routing
{
	FExposureRouteCostModel::FExposureRouteCostModel(const FWeights& InWeights)
		: Weights(InWeights)
	{
		check(Weights.ExposureWeight >= 0.0 && Weights.SlopeWeight >= 0.0 && Weights.MaxSlope > 0.0);
	}

	double FExposureRouteCostModel::StepCost(const FTerrainStep& Step) const
	{
		if (Step.HorizontalMeters <= 0.0)
		{
			return 0.0;
		}

		const double Slope = FMath::Abs(Step.RiseMeters) / Step.HorizontalMeters;
		if (Slope > Weights.MaxSlope)
		{
			return std::numeric_limits<double>::infinity();  // impassable
		}

		const double Exposure = FMath::Clamp(Step.Exposure, 0.0, 1.0);
		return Step.HorizontalMeters * (1.0 + Weights.ExposureWeight * Exposure + Weights.SlopeWeight * Slope);
	}
}
