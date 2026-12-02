// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/WorldLineOfSightQuery.h"

#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace GeoSight::Visibility
{
	FWorldLineOfSightQuery::FWorldLineOfSightQuery(const UWorld& InWorld, ECollisionChannel InChannel, TArray<const AActor*> InIgnoredActors)
		: World(InWorld)
		, Channel(InChannel)
		, IgnoredActors(MoveTemp(InIgnoredActors))
	{
	}

	FLineOfSightResult FWorldLineOfSightQuery::Trace(const FVector& FromMeters, const FVector& ToMeters) const
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(GeoSightLineOfSight), /*bTraceComplex*/ true);
		for (const AActor* Actor : IgnoredActors)
		{
			Params.AddIgnoredActor(Actor);
		}

		FHitResult Hit;
		const bool bBlocked = World.LineTraceSingleByChannel(
			Hit, MetersToCentimeters(FromMeters), MetersToCentimeters(ToMeters), Channel, Params);

		return bBlocked
			? FLineOfSightResult::Blocked(CentimetersToMeters(Hit.ImpactPoint))
			: FLineOfSightResult::Visible();
	}
}
