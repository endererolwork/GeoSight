// Copyright (c) 2026 Ender Erol. MIT License.

#include "UI/GeoSightPlayerController.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GeoSight.h"
#include "InputCoreTypes.h"
#include "Scenario/ObserverPost.h"
#include "Scenario/ScenarioComparer.h"
#include "UI/WhatIfPanel.h"

namespace
{
	constexpr double RemoveRadiusMeters = 150.0;
}

AGeoSightPlayerController::AGeoSightPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
}

void AGeoSightPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	for (TActorIterator<AScenarioComparer> It(GetWorld()); It; ++It)
	{
		Comparer = *It;
		break;
	}
	if (!Comparer)
	{
		UE_LOG(LogGeoSight, Warning, TEXT("No Scenario Comparer in the level: the what-if panel is read-only."));
	}

	if (GEngine && GEngine->GameViewport)
	{
		Panel = SNew(SWhatIfPanel).Controller(this).Comparer(Comparer.Get());
		GEngine->GameViewport->AddViewportWidgetContent(Panel.ToSharedRef());
	}
	ApplyInputMode();
}

void AGeoSightPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Panel && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
	}
	Panel.Reset();
	Super::EndPlay(Reason);
}

void AGeoSightPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AGeoSightPlayerController::PlaceObserverUnderCursor);
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AGeoSightPlayerController::RemoveObserverUnderCursor);
	InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AGeoSightPlayerController::ToggleLookMode);
	InputComponent->BindKey(EKeys::C, IE_Pressed, this, &AGeoSightPlayerController::CompareScenarios);
	InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AGeoSightPlayerController::ShowScenarioA);
	InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AGeoSightPlayerController::ShowScenarioB);
	InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AGeoSightPlayerController::ShowDifference);
}

void AGeoSightPlayerController::CompareScenarios()
{
	if (Comparer)
	{
		Comparer->CompareScenarios();
	}
}

void AGeoSightPlayerController::SetDetectionHalfRange(double Meters)
{
	if (Comparer)
	{
		Comparer->SetDetectionHalfRange(/*bScenarioB*/ true, Meters);
		Comparer->CompareScenarios();
	}
}

void AGeoSightPlayerController::SetExposureWeight(double Weight)
{
	if (Comparer)
	{
		Comparer->SetExposureWeight(/*bScenarioB*/ true, Weight);
		Comparer->CompareScenarios();
	}
}

void AGeoSightPlayerController::ShowScenarioA()
{
	if (Comparer)
	{
		Comparer->SetView(EScenarioView::ScenarioA);
	}
}

void AGeoSightPlayerController::ShowScenarioB()
{
	if (Comparer)
	{
		Comparer->SetView(EScenarioView::ScenarioB);
	}
}

void AGeoSightPlayerController::ShowDifference()
{
	if (Comparer)
	{
		Comparer->SetView(EScenarioView::Difference);
	}
}

void AGeoSightPlayerController::PlaceObserverUnderCursor()
{
	FHitResult Hit;
	if (bLookMode || !Comparer || !GetHitResultUnderCursor(ECC_Visibility, /*bTraceComplex*/ false, Hit))
	{
		return;
	}

	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AObserverPost* Post = GetWorld()->SpawnActor<AObserverPost>(Hit.ImpactPoint, FRotator::ZeroRotator, Parameters);
	if (Post)
	{
		SpawnedPosts.Add(Post);
		Comparer->AddObserver(/*bScenarioB*/ true, Post);
		Comparer->CompareScenarios();  // only the new post is estimated
	}
}

void AGeoSightPlayerController::RemoveObserverUnderCursor()
{
	FHitResult Hit;
	if (bLookMode || !Comparer || !GetHitResultUnderCursor(ECC_Visibility, /*bTraceComplex*/ false, Hit))
	{
		return;
	}

	AActor* Removed = Comparer->RemoveObserverNear(/*bScenarioB*/ true, Hit.ImpactPoint, RemoveRadiusMeters);
	if (!Removed)
	{
		return;
	}
	if (SpawnedPosts.Remove(Removed) > 0)
	{
		Removed->Destroy();  // level actors (e.g. the marker) are only taken out of the scenario
	}
	Comparer->CompareScenarios();
}

void AGeoSightPlayerController::ToggleLookMode()
{
	bLookMode = !bLookMode;
	ApplyInputMode();
}

void AGeoSightPlayerController::ApplyInputMode()
{
	if (bLookMode)
	{
		bShowMouseCursor = false;
		SetInputMode(FInputModeGameOnly());
	}
	else
	{
		bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
}
