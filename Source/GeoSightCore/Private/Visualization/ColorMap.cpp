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
		constexpr int32 StopCount = UE_ARRAY_COUNT(ViridisStops);
	}

	FColor FViridisColorMap::Map(double Value) const
	{
		const double Scaled = FMath::Clamp(Value, 0.0, 1.0) * (StopCount - 1);
		const int32 Lower = FMath::Min(FMath::FloorToInt32(Scaled), StopCount - 2);
		const float Alpha = static_cast<float>(Scaled - Lower);

		const FColor& A = ViridisStops[Lower];
		const FColor& B = ViridisStops[Lower + 1];
		return FColor(
			static_cast<uint8>(FMath::RoundToInt32(FMath::Lerp(static_cast<float>(A.R), static_cast<float>(B.R), Alpha))),
			static_cast<uint8>(FMath::RoundToInt32(FMath::Lerp(static_cast<float>(A.G), static_cast<float>(B.G), Alpha))),
			static_cast<uint8>(FMath::RoundToInt32(FMath::Lerp(static_cast<float>(A.B), static_cast<float>(B.B), Alpha))),
			255);
	}
}
