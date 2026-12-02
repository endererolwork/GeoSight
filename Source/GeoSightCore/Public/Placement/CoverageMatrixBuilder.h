// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Placement/CoverageMatrix.h"

namespace GeoSight::Grid { class FAreaGrid; }
namespace GeoSight::Visibility
{
	class FMonteCarloVisibilityEstimator;
	struct FMonteCarloSettings;
}

namespace GeoSight::Placement
{
	/**
	 * Fills P[site][cell] by running the Monte Carlo visibility estimator once
	 * per candidate site. This is where the cost is (sites x cells x samples
	 * line-of-sight tests); the optimisers then only read the matrix.
	 */
	class GEOSIGHTCORE_API FCoverageMatrixBuilder
	{
	public:
		static FCoverageMatrix Build(
			const Visibility::FMonteCarloVisibilityEstimator& Estimator,
			const Grid::FAreaGrid& Area,
			TConstArrayView<FVector2D> SitesMeters,
			const Visibility::FMonteCarloSettings& Settings);
	};
}
