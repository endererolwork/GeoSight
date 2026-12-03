// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/ObservationTowerComponent.h"

#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Visualization/HeatmapRenderer.h"
#include "Visualization/OverlayPalette.h"
#include "Visualization/TowerMeshBuilder.h"

using namespace GeoSight;

UObservationTowerComponent::UObservationTowerComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, AccentColor(Visualization::Palette::ScenarioA)
{
	PrimaryComponentTick.bCanEverTick = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Created by Tools/Editor/create_elmadag_level.py; the engine default material is used if it is missing.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Lit(TEXT("/Game/GeoSight/Materials/M_TowerVertexColor.M_TowerVertexColor"));
	if (Lit.Succeeded())
	{
		SetMaterial(0, Lit.Object);
	}
}

void UObservationTowerComponent::SetAccentColor(const FColor& InColor)
{
	AccentColor = InColor;
	if (IsRegistered())
	{
		Rebuild();
	}
}

void UObservationTowerComponent::OnRegister()
{
	Super::OnRegister();
	Rebuild();  // the mesh is derived from the properties, so editing them re-registers and redraws
}

void UObservationTowerComponent::Rebuild()
{
	Visualization::FHeatmapMesh Tower;
	Visualization::FTowerMeshBuilder::Append(Tower, FVector::ZeroVector, AccentColor, VisualScale);
	Visualization::FHeatmapRenderer::ApplyLocal(*this, Tower, nullptr);
}
