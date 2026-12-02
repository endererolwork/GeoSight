// Copyright (c) 2026 Ender Erol. MIT License.

#include "Placement/CoverageMatrixBuilder.h"

#include "Grid/AreaGrid.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"

namespace GeoSight::Placement
{
	FCoverageMatrix FCoverageMatrixBuilder::Build(
		const Visibility::FMonteCarloVisibilityEstimator& Estimator,
		const Grid::FAreaGrid& Area,
		TConstArrayView<FVector2D> SitesMeters,
		const Visibility::FMonteCarloSettings& Settings)
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(GeoSight_CoverageMatrix);

		FCoverageMatrix Matrix(SitesMeters.Num(), Area.Num());
		for (int32 Site = 0; Site < SitesMeters.Num(); ++Site)
		{
			// Parallelism (if enabled) is inside the estimator, across cells.
			const TArray<Visibility::FCellVisibility> Cells = Estimator.Estimate(Area, SitesMeters[Site], Settings);
			for (int32 Cell = 0; Cell < Cells.Num(); ++Cell)
			{
				Matrix.Set(Site, Cell, Cells[Cell].Probability);
			}
		}
		return Matrix;
	}
}
