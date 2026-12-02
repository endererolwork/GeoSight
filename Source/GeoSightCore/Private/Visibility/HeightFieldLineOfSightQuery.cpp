// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/HeightFieldLineOfSightQuery.h"

#include "Terrain/IHeightField.h"

namespace GeoSight::Visibility
{
	FHeightFieldLineOfSightQuery::FHeightFieldLineOfSightQuery(const Terrain::IHeightField& InHeightField, double InStepMeters)
		: HeightField(InHeightField)
		, StepMeters(InStepMeters)
	{
		check(StepMeters > 0.0);
	}

	FLineOfSightResult FHeightFieldLineOfSightQuery::Trace(const FVector& FromMeters, const FVector& ToMeters) const
	{
		const double Length = FVector::Distance(FromMeters, ToMeters);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt32(Length / StepMeters));

		// Interior samples only: i = 1 .. Steps - 1.
		for (int32 Index = 1; Index < Steps; ++Index)
		{
			const double Alpha = static_cast<double>(Index) / Steps;
			const FVector Sample = FMath::Lerp(FromMeters, ToMeters, Alpha);

			if (Sample.Z < HeightField.HeightAt(Sample.X, Sample.Y))
			{
				return FLineOfSightResult::Blocked(Sample);
			}
		}

		return FLineOfSightResult::Visible();
	}
}
