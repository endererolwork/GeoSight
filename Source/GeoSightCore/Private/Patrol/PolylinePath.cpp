// Copyright (c) 2026 Ender Erol. MIT License.

#include "Patrol/PolylinePath.h"

#include "Algo/BinarySearch.h"

namespace GeoSight::Patrol
{
	FPolylinePath::FPolylinePath(TArray<FVector> InPointsMeters)
		: Points(MoveTemp(InPointsMeters))
	{
		Cumulative.Reserve(Points.Num());
		double Length = 0.0;
		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			if (Index > 0)
			{
				Length += FVector::Distance(Points[Index - 1], Points[Index]);
			}
			Cumulative.Add(Length);
		}
	}

	int32 FPolylinePath::SegmentAt(double DistanceMeters) const
	{
		if (NumSegments() == 0)
		{
			return INDEX_NONE;
		}
		// First point strictly beyond the distance ends the segment.
		const int32 End = Algo::UpperBound(Cumulative, DistanceMeters);
		return FMath::Clamp(End - 1, 0, NumSegments() - 1);
	}

	FVector FPolylinePath::PointAt(double DistanceMeters) const
	{
		if (Points.Num() == 0)
		{
			return FVector::ZeroVector;
		}
		const int32 Segment = SegmentAt(DistanceMeters);
		if (Segment == INDEX_NONE)
		{
			return Points[0];
		}
		const double SegmentLength = Cumulative[Segment + 1] - Cumulative[Segment];
		const double Alpha = SegmentLength > 0.0
			? FMath::Clamp((DistanceMeters - Cumulative[Segment]) / SegmentLength, 0.0, 1.0)
			: 0.0;
		return FMath::Lerp(Points[Segment], Points[Segment + 1], Alpha);
	}

	FVector FPolylinePath::DirectionAt(double DistanceMeters) const
	{
		const int32 Segment = SegmentAt(DistanceMeters);
		if (Segment == INDEX_NONE)
		{
			return FVector::ForwardVector;
		}
		const FVector Direction = (Points[Segment + 1] - Points[Segment]).GetSafeNormal();
		return Direction.IsZero() ? FVector::ForwardVector : Direction;
	}
}
