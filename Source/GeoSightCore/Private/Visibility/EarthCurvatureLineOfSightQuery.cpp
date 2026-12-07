// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/EarthCurvatureLineOfSightQuery.h"

namespace GeoSight::Visibility
{
	FEarthCurvatureLineOfSightQuery::FEarthCurvatureLineOfSightQuery(const ILineOfSightQuery& InInner, const FEarthCurvatureModel& InModel,
		double InChordMeters)
		: Inner(InInner)
		, Model(InModel)
		, ChordMeters(InChordMeters)
	{
		check(ChordMeters > 0.0);
	}

	FLineOfSightResult FEarthCurvatureLineOfSightQuery::Trace(const FVector& FromMeters, const FVector& ToMeters) const
	{
		const double HorizontalMeters = FVector2D::Distance(FVector2D(FromMeters), FVector2D(ToMeters));
		const double Drop = Model.ApparentDropMeters(HorizontalMeters);
		const int32 Chords = FMath::Max(1, FMath::CeilToInt32(HorizontalMeters / ChordMeters));
		if (Chords == 1 || Drop == 0.0)
		{
			return Inner.Trace(FromMeters, ToMeters);
		}

		const auto PointAt = [&](int32 Chord)
		{
			const double Alpha = static_cast<double>(Chord) / Chords;
			return FMath::Lerp(FromMeters, ToMeters, Alpha) - FVector(0.0, 0.0, Alpha * (1.0 - Alpha) * Drop);
		};

		FVector Start = FromMeters;
		for (int32 Chord = 1; Chord <= Chords; ++Chord)
		{
			const FVector End = Chord == Chords ? ToMeters : PointAt(Chord);
			const FLineOfSightResult Result = Inner.Trace(Start, End);
			if (!Result.IsVisible())
			{
				return Result;
			}
			Start = End;
		}
		return FLineOfSightResult::Visible();
	}
}
