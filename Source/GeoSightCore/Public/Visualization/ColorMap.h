// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Visualization
{
	/** Maps a scalar in [0, 1] to a display colour (sRGB). */
	class IColorMap
	{
	public:
		virtual ~IColorMap() = default;

		virtual FColor Map(double Value) const = 0;
	};

	/**
	 * Viridis: perceptually uniform, colour-blind safe and readable in greyscale.
	 * 0 = dark purple (never seen), 1 = yellow (always seen).
	 * Piecewise-linear through 9 reference stops of the original map.
	 */
	class GEOSIGHTCORE_API FViridisColorMap final : public IColorMap
	{
	public:
		/** Values outside [0, 1] are clamped. */
		virtual FColor Map(double Value) const override;
	};
}
