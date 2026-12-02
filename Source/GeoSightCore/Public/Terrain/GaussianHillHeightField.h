// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Terrain/IHeightField.h"

namespace GeoSight::Terrain
{
	/** One rotationally symmetric hill: h(r) = Peak * exp(-r^2 / (2 * Sigma^2)). */
	struct FGaussianHill
	{
		FVector2D CenterMeters = FVector2D::ZeroVector;
		double PeakMeters = 0.0;
		double SigmaMeters = 1.0;
	};

	/**
	 * Analytic terrain: a flat base plus a sum of Gaussian hills.
	 * Smooth and exactly known, which makes it the reference terrain for tests
	 * and for checking visibility algorithms against hand-computed answers.
	 */
	class GEOSIGHTCORE_API FGaussianHillHeightField final : public IHeightField
	{
	public:
		explicit FGaussianHillHeightField(double InBaseHeightMeters = 0.0);

		/** Adds a hill and returns *this so terrains can be built fluently. */
		FGaussianHillHeightField& AddHill(const FGaussianHill& Hill);

		virtual double HeightAt(double XMeters, double YMeters) const override;

	private:
		double BaseHeightMeters;
		TArray<FGaussianHill> Hills;
	};
}
