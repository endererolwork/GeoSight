// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Detection/WeatherDetectionModel.h"
#include "Visibility/EarthCurvatureLineOfSightQuery.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visualization/TowerMeshBuilder.h"
#include "VisibilityModelSettings.generated.h"

/** Light and weather; mirrors GeoSight::Detection::EWeather for the editor and the Play panel. */
UENUM()
enum class EWeatherCondition : uint8
{
	Clear UMETA(ToolTip = "Clear day: the sensor's own ranges."),
	Haze UMETA(ToolTip = "Haze: ranges x 0.6."),
	Night UMETA(ToolTip = "Night without a thermal sight: ranges x 0.4."),
	Fog UMETA(ToolTip = "Fog: ranges x 0.3."),
};
static_assert(static_cast<int32>(EWeatherCondition::Fog) + 1 == GeoSight::Detection::FWeatherConditions::Count, "Keep EWeatherCondition in step with EWeather");

/**
 * Editor-facing parameters of the Monte Carlo visibility model, shared by
 * every actor that estimates visibility (heatmap, placement planner).
 */
USTRUCT()
struct GEOSIGHT_API FVisibilityModelSettings
{
	GENERATED_BODY()

	/** Eyes above the ground: the cabin of the observation tower. Use about 1.8 for a person on foot. */
	UPROPERTY(EditAnywhere, Category = "Heights", meta = (ClampMin = "0.0", UIMax = "20.0", Units = "Meters"))
	double ObserverEyeHeightMeters = GeoSight::Visualization::FTowerMeshBuilder::EyeHeightMeters;

	UPROPERTY(EditAnywhere, Category = "Heights", meta = (ClampMin = "0.0", UIMax = "5.0", Units = "Meters"))
	double TargetHeightMeters = 1.0;

	UPROPERTY(EditAnywhere, Category = "Monte Carlo", meta = (ClampMin = "1", ClampMax = "1024", UIMax = "64"))
	int32 SamplesPerCell = 16;

	/** Same seed and settings give exactly the same result. */
	UPROPERTY(EditAnywhere, Category = "Monte Carlo")
	int32 Seed = 1;

	/** Horizontal observer position error, 1 sigma per axis (e.g. GPS). */
	UPROPERTY(EditAnywhere, Category = "Monte Carlo", meta = (ClampMin = "0.0", UIMax = "50.0", Units = "Meters"))
	double ObserverPositionSigmaMeters = 5.0;

	UPROPERTY(EditAnywhere, Category = "Monte Carlo", meta = (ClampMin = "0.0", UIMax = "2.0", Units = "Meters"))
	double EyeHeightSigmaMeters = 0.2;

	/** Range at which a target in clear line of sight is detected with 50 % probability. */
	UPROPERTY(EditAnywhere, Category = "Detection", meta = (ClampMin = "1.0", UIMin = "100.0", UIMax = "5000.0", Units = "Meters"))
	double DetectionHalfRangeMeters = 1500.0;

	/** Width of the detection fall-off around the 50 % range. */
	UPROPERTY(EditAnywhere, Category = "Detection", meta = (ClampMin = "1.0", UIMax = "1000.0", Units = "Meters"))
	double DetectionFalloffMeters = 250.0;

	/** Shrinks every detection range: haze x 0.6, night x 0.4, fog x 0.3 (FWeatherDetectionModel). */
	UPROPERTY(EditAnywhere, Category = "Detection")
	EWeatherCondition Weather = EWeatherCondition::Clear;

	/**
	 * Trace on worker threads. Off by default: line traces run on the game
	 * thread, which is always safe while Cesium streams tile colliders.
	 * Results are identical either way (per-cell random streams).
	 */
	UPROPERTY(EditAnywhere, Category = "Monte Carlo", AdvancedDisplay)
	bool bParallelTraces = false;

	/**
	 * Bend sight lines by atmospheric refraction (they follow the Earth a little,
	 * so slightly more is seen far away). Only refraction: the Cesium terrain is
	 * already a curved globe in the level, so curvature is in the geometry and is
	 * not added a second time. See FEarthCurvatureModel.
	 */
	UPROPERTY(EditAnywhere, Category = "Earth")
	bool bAtmosphericRefraction = false;

	/** k of the effective Earth radius R / (1 - k); 0.13 is the standard atmosphere. */
	UPROPERTY(EditAnywhere, Category = "Earth", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bAtmosphericRefraction"))
	double RefractionCoefficient = GeoSight::Visibility::FEarthCurvatureModel::StandardRefractionCoefficient;

	GeoSight::Visibility::FMonteCarloSettings ToMonteCarloSettings() const;

	GeoSight::Detection::EWeather ToWeather() const { return static_cast<GeoSight::Detection::EWeather>(Weather); }

	/** The bend for traces against the (already curved) Cesium terrain. */
	GeoSight::Visibility::FEarthCurvatureModel ToEarthCurvatureModel() const;
};
