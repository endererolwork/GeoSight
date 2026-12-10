// Copyright (c) 2026 Ender Erol. MIT License.

#include "Patrol/PointExposure.h"

#include "Detection/IDetectionModel.h"
#include "Visibility/ILineOfSightQuery.h"

namespace GeoSight::Patrol
{
	int32 FPointExposure::NumInSight() const
	{
		int32 Count = 0;
		for (const FObserverSighting& Sighting : Observers)
		{
			Count += Sighting.bInSight ? 1 : 0;
		}
		return Count;
	}

	FPointExposureEvaluator::FPointExposureEvaluator(const Visibility::ILineOfSightQuery& InLineOfSight,
		const Detection::IDetectionModel& InDetection, const Visibility::FSightHeights& InHeights)
		: LineOfSight(InLineOfSight)
		, DetectionModel(InDetection)
		, Heights(InHeights)
	{
	}

	FPointExposure FPointExposureEvaluator::Evaluate(const FVector& TargetGroundMeters, TConstArrayView<FVector> ObserverGroundMeters) const
	{
		FPointExposure Result;
		Result.Observers.Reserve(ObserverGroundMeters.Num());
		double MissProbability = 1.0;
		for (const FVector& Observer : ObserverGroundMeters)
		{
			const Visibility::FSightLine Line(Observer, TargetGroundMeters, Heights);
			FObserverSighting Sighting;
			Sighting.RangeMeters = Line.GetLengthMeters();
			Sighting.bInSight = LineOfSight.Trace(Line.GetEyePointMeters(), Line.GetTargetPointMeters()).IsVisible();
			Sighting.DetectionProbability = Sighting.bInSight
				? FMath::Clamp(DetectionModel.Probability(Sighting.RangeMeters), 0.0, 1.0)
				: 0.0;
			MissProbability *= 1.0 - Sighting.DetectionProbability;
			Result.Observers.Add(Sighting);
		}
		Result.SeenProbability = 1.0 - MissProbability;
		return Result;
	}
}
