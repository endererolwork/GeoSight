// Copyright (c) 2026 Ender Erol. MIT License.

#include "Terrain/WorldHeightField.h"

#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace GeoSight::Terrain
{
	namespace
	{
		constexpr double CentimetersPerMeter = 100.0;
	}

	FWorldHeightField::FWorldHeightField(const UWorld& InWorld, const FSettings& InSettings, TArray<const AActor*> InIgnoredActors)
		: World(InWorld)
		, Settings(InSettings)
		, IgnoredActors(MoveTemp(InIgnoredActors))
	{
		check(Settings.TopMeters > Settings.BottomMeters);
	}

	double FWorldHeightField::HeightAt(double XMeters, double YMeters) const
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(GeoSightHeightField), /*bTraceComplex*/ true);
		for (const AActor* Actor : IgnoredActors)
		{
			Params.AddIgnoredActor(Actor);
		}

		const FVector Start(XMeters * CentimetersPerMeter, YMeters * CentimetersPerMeter, Settings.TopMeters * CentimetersPerMeter);
		const FVector End(Start.X, Start.Y, Settings.BottomMeters * CentimetersPerMeter);

		FHitResult Hit;
		if (World.LineTraceSingleByChannel(Hit, Start, End, Settings.Channel, Params))
		{
			return Hit.ImpactPoint.Z / CentimetersPerMeter;
		}

		++MissCount;
		return Settings.FallbackHeightMeters;
	}
}
