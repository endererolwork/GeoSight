// Copyright (c) 2026 Ender Erol. MIT License.

#include "Terrain/GaussianHillHeightField.h"

namespace GeoSight::Terrain
{
	FGaussianHillHeightField::FGaussianHillHeightField(double InBaseHeightMeters)
		: BaseHeightMeters(InBaseHeightMeters)
	{
	}

	FGaussianHillHeightField& FGaussianHillHeightField::AddHill(const FGaussianHill& Hill)
	{
		check(Hill.SigmaMeters > 0.0);
		Hills.Add(Hill);
		return *this;
	}

	double FGaussianHillHeightField::HeightAt(double XMeters, double YMeters) const
	{
		double Height = BaseHeightMeters;
		for (const FGaussianHill& Hill : Hills)
		{
			const double DistanceSquared = FVector2D::DistSquared(FVector2D(XMeters, YMeters), Hill.CenterMeters);
			Height += Hill.PeakMeters * FMath::Exp(-DistanceSquared / (2.0 * Hill.SigmaMeters * Hill.SigmaMeters));
		}
		return Height;
	}
}
