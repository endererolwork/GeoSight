// Copyright (c) 2026 Ender Erol. MIT License.

#include "Routing/ExposureField.h"

#include "Grid/AreaGrid.h"
#include "Placement/CoverageMatrixBuilder.h"
#include "Placement/CoverageObjective.h"

namespace GeoSight::Routing
{
	TArray<double> FExposureField::FromObservers(
		const Visibility::FMonteCarloVisibilityEstimator& Estimator,
		const Grid::FAreaGrid& Grid,
		TConstArrayView<FVector2D> ObserversMeters,
		const Visibility::FMonteCarloSettings& Settings)
	{
		const Placement::FCoverageMatrix Matrix = Placement::FCoverageMatrixBuilder::Build(Estimator, Grid, ObserversMeters, Settings);
		const Placement::FCoverageObjective Objective(Matrix);

		TArray<int32> All;
		for (int32 Observer = 0; Observer < ObserversMeters.Num(); ++Observer)
		{
			All.Add(Observer);
		}
		return Objective.CombinedProbability(All);
	}
}
