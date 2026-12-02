// Copyright (c) 2026 Ender Erol. MIT License.

#include "Geo/GeoAnchoredMarker.h"

#include "CesiumGeoreference.h"
#include "CesiumGlobeAnchorComponent.h"
#include "Geo/GeoreferenceConverter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GeoSight.h"
#include "UObject/ConstructorHelpers.h"

using GeoSight::Geo::FGeodeticPosition;

namespace
{
	/** The engine cube is 100 cm per edge. */
	constexpr float EngineCubeEdgeCentimeters = 100.0f;
	constexpr float CentimetersPerMeter = 100.0f;
}

AGeoAnchoredMarker::AGeoAnchoredMarker()
{
	PrimaryActorTick.bCanEverTick = false;

	const FGeodeticPosition Default = GeoSight::Geo::ElmadagDefault();
	Latitude = Default.GetLatitude();
	Longitude = Default.GetLongitude();
	HeightMeters = Default.GetHeightMeters();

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

void AGeoAnchoredMarker::SetGeodeticPosition(const FGeodeticPosition& InPosition)
{
	Latitude = InPosition.GetLatitude();
	Longitude = InPosition.GetLongitude();
	HeightMeters = InPosition.GetHeightMeters();
	ApplyGeodeticPosition();
}

FGeodeticPosition AGeoAnchoredMarker::GetGeodeticPosition() const
{
	return FGeodeticPosition::MakeClamped(Latitude, Longitude, HeightMeters);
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

	// Bind to the level's georeference explicitly; letting the anchor resolve a "default" one
	// can spawn a second georeference at Cesium's default origin and anchor against that.
	if (GlobeAnchor->GetGeoreference().IsNull())
	{
		ACesiumGeoreference* Georeference = GeoSight::Geo::FGeoreferenceConverter::FindLevelGeoreference(GetWorld());
		if (!Georeference)
		{
			return;  // not loaded yet (or no Cesium level): keep the serialized transform
		}
		GlobeAnchor->SetGeoreference(Georeference);
	}

	const FGeodeticPosition Position = GetGeodeticPosition();
	GlobeAnchor->MoveToLongitudeLatitudeHeight(Position.ToLongitudeLatitudeHeight());

	UE_LOG(LogGeoSight, Verbose, TEXT("%s anchored at %s"), *GetName(), *Position.ToString());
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
