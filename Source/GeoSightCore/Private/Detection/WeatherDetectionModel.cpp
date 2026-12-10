// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/WeatherDetectionModel.h"

namespace GeoSight::Detection
{
	double FWeatherConditions::RangeFactor(EWeather Weather)
	{
		switch (Weather)
		{
		case EWeather::Haze: return 0.6;
		case EWeather::Night: return 0.4;
		case EWeather::Fog: return 0.3;
		default: return 1.0;
		}
	}

	const TCHAR* FWeatherConditions::Name(EWeather Weather)
	{
		switch (Weather)
		{
		case EWeather::Haze: return TEXT("Haze");
		case EWeather::Night: return TEXT("Night");
		case EWeather::Fog: return TEXT("Fog");
		default: return TEXT("Clear");
		}
	}

	FWeatherDetectionModel::FWeatherDetectionModel(const IDetectionModel& InSensor, EWeather InWeather)
		: Sensor(InSensor)
		, Weather(InWeather)
		, RangeFactor(FWeatherConditions::RangeFactor(InWeather))
	{
		check(RangeFactor > 0.0);
	}

	double FWeatherDetectionModel::Probability(double RangeMeters) const
	{
		return Sensor.Probability(RangeMeters / RangeFactor);
	}
}
