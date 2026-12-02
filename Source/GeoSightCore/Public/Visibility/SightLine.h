// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Visibility
{
	/**
	 * How high above their ground points the observer's eye and the target sit
	 * (e.g. 1.8 m standing observer, 0.5 m prone target, 2.5 m vehicle).
	 */
	struct FSightHeights
	{
		double ObserverEyeMeters = 1.8;
		double TargetMeters = 1.0;
	};

	/**
	 * A sight line between two ground points, lifted by FSightHeights along +Z.
	 * Pure value type; the lifting rule lives in one place.
	 *
	 * Note: +Z is "up" only near the local frame origin. Inside a Cesium
	 * georeferenced level that holds for the few-kilometre area we analyse.
	 */
	class FSightLine
	{
	public:
		FSightLine(const FVector& InObserverGroundMeters, const FVector& InTargetGroundMeters, const FSightHeights& InHeights)
			: ObserverGroundMeters(InObserverGroundMeters)
			, TargetGroundMeters(InTargetGroundMeters)
			, Heights(InHeights)
		{
		}

		FVector GetEyePointMeters() const { return ObserverGroundMeters + FVector(0.0, 0.0, Heights.ObserverEyeMeters); }
		FVector GetTargetPointMeters() const { return TargetGroundMeters + FVector(0.0, 0.0, Heights.TargetMeters); }
		double GetLengthMeters() const { return FVector::Distance(GetEyePointMeters(), GetTargetPointMeters()); }

	private:
		FVector ObserverGroundMeters;
		FVector TargetGroundMeters;
		FSightHeights Heights;
	};
}
