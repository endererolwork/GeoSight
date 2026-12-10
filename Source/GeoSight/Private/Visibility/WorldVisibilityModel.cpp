// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/WorldVisibilityModel.h"

#include "Visibility/VisibilityModelSettings.h"

namespace GeoSight::Visibility
{
	FWorldVisibilityModel::FWorldVisibilityModel(const UWorld& World, const FVisibilityModelSettings& InSettings, TArray<const AActor*> IgnoredActors)
		: HeightField(World, Terrain::FWorldHeightField::FSettings{}, IgnoredActors)
		, LineOfSight(World, ECC_Visibility, IgnoredActors)
		, BentLineOfSight(LineOfSight, InSettings.ToEarthCurvatureModel())
		, DetectionModel(InSettings.DetectionHalfRangeMeters, InSettings.DetectionFalloffMeters)
		, WeatherModel(DetectionModel, InSettings.ToWeather())
		, Estimator(BentLineOfSight, HeightField, Sampler, WeatherModel)
		, Settings(InSettings.ToMonteCarloSettings())
	{
	}
}
