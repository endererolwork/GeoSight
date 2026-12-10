// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Patrol
{
	/**
	 * Turns "how likely am I seen right now" into "have they spotted me yet".
	 *
	 * The level fills at SeenProbability / SecondsToDetect per second: a target
	 * in plain view of a sharp sensor (probability 1) is detected after
	 * SecondsToDetect seconds, a faint one takes longer. Out of sight the level
	 * drains at DrainPerSecond, so a short glimpse is forgotten. At 1 the target
	 * is detected, and stays detected.
	 */
	class GEOSIGHTCORE_API FDetectionMeter
	{
	public:
		struct FSettings
		{
			double SecondsToDetect = 4.0;
			double DrainPerSecond = 0.15;
		};

		explicit FDetectionMeter(const FSettings& InSettings = FSettings());

		/** Returns true on the update that detects the target. */
		bool Update(double SeenProbability, double DeltaSeconds);

		void Reset();

		/** In [0, 1]. */
		double GetLevel() const { return Level; }
		bool IsDetected() const { return bDetected; }

	private:
		FSettings Settings;
		double Level = 0.0;
		bool bDetected = false;
	};
}
