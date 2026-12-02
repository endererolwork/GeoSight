// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visibility/LineOfSightResult.h"

namespace GeoSight::Visibility
{
	/**
	 * Answers "is the straight segment From -> To unobstructed?".
	 *
	 * The single abstraction every visibility algorithm depends on (Dependency
	 * Inversion): the Unreal build plugs in a world line trace against Cesium
	 * terrain, tests plug in an analytic height field.
	 *
	 * Units: metres, in a local Cartesian frame with +Z up.
	 */
	class ILineOfSightQuery
	{
	public:
		virtual ~ILineOfSightQuery() = default;

		virtual FLineOfSightResult Trace(const FVector& FromMeters, const FVector& ToMeters) const = 0;
	};
}
