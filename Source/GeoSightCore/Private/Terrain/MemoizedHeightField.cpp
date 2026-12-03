// Copyright (c) 2026 Ender Erol. MIT License.

#include "Terrain/MemoizedHeightField.h"

namespace GeoSight::Terrain
{
	double FMemoizedHeightField::HeightAt(double XMeters, double YMeters) const
	{
		const TOptional<double> Height = TryHeightAt(XMeters, YMeters);
		return Height ? *Height : Inner.HeightAt(XMeters, YMeters);
	}

	TOptional<double> FMemoizedHeightField::TryHeightAt(double XMeters, double YMeters) const
	{
		const FVector2D Point(XMeters, YMeters);
		if (const double* Height = Known.Find(Point))
		{
			return *Height;
		}
		const TOptional<double> Height = Inner.TryHeightAt(XMeters, YMeters);
		if (Height)
		{
			Known.Add(Point, *Height);
		}
		return Height;
	}
}
