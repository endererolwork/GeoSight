// Copyright (c) 2026 Ender Erol. MIT License.

#include "Scenario/ObserverPost.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr double PostDiameterMeters = 8.0;
	constexpr double PostHeightMeters = 40.0;
}

AObserverPost::AObserverPost()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	// Created by Tools/Editor/create_elmadag_level.py; the engine default material is used if it is missing.
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Emissive(TEXT("/Game/GeoSight/Materials/M_MarkerEmissive.M_MarkerEmissive"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetStaticMesh(Cylinder.Object);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	// The engine cylinder is 1 m x 1 m with its pivot at the centre: stand it on the ground.
	Mesh->SetRelativeScale3D(FVector(PostDiameterMeters, PostDiameterMeters, PostHeightMeters));
	Mesh->SetRelativeLocation(FVector(0.0, 0.0, PostHeightMeters * 50.0));
	if (Emissive.Succeeded())
	{
		Mesh->SetMaterial(0, Emissive.Object);
	}

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Mesh->SetupAttachment(Root);
}
