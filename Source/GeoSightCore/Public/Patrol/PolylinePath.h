// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Patrol
{
	/**
	 * A route as a polyline, measured by distance along it (3D, metres).
	 * Answers "where am I after d metres?", which is all a moving target needs.
	 */
	class GEOSIGHTCORE_API FPolylinePath
	{
	public:
		explicit FPolylinePath(TArray<FVector> InPointsMeters);

		int32 NumPoints() const { return Points.Num(); }
		int32 NumSegments() const { return FMath::Max(0, Points.Num() - 1); }
		const TArray<FVector>& GetPoints() const { return Points; }
		double GetLengthMeters() const { return Cumulative.Num() > 0 ? Cumulative.Last() : 0.0; }

		/** Distance from the start to point Index. */
		double DistanceAtPoint(int32 Index) const { return Cumulative[Index]; }

		/** Segment (index of its first point) that contains the distance, clamped to the path; INDEX_NONE without segments. */
		int32 SegmentAt(double DistanceMeters) const;

		/** Point at the distance along the path, clamped to its ends. */
		FVector PointAt(double DistanceMeters) const;

		/** Unit direction of the segment at the distance (+X for a path without length). */
		FVector DirectionAt(double DistanceMeters) const;

	private:
		TArray<FVector> Points;
		TArray<double> Cumulative;
	};
}
