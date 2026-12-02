// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Detection
{
	/**
	 * Probability that an observer detects a target in clear line of sight at a
	 * given range. Lets sensor quality vary without touching the estimator.
	 */
	class IDetectionModel
	{
	public:
		virtual ~IDetectionModel() = default;

		/** Returns a value in [0, 1]. */
		virtual double Probability(double RangeMeters) const = 0;
	};

	/** Ideal sensor: anything in line of sight is detected. */
	class FPerfectDetectionModel final : public IDetectionModel
	{
	public:
		virtual double Probability(double /*RangeMeters*/) const override { return 1.0; }
	};
}
