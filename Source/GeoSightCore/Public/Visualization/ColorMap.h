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

	/**
	 * Diverging blue - white - red map for differences (scenario B minus A).
	 * 0 = blue, 0.5 = neutral, 1 = red; FromDifference maps [-1, 1] onto it.
	 */
	class GEOSIGHTCORE_API FDivergingColorMap final : public IColorMap
	{
	public:
		virtual FColor Map(double Value) const override;

		static double FromDifference(double Difference);
	};

	/**
	 * Decorator: same colours, but the alpha grows with the distance from a
	 * neutral value, so cells that say little let the terrain show through.
	 */
	class GEOSIGHTCORE_API FFadedColorMap final : public IColorMap
	{
	public:
		FFadedColorMap(const IColorMap& InInner, double InNeutralValue, double InNeutralOpacity, double InFullOpacity)
			: Inner(InInner), NeutralValue(InNeutralValue), NeutralOpacity(InNeutralOpacity), FullOpacity(InFullOpacity)
		{
		}

		virtual FColor Map(double Value) const override;

	private:
		const IColorMap& Inner;
		double NeutralValue;
		double NeutralOpacity;
		double FullOpacity;
	};

	/** One colour for every value, e.g. for a reference line next to a coloured one. */
	class FConstantColorMap final : public IColorMap
	{
	public:
		explicit FConstantColorMap(const FColor& InColor) : Color(InColor) {}

		virtual FColor Map(double) const override { return Color; }

	private:
		FColor Color;
	};
}
