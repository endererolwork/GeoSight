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

		/** Always returns a height; where the terrain is unknown, an implementation-defined fallback. */
		virtual double HeightAt(double XMeters, double YMeters) const = 0;

		/**
		 * The height where the terrain is known, unset where it is not (e.g. a
		 * streamed tile that has not loaded yet). Analytic fields always know it.
		 * Use this where a fallback height would be drawn or trusted as real.
		 */
		virtual TOptional<double> TryHeightAt(double XMeters, double YMeters) const
		{
			return HeightAt(XMeters, YMeters);
		}
	};
}
