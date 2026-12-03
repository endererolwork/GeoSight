// Copyright (c) 2026 Ender Erol. MIT License.

#include "Scenario/ObserverPost.h"

#include "Terrain/TerrainSnapComponent.h"
#include "Visualization/ObservationTowerComponent.h"
#include "Visualization/OverlayPalette.h"

AObserverPost::AObserverPost()
{
	PrimaryActorTick.bCanEverTick = false;

	Tower = CreateDefaultSubobject<UObservationTowerComponent>(TEXT("Tower"));
	Tower->SetAccentColor(GeoSight::Visualization::Palette::ScenarioB);
	RootComponent = Tower;

	TerrainSnap = CreateDefaultSubobject<UTerrainSnapComponent>(TEXT("TerrainSnap"));
}
