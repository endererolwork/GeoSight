// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Sampling/ICellSampler.h"

namespace GeoSight::Sampling
{
	/**
	 * Stratified (jittered) sampling: the cell is split into an n x n grid of
	 * strata with n = ceil(sqrt(Count)), and one uniform random point is drawn
	 * per stratum until Count points exist. Covers the cell more evenly than
	 * pure random sampling, so the Monte Carlo estimate converges faster.
	 */
	class GEOSIGHTCORE_API FStratifiedCellSampler final : public ICellSampler
	{
	public:
		virtual void Sample(const FVector2D& CellMinMeters, double CellSizeMeters, int32 Count,
			FRandomStream& Random, TArray<FVector2D>& OutPointsMeters) const override;
	};
}
