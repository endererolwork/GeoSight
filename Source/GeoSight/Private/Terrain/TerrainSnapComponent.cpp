// Copyright (c) 2026 Ender Erol. MIT License.

#include "Terrain/TerrainSnapComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Terrain/WorldHeightField.h"

using namespace GeoSight;

namespace
{
	constexpr double CentimetersPerMeter = 100.0;
	constexpr float CheckIntervalSeconds = 1.0f;
	constexpr double ToleranceMeters = 0.1;
}

UTerrainSnapComponent::UTerrainSnapComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = CheckIntervalSeconds;  // one line trace per check
	bTickInEditor = true;
}

void UTerrainSnapComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!SnapToTerrain())
	{
		bHiddenUntilSnapped = true;
		GetOwner()->SetActorHiddenInGame(true);
	}
}

void UTerrainSnapComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (SnapToTerrain() && bHiddenUntilSnapped)
	{
		bHiddenUntilSnapped = false;
		GetOwner()->SetActorHiddenInGame(false);
	}
}

bool UTerrainSnapComponent::SnapToTerrain()
{
	const UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner)
	{
		return false;
	}

	const FVector Location = Owner->GetActorLocation();
	const Terrain::FWorldHeightField Ground(*World, Terrain::FWorldHeightField::FSettings{}, {Owner});
	const TOptional<double> Height = Ground.TryHeightAt(Location.X / CentimetersPerMeter, Location.Y / CentimetersPerMeter);
	if (!Height)
	{
		return false;
	}

	const double TargetZ = (*Height + HeightAboveGroundMeters) * CentimetersPerMeter;
	if (FMath::Abs(TargetZ - Location.Z) > ToleranceMeters * CentimetersPerMeter)
	{
		Owner->SetActorLocation(FVector(Location.X, Location.Y, TargetZ));  // a globe anchor follows the actor
	}
	return true;
}
