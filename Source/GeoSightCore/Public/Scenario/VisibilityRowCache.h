// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Grid/AreaGrid.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"

namespace GeoSight::Scenario
{
	/**
	 * Per-observer visibility rows (P[cell] for one observer position), kept
	 * between runs so a what-if edit only pays for what changed: moving one
	 * of five observers re-estimates one row, not five.
	 *
	 * Rows are keyed by the exact observer position. The grid and the
	 * settings are fixed for the cache's lifetime; build a new cache when
	 * they change. The estimator must outlive the cache.
	 */
	class GEOSIGHTCORE_API FVisibilityRowCache
	{
	public:
		FVisibilityRowCache(const Visibility::FMonteCarloVisibilityEstimator& InEstimator, const Grid::FAreaGrid& InGrid,
			const Visibility::FMonteCarloSettings& InSettings);

		UE_NONCOPYABLE(FVisibilityRowCache);

		/** Visibility of every grid cell from ObserverMeters, estimated on first use. */
		const TArray<double>& GetRow(const FVector2D& ObserverMeters);

		/** Drops rows of observers that are not in Keep (e.g. moved or deleted ones). */
		void Retain(TConstArrayView<FVector2D> Keep);

		const Grid::FAreaGrid& GetGrid() const { return AreaGrid; }
		int32 NumCachedRows() const { return Rows.Num(); }

		/** Rows estimated since construction: the cost actually paid. */
		int32 GetEstimatedRowCount() const { return EstimatedRowCount; }

	private:
		const Visibility::FMonteCarloVisibilityEstimator& Estimator;
		Grid::FAreaGrid AreaGrid;
		Visibility::FMonteCarloSettings Settings;
		TMap<FVector2D, TArray<double>> Rows;
		int32 EstimatedRowCount = 0;
	};
}
