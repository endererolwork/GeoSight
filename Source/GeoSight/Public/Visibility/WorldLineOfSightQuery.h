// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Visibility/ILineOfSightQuery.h"

class UWorld;
class AActor;

namespace GeoSight::Visibility
{
	/**
	 * ILineOfSightQuery backed by a physics line trace in an Unreal world.
	 * In a Cesium level this traces against the streamed terrain tiles, which
	 * generate collision by default.
	 *
	 * Adapter between the metre-based core and Unreal's centimetre world units.
	 * Coordinates are Unreal world space divided by 100.
	 */
	class GEOSIGHT_API FWorldLineOfSightQuery final : public ILineOfSightQuery
	{
	public:
		FWorldLineOfSightQuery(const UWorld& InWorld, ECollisionChannel InChannel, TArray<const AActor*> InIgnoredActors = {});

		virtual FLineOfSightResult Trace(const FVector& FromMeters, const FVector& ToMeters) const override;

		static FVector CentimetersToMeters(const FVector& Centimeters) { return Centimeters / CentimetersPerMeter; }
		static FVector MetersToCentimeters(const FVector& Meters) { return Meters * CentimetersPerMeter; }

	private:
		static constexpr double CentimetersPerMeter = 100.0;

		const UWorld& World;
		ECollisionChannel Channel;
		TArray<const AActor*> IgnoredActors;
	};
}
