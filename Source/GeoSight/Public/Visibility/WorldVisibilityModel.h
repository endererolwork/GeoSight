// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Detection/LogisticDetectionModel.h"
#include "Detection/WeatherDetectionModel.h"
#include "Sampling/StratifiedCellSampler.h"
#include "Terrain/WorldHeightField.h"
#include "Visibility/EarthCurvatureLineOfSightQuery.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visibility/WorldLineOfSightQuery.h"

struct FVisibilityModelSettings;

namespace GeoSight::Visibility
{
	/**
	 * Composition root for visibility in an Unreal world: owns the engine
	 * adapters (terrain height and line of sight from traces) and the core
	 * strategies, and wires them into one FMonteCarloVisibilityEstimator.
	 * Short-lived: build it for one computation, on the game thread.
	 */
	class GEOSIGHT_API FWorldVisibilityModel
	{
	public:
		FWorldVisibilityModel(const UWorld& World, const FVisibilityModelSettings& InSettings, TArray<const AActor*> IgnoredActors);

		UE_NONCOPYABLE(FWorldVisibilityModel);

		const Terrain::FWorldHeightField& GetHeightField() const { return HeightField; }
		const FMonteCarloVisibilityEstimator& GetEstimator() const { return Estimator; }
		const FMonteCarloSettings& GetSettings() const { return Settings; }

	private:
		// Declaration order is construction order: the estimator refers to all of these.
		Terrain::FWorldHeightField HeightField;
		FWorldLineOfSightQuery LineOfSight;
		FEarthCurvatureLineOfSightQuery BentLineOfSight;  // refraction only: Cesium terrain is already curved
		Sampling::FStratifiedCellSampler Sampler;
		Detection::FLogisticDetectionModel DetectionModel;
		Detection::FWeatherDetectionModel WeatherModel;  // decorates DetectionModel
		FMonteCarloVisibilityEstimator Estimator;
		FMonteCarloSettings Settings;
	};
}
