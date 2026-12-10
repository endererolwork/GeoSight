// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visibility/SightLine.h"

namespace GeoSight::Detection { class IDetectionModel; }
namespace GeoSight::Visibility { class ILineOfSightQuery; }

namespace GeoSight::Patrol
{
	/** What one observer makes of a target at one moment. */
	struct FObserverSighting
	{
		bool bInSight = false;
		double RangeMeters = 0.0;
		/** Pd(range) when in sight, otherwise 0. */
		double DetectionProbability = 0.0;
	};

	/** Exposure of one target position to every observer. */
	struct GEOSIGHTCORE_API FPointExposure
	{
		TArray<FObserverSighting> Observers;  // same order as the observer list

		/** Chance that at least one observer detects it: 1 - prod(1 - Pd_i), sightings independent. */
		double SeenProbability = 0.0;

		int32 NumInSight() const;
	};

	/**
	 * Exposure of a single point, for a target that moves: one sight line per
	 * observer, no Monte Carlo (the target is at an exact place). Uses the same
	 * abstractions as the map estimator, so terrain and sensor are shared.
	 * Collaborators must outlive the evaluator.
	 */
	class GEOSIGHTCORE_API FPointExposureEvaluator
	{
	public:
		FPointExposureEvaluator(const Visibility::ILineOfSightQuery& InLineOfSight,
			const Detection::IDetectionModel& InDetection, const Visibility::FSightHeights& InHeights);

		FPointExposure Evaluate(const FVector& TargetGroundMeters, TConstArrayView<FVector> ObserverGroundMeters) const;

		const Visibility::FSightHeights& GetHeights() const { return Heights; }

	private:
		const Visibility::ILineOfSightQuery& LineOfSight;
		const Detection::IDetectionModel& DetectionModel;
		Visibility::FSightHeights Heights;
	};
}
