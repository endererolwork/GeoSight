// Copyright (c) 2026 Ender Erol. MIT License.

#include "Sampling/StratifiedCellSampler.h"

#include "Math/RandomStream.h"

namespace GeoSight::Sampling
{
	void FStratifiedCellSampler::Sample(const FVector2D& CellMinMeters, double CellSizeMeters, int32 Count,
		FRandomStream& Random, TArray<FVector2D>& OutPointsMeters) const
	{
		OutPointsMeters.Reset(Count);
		if (Count <= 0)
		{
			return;
		}

		const int32 StrataPerSide = FMath::CeilToInt32(FMath::Sqrt(static_cast<double>(Count)));
		const double StratumSize = CellSizeMeters / StrataPerSide;

		for (int32 Index = 0; Index < Count; ++Index)
		{
			const int32 StratumX = Index % StrataPerSide;
			const int32 StratumY = Index / StrataPerSide;
			OutPointsMeters.Add(CellMinMeters + FVector2D(
				(StratumX + Random.GetFraction()) * StratumSize,
				(StratumY + Random.GetFraction()) * StratumSize));
		}
	}
}
