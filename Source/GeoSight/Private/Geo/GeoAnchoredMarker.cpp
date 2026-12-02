// Copyright (c) 2026 Ender Erol. MIT License.

#include "Geo/GeoAnchoredMarker.h"

#include "CesiumGlobeAnchorComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GeoSight.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The engine cube is 100 cm per edge. */
	constexpr float EngineCubeEdgeCentimeters = 100.0f;
	constexpr float CentimetersPerMeter = 100.0f;
}

AGeoAnchoredMarker::AGeoAnchoredMarker()
{
	PrimaryActorTick.bCanEverTick = false;

	MarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MarkerMesh"));
	MarkerMesh->SetMobility(EComponentMobility::Movable); // Globe anchors move the root.
	MarkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = MarkerMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		MarkerMesh->SetStaticMesh(CubeMesh.Object);
	}

	GlobeAnchor = CreateDefaultSubobject<UCesiumGlobeAnchorComponent>(TEXT("GlobeAnchor"));
}

void AGeoAnchoredMarker::SetGeodeticPosition(double InLatitude, double InLongitude, double InHeightMeters)
{
	Latitude = FMath::Clamp(InLatitude, -90.0, 90.0);
	Longitude = FMath::Clamp(InLongitude, -180.0, 180.0);
	HeightMeters = InHeightMeters;
	ApplyGeodeticPosition();
}

void AGeoAnchoredMarker::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMarkerSize();
	ApplyGeodeticPosition();
}

void AGeoAnchoredMarker::BeginPlay()
{
	Super::BeginPlay();
	ApplyGeodeticPosition();
}

#if WITH_EDITOR
void AGeoAnchoredMarker::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	ApplyMarkerSize();
	ApplyGeodeticPosition();
}
#endif

void AGeoAnchoredMarker::ApplyGeodeticPosition()
{
	if (!IsValid(GlobeAnchor))
	{
		return;
	}

	// Cesium expects (X = longitude, Y = latitude, Z = ellipsoidal height in metres).
	GlobeAnchor->MoveToLongitudeLatitudeHeight(FVector(Longitude, Latitude, HeightMeters));

	UE_LOG(LogGeoSight, Verbose, TEXT("%s anchored at lat %.5f, lon %.5f, h %.1f m"),
		*GetName(), Latitude, Longitude, HeightMeters);
}

void AGeoAnchoredMarker::ApplyMarkerSize()
{
	if (!IsValid(MarkerMesh))
	{
		return;
	}

	const float Scale = (MarkerSizeMeters * CentimetersPerMeter) / EngineCubeEdgeCentimeters;
	MarkerMesh->SetRelativeScale3D(FVector(Scale));
}
