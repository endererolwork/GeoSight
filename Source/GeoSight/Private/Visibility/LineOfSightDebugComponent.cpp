// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/LineOfSightDebugComponent.h"

#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Visibility/LineOfSightService.h"
#include "Visibility/WorldLineOfSightQuery.h"

using GeoSight::Visibility::FLineOfSightResult;
using GeoSight::Visibility::FLineOfSightService;
using GeoSight::Visibility::FSightHeights;
using GeoSight::Visibility::FSightLine;
using GeoSight::Visibility::FWorldLineOfSightQuery;

namespace
{
	const FColor VisibleColor = FColor::Green;
	const FColor BlockedColor = FColor::Red;
	const FColor HiddenTailColor = FColor(90, 90, 90);
}

ULineOfSightDebugComponent::ULineOfSightDebugComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	bTickInEditor = true; // Draw in the editor viewport too, not only in Play.
}

void ULineOfSightDebugComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	DrawSightLines();
}

void ULineOfSightDebugComponent::DrawSightLines() const
{
	const UWorld* World = GetWorld();
	const AActor* Observer = GetOwner();
	if (!World || !Observer)
	{
		return;
	}

	const FSightHeights Heights{ObserverEyeHeightMeters, TargetHeightMeters};

	for (const AActor* Target : Targets)
	{
		if (!IsValid(Target))
		{
			continue;
		}

		// Neither end may block its own sight line.
		const FWorldLineOfSightQuery Query(*World, TraceChannel, {Observer, Target});
		const FLineOfSightService Service(Query);

		const FSightLine SightLine(
			FWorldLineOfSightQuery::CentimetersToMeters(Observer->GetActorLocation()),
			FWorldLineOfSightQuery::CentimetersToMeters(Target->GetActorLocation()),
			Heights);

		const FLineOfSightResult Result = Service.Evaluate(SightLine);

		const FVector Eye = FWorldLineOfSightQuery::MetersToCentimeters(SightLine.GetEyePointMeters());
		const FVector Aim = FWorldLineOfSightQuery::MetersToCentimeters(SightLine.GetTargetPointMeters());

		if (Result.IsVisible())
		{
			DrawDebugLine(World, Eye, Aim, VisibleColor, false, -1.0f, 0, LineThickness);
		}
		else
		{
			const FVector Block = FWorldLineOfSightQuery::MetersToCentimeters(Result.GetBlockingPointMeters());
			DrawDebugLine(World, Eye, Block, BlockedColor, false, -1.0f, 0, LineThickness);
			DrawDebugLine(World, Block, Aim, HiddenTailColor, false, -1.0f, 0, LineThickness * 0.5f);
			DrawDebugPoint(World, Block, LineThickness * 3.0f, BlockedColor, false, -1.0f);
		}
	}
}
