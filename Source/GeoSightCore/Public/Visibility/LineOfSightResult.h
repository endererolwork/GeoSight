// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Visibility
{
	/** Outcome of one line-of-sight test. Positions are in metres in the query's frame. */
	class FLineOfSightResult
	{
	public:
		static FLineOfSightResult Visible()
		{
			return FLineOfSightResult(true, FVector::ZeroVector);
		}

		static FLineOfSightResult Blocked(const FVector& InBlockingPointMeters)
		{
			return FLineOfSightResult(false, InBlockingPointMeters);
		}

		bool IsVisible() const { return bVisible; }

		/** First obstruction along the sight line. Only meaningful when !IsVisible(). */
		const FVector& GetBlockingPointMeters() const { return BlockingPointMeters; }

	private:
		FLineOfSightResult(bool bInVisible, const FVector& InBlockingPointMeters)
			: bVisible(bInVisible), BlockingPointMeters(InBlockingPointMeters)
		{
		}

		bool bVisible;
		FVector BlockingPointMeters;
	};
}
