// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

struct FRandomStream;

namespace GeoSight::Sampling
{
	/**
	 * Chooses where inside a square grid cell the target points are tested.
	 * All randomness comes from the caller's FRandomStream, so a fixed seed
	 * gives reproducible results.
	 */
	class ICellSampler
	{
	public:
		virtual ~ICellSampler() = default;

		virtual void Sample(const FVector2D& CellMinMeters, double CellSizeMeters, int32 Count,
			FRandomStream& Random, TArray<FVector2D>& OutPointsMeters) const = 0;
	};
}
