// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/VisibilityModelSettings.h"

GeoSight::Visibility::FMonteCarloSettings FVisibilityModelSettings::ToMonteCarloSettings() const
{
	GeoSight::Visibility::FMonteCarloSettings Settings;
	Settings.SamplesPerCell = SamplesPerCell;
	Settings.Seed = Seed;
	Settings.Heights = GeoSight::Visibility::FSightHeights{ObserverEyeHeightMeters, TargetHeightMeters};
	Settings.Noise = GeoSight::Visibility::FSensorNoise{ObserverPositionSigmaMeters, EyeHeightSigmaMeters};
	Settings.bParallel = bParallelTraces;
	return Settings;
}

GeoSight::Visibility::FEarthCurvatureModel FVisibilityModelSettings::ToEarthCurvatureModel() const
{
	return bAtmosphericRefraction
		? GeoSight::Visibility::FEarthCurvatureModel::ForCurvedTerrain(RefractionCoefficient)
		: GeoSight::Visibility::FEarthCurvatureModel::None();
}
