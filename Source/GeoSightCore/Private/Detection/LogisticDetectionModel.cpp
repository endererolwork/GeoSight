// Copyright (c) 2026 Ender Erol. MIT License.

#include "Detection/LogisticDetectionModel.h"

namespace GeoSight::Detection
{
	FLogisticDetectionModel::FLogisticDetectionModel(double InHalfProbabilityRangeMeters, double InScaleMeters)
		: HalfProbabilityRangeMeters(InHalfProbabilityRangeMeters)
		, ScaleMeters(InScaleMeters)
	{
		check(ScaleMeters > 0.0);
	}

	double FLogisticDetectionModel::Probability(double RangeMeters) const
	{
		return 1.0 / (1.0 + FMath::Exp((RangeMeters - HalfProbabilityRangeMeters) / ScaleMeters));
	}
}
