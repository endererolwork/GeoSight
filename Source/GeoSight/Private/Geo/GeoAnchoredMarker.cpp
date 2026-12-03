// Copyright (c) 2026 Ender Erol. MIT License.

#include "Geo/GeoAnchoredMarker.h"

#include "CesiumGeoreference.h"
#include "CesiumGlobeAnchorComponent.h"
#include "Geo/GeoreferenceConverter.h"
#include "GeoSight.h"
#include "Terrain/TerrainSnapComponent.h"
#include "Visualization/ObservationTowerComponent.h"
#include "Visualization/OverlayPalette.h"

using GeoSight::Geo::FGeodeticPosition;

AGeoAnchoredMarker::AGeoAnchoredMarker()
{
	PrimaryActorTick.bCanEverTick = false;

	const FGeodeticPosition Default = GeoSight::Geo::ElmadagDefault();
	Latitude = Default.GetLatitude();
	Longitude = Default.GetLongitude();
	HeightMeters = Default.GetHeightMeters();

	Tower = CreateDefaultSubobject<UObservationTowerComponent>(TEXT("Tower"));
	Tower->SetMobility(EComponentMobility::Movable); // Globe anchors move the root.
	Tower->SetAccentColor(GeoSight::Visualization::Palette::ScenarioA);
	RootComponent = Tower;

	GlobeAnchor = CreateDefaultSubobject<UCesiumGlobeAnchorComponent>(TEXT("GlobeAnchor"));
	TerrainSnap = CreateDefaultSubobject<UTerrainSnapComponent>(TEXT("TerrainSnap"));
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
	TerrainSnap->SnapToTerrain();  // retried by the component until the tiles are there

	UE_LOG(LogGeoSight, Verbose, TEXT("%s anchored at %s"), *GetName(), *Position.ToString());
}
