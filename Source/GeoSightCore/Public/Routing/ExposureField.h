// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Grid { class FAreaGrid; }
namespace GeoSight::Visibility
{
	class FMonteCarloVisibilityEstimator;
	struct FMonteCarloSettings;
}

namespace GeoSight::Routing
{
	/**
	 * Per-cell exposure: the probability that at least one of the observers
	 * sees a target in the cell, from the Monte Carlo visibility estimator.
	 * Reuses the placement coverage objective with every observer chosen.
	 */
	class GEOSIGHTCORE_API FExposureField
	{
	public:
		static TArray<double> FromObservers(
			const Visibility::FMonteCarloVisibilityEstimator& Estimator,
			const Grid::FAreaGrid& Grid,
			TConstArrayView<FVector2D> ObserversMeters,
			const Visibility::FMonteCarloSettings& Settings);
	};
}
