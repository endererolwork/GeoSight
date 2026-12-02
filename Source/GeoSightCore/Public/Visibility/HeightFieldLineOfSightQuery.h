// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Visibility/ILineOfSightQuery.h"

namespace GeoSight::Terrain
{
	class IHeightField;
}

namespace GeoSight::Visibility
{
	/**
	 * Line of sight against any IHeightField by ray marching: the segment is
	 * sampled every StepMeters and blocked at the first sample below the surface.
	 * The two endpoints themselves are not tested, so points resting on the
	 * ground do not block themselves.
	 */
	class GEOSIGHTCORE_API FHeightFieldLineOfSightQuery final : public ILineOfSightQuery
	{
	public:
		static constexpr double DefaultStepMeters = 1.0;

		/** The height field must outlive the query. */
		explicit FHeightFieldLineOfSightQuery(const Terrain::IHeightField& InHeightField, double InStepMeters = DefaultStepMeters);

		virtual FLineOfSightResult Trace(const FVector& FromMeters, const FVector& ToMeters) const override;

	private:
		const Terrain::IHeightField& HeightField;
		double StepMeters;
	};
}
