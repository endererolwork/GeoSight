// Copyright (c) 2026 Ender Erol. MIT License.

#include "UI/GeoSightPlayerController.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GeoSight.h"
#include "InputCoreTypes.h"
#include "Patrol/PatrolVehicle.h"
#include "Scenario/ObserverPost.h"
#include "Scenario/ScenarioComparer.h"
#include "UI/WhatIfPanel.h"

namespace
{
	constexpr double RemoveRadiusMeters = 100.0;
	constexpr float ClickRangeCentimeters = 2000000.0f;  // 20 km; the engine default is 1 km, shorter than the start view
}

AGeoSightPlayerController::AGeoSightPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
	HitResultTraceDistance = ClickRangeCentimeters;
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

	for (TActorIterator<APatrolVehicle> It(GetWorld()); It; ++It)
	{
		Patrol = *It;
		break;
	}
	if (!Patrol)
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Patrol = GetWorld()->SpawnActor<APatrolVehicle>(FVector::ZeroVector, FRotator::ZeroRotator, Parameters);
	}
	if (Patrol)
	{
		Patrol->SetComparer(Comparer);
	}

	if (GEngine && GEngine->GameViewport)
	{
		Panel = SNew(SWhatIfPanel).Controller(this).Comparer(Comparer.Get()).Patrol(Patrol.Get());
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
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AGeoSightPlayerController::ResetScenarioB);
	InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AGeoSightPlayerController::ToggleHelp);
	InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &AGeoSightPlayerController::ToggleHelp);
	InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AGeoSightPlayerController::StartPatrol);
	InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AGeoSightPlayerController::ToggleFollowPatrol);
	InputComponent->BindKey(EKeys::LeftBracket, IE_Pressed, this, &AGeoSightPlayerController::SlowerPatrol);
	InputComponent->BindKey(EKeys::RightBracket, IE_Pressed, this, &AGeoSightPlayerController::FasterPatrol);
	InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AGeoSightPlayerController::CycleWeather);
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

void AGeoSightPlayerController::ResetScenarioB()
{
	if (!Comparer)
	{
		return;
	}
	Comparer->ResetScenarioBObservers();
	for (AActor* Post : SpawnedPosts)
	{
		if (IsValid(Post))
		{
			Post->Destroy();
		}
	}
	SpawnedPosts.Reset();
	Comparer->CompareScenarios();
}

void AGeoSightPlayerController::ToggleHelp()
{
	if (Panel)
	{
		Panel->ToggleHelp();
	}
}

void AGeoSightPlayerController::StartPatrol()
{
	if (Patrol)
	{
		Patrol->DrivePatrol();
	}
}

void AGeoSightPlayerController::ToggleFollowPatrol()
{
	if (!Patrol)
	{
		return;
	}
	bFollowingPatrol = !bFollowingPatrol;
	AActor* Target = bFollowingPatrol ? static_cast<AActor*>(Patrol.Get()) : GetPawn();
	SetViewTargetWithBlend(Target, /*BlendTime*/ 0.8f, VTBlend_EaseInOut, 2.0f);
}

void AGeoSightPlayerController::SlowerPatrol()
{
	if (Patrol)
	{
		Patrol->ScalePlaybackSpeed(0.5);
	}
}

void AGeoSightPlayerController::FasterPatrol()
{
	if (Patrol)
	{
		Patrol->ScalePlaybackSpeed(2.0);
	}
}

void AGeoSightPlayerController::GeoSightPatrol()
{
	StartPatrol();
}

void AGeoSightPlayerController::GeoSightFollowPatrol()
{
	ToggleFollowPatrol();
}

void AGeoSightPlayerController::GeoSightPatrolSpeed(float Speed)
{
	if (Patrol)
	{
		Patrol->SetPlaybackSpeed(Speed);
	}
}

void AGeoSightPlayerController::CycleWeather()
{
	if (Comparer)
	{
		const int32 Next = (static_cast<int32>(Comparer->GetScenario(true).Model.Weather) + 1) % GeoSight::Detection::FWeatherConditions::Count;
		GeoSightWeather(Next);
	}
}

void AGeoSightPlayerController::GeoSightWeather(int32 Weather)
{
	if (Comparer)
	{
		const int32 Clamped = FMath::Clamp(Weather, 0, GeoSight::Detection::FWeatherConditions::Count - 1);
		Comparer->SetWeather(/*bScenarioB*/ true, static_cast<EWeatherCondition>(Clamped));
		Comparer->CompareScenarios();
	}
}

void AGeoSightPlayerController::GeoSightPlaceTower(float X, float Y)
{
	PlaceObserverAt(ToScreen(X, Y));
}

void AGeoSightPlayerController::GeoSightRemoveTower(float X, float Y)
{
	RemoveObserverAt(ToScreen(X, Y));
}

FVector2D AGeoSightPlayerController::ToScreen(float X, float Y) const
{
	int32 Width = 0;
	int32 Height = 0;
	GetViewportSize(Width, Height);
	return FVector2D(X * Width, Y * Height);
}

TOptional<FVector2D> AGeoSightPlayerController::GetCursorPosition() const
{
	float X = 0.0f;
	float Y = 0.0f;
	return !bLookMode && GetMousePosition(X, Y) ? TOptional<FVector2D>(FVector2D(X, Y)) : TOptional<FVector2D>();
}

void AGeoSightPlayerController::PlaceObserverUnderCursor()
{
	if (const TOptional<FVector2D> Cursor = GetCursorPosition())
	{
		PlaceObserverAt(*Cursor);
	}
}

void AGeoSightPlayerController::RemoveObserverUnderCursor()
{
	if (const TOptional<FVector2D> Cursor = GetCursorPosition())
	{
		RemoveObserverAt(*Cursor);
	}
}

void AGeoSightPlayerController::PlaceObserverAt(const FVector2D& ScreenPosition)
{
	FHitResult Hit;
	if (!Comparer || !GetHitResultAtScreenPosition(ScreenPosition, ECC_Visibility, /*bTraceComplex*/ true, Hit))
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

void AGeoSightPlayerController::RemoveObserverAt(const FVector2D& ScreenPosition)
{
	FHitResult Hit;
	if (!Comparer || !GetHitResultAtScreenPosition(ScreenPosition, ECC_Visibility, /*bTraceComplex*/ true, Hit))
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
	// The viewport captures the mouse when Play starts and while a button is held;
	// without this, that would turn the camera in edit mode as well.
	ResetIgnoreLookInput();
	SetIgnoreLookInput(!bLookMode);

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
