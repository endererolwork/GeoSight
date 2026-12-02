// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/LineOfSightService.h"

namespace GeoSight::Visibility
{
	FLineOfSightService::FLineOfSightService(const ILineOfSightQuery& InQuery)
		: Query(InQuery)
	{
	}

	FLineOfSightResult FLineOfSightService::Evaluate(const FSightLine& SightLine) const
	{
		return Query.Trace(SightLine.GetEyePointMeters(), SightLine.GetTargetPointMeters());
	}

	FLineOfSightResult FLineOfSightService::Evaluate(
		const FVector& ObserverGroundMeters, const FVector& TargetGroundMeters, const FSightHeights& Heights) const
	{
		return Evaluate(FSightLine(ObserverGroundMeters, TargetGroundMeters, Heights));
	}
}
