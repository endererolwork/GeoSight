// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Detection/IDetectionModel.h"

namespace GeoSight::Detection
{
	/**
	 * Range fall-off: Pd(r) = 1 / (1 + exp((r - R50) / Scale)).
	 * R50 is the range with a 50 % detection chance; Scale sets how sharply the
	 * probability drops around it (about 4.4 * Scale between 90 % and 10 %).
	 */
	class GEOSIGHTCORE_API FLogisticDetectionModel final : public IDetectionModel
	{
	public:
		FLogisticDetectionModel(double InHalfProbabilityRangeMeters, double InScaleMeters);

		virtual double Probability(double RangeMeters) const override;

	private:
		double HalfProbabilityRangeMeters;
		double ScaleMeters;
	};
}
