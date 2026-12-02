// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visibility/ILineOfSightQuery.h"
#include "Visibility/SightLine.h"

namespace GeoSight::Visibility
{
	/**
	 * Application-level entry point for line-of-sight questions.
	 *
	 * Knows about observers, targets and heights; delegates the geometric test
	 * to an injected ILineOfSightQuery, so terrain sources can change without
	 * touching callers (Open/Closed). Later milestones (Monte Carlo sampling,
	 * placement, routing) build on this class.
	 */
	class GEOSIGHTCORE_API FLineOfSightService
	{
	public:
		/** The query must outlive the service. */
		explicit FLineOfSightService(const ILineOfSightQuery& InQuery);

		FLineOfSightResult Evaluate(const FSightLine& SightLine) const;

		FLineOfSightResult Evaluate(const FVector& ObserverGroundMeters, const FVector& TargetGroundMeters, const FSightHeights& Heights) const;

	private:
		const ILineOfSightQuery& Query;
	};
}
