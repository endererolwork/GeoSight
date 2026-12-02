// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Terrain
{
	/** Terrain surface as a function z = h(x, y). Metres, +Z up. */
	class IHeightField
	{
	public:
		virtual ~IHeightField() = default;

		virtual double HeightAt(double XMeters, double YMeters) const = 0;
	};
}
