// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Detection/IDetectionModel.h"

namespace GeoSight::Detection
{
	/** Light and weather at the time of the analysis. */
	enum class EWeather : uint8
	{
		Clear,
		Haze,
		Night,
		Fog,
	};

	/** How far an eye or a day camera still recognises a target, relative to a clear day. */
	struct GEOSIGHTCORE_API FWeatherConditions
	{
		/** Clear 1.0, haze 0.6, night 0.4 (no thermal sight), fog 0.3. */
		static double RangeFactor(EWeather Weather);

		static const TCHAR* Name(EWeather Weather);

		static constexpr int32 Count = 4;
	};

	/**
	 * Decorator: the same sensor, with every range stretched by the weather.
	 *
	 *     Pd_weather(r) = Pd_sensor(r / RangeFactor)
	 *
	 * So in fog (factor 0.3) a target at 450 m is as hard to see as one at 1500 m
	 * on a clear day: the 50 % range of a logistic sensor shrinks to 30 %, its
	 * shape stays the same. Any IDetectionModel can be wrapped (Open/Closed);
	 * the estimator, the planner and the patrol do not know about weather.
	 * A perfect sensor stays perfect: it sees everything in line of sight.
	 */
	class GEOSIGHTCORE_API FWeatherDetectionModel final : public IDetectionModel
	{
	public:
		/** The sensor must outlive the decorator. */
		FWeatherDetectionModel(const IDetectionModel& InSensor, EWeather InWeather);

		virtual double Probability(double RangeMeters) const override;

		EWeather GetWeather() const { return Weather; }

	private:
		const IDetectionModel& Sensor;
		EWeather Weather;
		double RangeFactor;
	};
}
