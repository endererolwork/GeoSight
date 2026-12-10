// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/IDetectionModel.h"
#include "Detection/LogisticDetectionModel.h"
#include "Detection/WeatherDetectionModel.h"
#include "Grid/AreaGrid.h"
#include "Misc/AutomationTest.h"
#include "Sampling/StratifiedCellSampler.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/HeightFieldLineOfSightQuery.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;
using Detection::EWeather;

namespace
{
	/** Mean probability of being seen over a 3 x 3 km flat area from a tower in its middle. */
	double MeanCoverage(const Detection::IDetectionModel& Sensor)
	{
		const Terrain::FGaussianHillHeightField Flat(0.0);
		const Visibility::FHeightFieldLineOfSightQuery LineOfSight(Flat, 10.0);
		const Sampling::FStratifiedCellSampler Sampler;
		const Visibility::FMonteCarloVisibilityEstimator Estimator(LineOfSight, Flat, Sampler, Sensor);
		const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 150.0, 20, 20);
		Visibility::FMonteCarloSettings Settings;
		Settings.SamplesPerCell = 4;
		Settings.Heights = Visibility::FSightHeights{10.0, 1.0};
		Settings.bParallel = true;  // analytic terrain is read-only

		double Sum = 0.0;
		const TArray<Visibility::FCellVisibility> Cells = Estimator.Estimate(AreaGrid, FVector2D::ZeroVector, Settings);
		for (const Visibility::FCellVisibility& Cell : Cells)
		{
			Sum += Cell.Probability;
		}
		return Sum / Cells.Num();
	}
}

BEGIN_DEFINE_SPEC(FWeatherSpec, "GeoSight.Core.Detection.Weather",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FWeatherSpec)

void FWeatherSpec::Define()
{
	It("leaves the sensor unchanged on a clear day", [this]()
	{
		const Detection::FLogisticDetectionModel Sensor(1500.0, 250.0);
		const Detection::FWeatherDetectionModel Clear(Sensor, EWeather::Clear);
		for (const double Range : {0.0, 500.0, 1500.0, 3000.0})
		{
			TestEqual(*FString::Printf(TEXT("Same at %.0f m"), Range), Clear.Probability(Range), Sensor.Probability(Range));
		}
	});

	It("shrinks the 50 % range by the weather's factor and keeps the curve's shape", [this]()
	{
		const Detection::FLogisticDetectionModel Sensor(1500.0, 250.0);
		const Detection::FWeatherDetectionModel Fog(Sensor, EWeather::Fog);
		TestNearlyEqual("50 % at 450 m in fog", Fog.Probability(1500.0 * 0.3), 0.5, 1e-12);
		TestNearlyEqual("Fog at 300 m = clear at 1000 m", Fog.Probability(300.0), Sensor.Probability(1000.0), 1e-12);
		TestTrue("Fog sees less at 900 m", Fog.Probability(900.0) < Sensor.Probability(900.0));
	});

	It("orders the conditions from best to worst: clear, haze, night, fog", [this]()
	{
		const Detection::FLogisticDetectionModel Sensor(1500.0, 250.0);
		double Previous = 2.0;
		bool bOrdered = true;
		for (int32 Index = 0; Index < Detection::FWeatherConditions::Count; ++Index)
		{
			const Detection::FWeatherDetectionModel Model(Sensor, static_cast<EWeather>(Index));
			const double Probability = Model.Probability(700.0);
			bOrdered &= Probability < Previous;
			Previous = Probability;
		}
		TestTrue("Each condition sees less than the one before", bOrdered);
		TestEqual("Names", FString(Detection::FWeatherConditions::Name(EWeather::Night)), FString(TEXT("Night")));
	});

	It("keeps a perfect sensor perfect", [this]()
	{
		const Detection::FPerfectDetectionModel Perfect;
		const Detection::FWeatherDetectionModel Fog(Perfect, EWeather::Fog);
		TestEqual("Still 1", Fog.Probability(5000.0), 1.0);
	});

	It("lowers the coverage of a whole area through the unchanged estimator", [this]()
	{
		const Detection::FLogisticDetectionModel Sensor(1500.0, 250.0);
		const double Clear = MeanCoverage(Detection::FWeatherDetectionModel(Sensor, EWeather::Clear));
		const double Haze = MeanCoverage(Detection::FWeatherDetectionModel(Sensor, EWeather::Haze));
		const double Fog = MeanCoverage(Detection::FWeatherDetectionModel(Sensor, EWeather::Fog));
		AddInfo(FString::Printf(TEXT("Coverage: clear %.3f, haze %.3f, fog %.3f"), Clear, Haze, Fog));
		TestTrue("Clear sees most of a 3 km square (50 % range 1.5 km)", Clear > 0.6);
		TestTrue("Haze sees less", Haze < Clear);
		TestTrue("Fog sees far less", Fog < 0.5 * Clear);
	});
}

#endif
