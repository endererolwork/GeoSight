// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/ColorMap.h"

namespace GeoSight::Visualization
{
	namespace
	{
		// Viridis at t = 0, 1/8, ..., 1.
		const FColor ViridisStops[] =
		{
			FColor(68, 1, 84),
			FColor(72, 40, 120),
			FColor(62, 74, 137),
			FColor(49, 104, 142),
			FColor(38, 130, 142),
			FColor(31, 158, 137),
			FColor(53, 183, 121),
			FColor(110, 206, 88),
			FColor(253, 231, 37),
		};

		// ColorBrewer RdBu (reversed): blue = less, near-white = no change, red = more.
		const FColor DivergingStops[] =
		{
			FColor(33, 102, 172),
			FColor(103, 169, 207),
			FColor(247, 247, 247),
			FColor(239, 138, 98),
			FColor(178, 24, 43),
		};

		/** Piecewise-linear interpolation through evenly spaced stops; Value is clamped to [0, 1]. */
		FColor InterpolateStops(TConstArrayView<FColor> Stops, double Value)
		{
			const int32 StopCount = Stops.Num();
			const double Scaled = FMath::Clamp(Value, 0.0, 1.0) * (StopCount - 1);
			const int32 Lower = FMath::Min(FMath::FloorToInt32(Scaled), StopCount - 2);
			const float Alpha = static_cast<float>(Scaled - Lower);

			const FColor& A = Stops[Lower];
			const FColor& B = Stops[Lower + 1];
			return FColor(
				static_cast<uint8>(FMath::RoundToInt32(FMath::Lerp(static_cast<float>(A.R), static_cast<float>(B.R), Alpha))),
				static_cast<uint8>(FMath::RoundToInt32(FMath::Lerp(static_cast<float>(A.G), static_cast<float>(B.G), Alpha))),
				static_cast<uint8>(FMath::RoundToInt32(FMath::Lerp(static_cast<float>(A.B), static_cast<float>(B.B), Alpha))),
				255);
		}
	}

	FColor FViridisColorMap::Map(double Value) const
	{
		return InterpolateStops(ViridisStops, Value);
	}

	FColor FDivergingColorMap::Map(double Value) const
	{
		return InterpolateStops(DivergingStops, Value);
	}

	double FDivergingColorMap::FromDifference(double Difference)
	{
		return 0.5 + 0.5 * FMath::Clamp(Difference, -1.0, 1.0);
	}

	FColor FFadedColorMap::Map(double Value) const
	{
		const double Range = FMath::Max(NeutralValue, 1.0 - NeutralValue);
		const double Strength = FMath::Clamp(FMath::Abs(Value - NeutralValue) / Range, 0.0, 1.0);
		return Inner.Map(Value).WithAlpha(static_cast<uint8>(FMath::RoundToInt32(255.0 * FMath::Lerp(NeutralOpacity, FullOpacity, Strength))));
	}
}
