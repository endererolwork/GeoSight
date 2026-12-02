// Copyright (c) 2026 Ender Erol. MIT License.

#include "Scenario/VisibilityRowCache.h"

namespace GeoSight::Scenario
{
	FVisibilityRowCache::FVisibilityRowCache(const Visibility::FMonteCarloVisibilityEstimator& InEstimator, const Grid::FAreaGrid& InGrid,
		const Visibility::FMonteCarloSettings& InSettings)
		: Estimator(InEstimator)
		, AreaGrid(InGrid)
		, Settings(InSettings)
	{
	}

	const TArray<double>& FVisibilityRowCache::GetRow(const FVector2D& ObserverMeters)
	{
		if (const TArray<double>* Cached = Rows.Find(ObserverMeters))
		{
			return *Cached;
		}

		TArray<double> Row;
		Row.Reserve(AreaGrid.Num());
		for (const Visibility::FCellVisibility& Cell : Estimator.Estimate(AreaGrid, ObserverMeters, Settings))
		{
			Row.Add(Cell.Probability);
		}
		++EstimatedRowCount;
		return Rows.Add(ObserverMeters, MoveTemp(Row));
	}

	void FVisibilityRowCache::Retain(TConstArrayView<FVector2D> Keep)
	{
		for (auto It = Rows.CreateIterator(); It; ++It)
		{
			if (!Keep.Contains(It.Key()))
			{
				It.RemoveCurrent();
			}
		}
	}
}
