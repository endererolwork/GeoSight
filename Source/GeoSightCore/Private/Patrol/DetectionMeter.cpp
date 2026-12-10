// Copyright (c) 2026 Ender Erol. MIT License.

#include "Patrol/DetectionMeter.h"

namespace GeoSight::Patrol
{
	FDetectionMeter::FDetectionMeter(const FSettings& InSettings)
		: Settings(InSettings)
	{
		check(Settings.SecondsToDetect > 0.0);
		check(Settings.DrainPerSecond >= 0.0);
	}

	bool FDetectionMeter::Update(double SeenProbability, double DeltaSeconds)
	{
		if (bDetected)
		{
			return false;
		}

		const double Seen = FMath::Clamp(SeenProbability, 0.0, 1.0);
		const double Rate = Seen > 0.0 ? Seen / Settings.SecondsToDetect : -Settings.DrainPerSecond;
		Level = FMath::Clamp(Level + Rate * DeltaSeconds, 0.0, 1.0);
		bDetected = Level >= 1.0;
		return bDetected;
	}

	void FDetectionMeter::Reset()
	{
		Level = 0.0;
		bDetected = false;
	}
}
