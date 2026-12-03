// Copyright (c) 2026 Ender Erol. MIT License.

#include "UI/GeoSightPawn.h"

#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"

namespace
{
	const FName MoveForwardAxis(TEXT("GeoSight_MoveForward"));
	const FName MoveRightAxis(TEXT("GeoSight_MoveRight"));
	const FName MoveUpAxis(TEXT("GeoSight_MoveUp"));
	const FName TurnAxis(TEXT("GeoSight_Turn"));
	const FName LookUpAxis(TEXT("GeoSight_LookUp"));

	// Full speed in about a third of a second, stop in half of that, at any speed.
	constexpr double AccelerationPerSpeed = 3.0;
	constexpr double DecelerationPerSpeed = 6.0;

	void AddAxisMappingsOnce()
	{
		static bool bAdded = false;
		if (bAdded)
		{
			return;
		}
		bAdded = true;

		const auto Add = [](const FName& Axis, const FKey& Key, float Scale)
		{
			UPlayerInput::AddEngineDefinedAxisMapping(FInputAxisKeyMapping(Axis, Key, Scale));
		};
		Add(MoveForwardAxis, EKeys::W, 1.0f);
		Add(MoveForwardAxis, EKeys::Up, 1.0f);
		Add(MoveForwardAxis, EKeys::S, -1.0f);
		Add(MoveForwardAxis, EKeys::Down, -1.0f);
		Add(MoveRightAxis, EKeys::D, 1.0f);
		Add(MoveRightAxis, EKeys::Right, 1.0f);
		Add(MoveRightAxis, EKeys::A, -1.0f);
		Add(MoveRightAxis, EKeys::Left, -1.0f);
		Add(MoveUpAxis, EKeys::E, 1.0f);
		Add(MoveUpAxis, EKeys::SpaceBar, 1.0f);
		Add(MoveUpAxis, EKeys::Q, -1.0f);
		Add(MoveUpAxis, EKeys::LeftControl, -1.0f);
		Add(TurnAxis, EKeys::MouseX, 1.0f);
		Add(LookUpAxis, EKeys::MouseY, -1.0f);
	}
}

AGeoSightPawn::AGeoSightPawn(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.DoNotCreateDefaultSubobject(ADefaultPawn::MeshComponentName))  // just a camera
{
	PrimaryActorTick.bCanEverTick = true;
	bAddDefaultMovementBindings = false;
	ApplySpeed(/*bBoost*/ false);
}

void AGeoSightPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (const APlayerController* Player = Cast<APlayerController>(Controller))
	{
		ApplySpeed(Player->IsInputKeyDown(EKeys::LeftShift) || Player->IsInputKeyDown(EKeys::RightShift));
	}
}

void AGeoSightPawn::ApplySpeed(bool bBoost)
{
	if (UFloatingPawnMovement* Movement = Cast<UFloatingPawnMovement>(GetMovementComponent()))
	{
		const double Speed = SpeedMetersPerSecond * 100.0 * (bBoost ? BoostFactor : 1.0);
		Movement->MaxSpeed = Speed;
		Movement->Acceleration = Speed * AccelerationPerSpeed;
		Movement->Deceleration = Speed * DecelerationPerSpeed;
	}
}

void AGeoSightPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	AddAxisMappingsOnce();
	PlayerInputComponent->BindAxis(MoveForwardAxis, this, &ADefaultPawn::MoveForward);
	PlayerInputComponent->BindAxis(MoveRightAxis, this, &ADefaultPawn::MoveRight);
	PlayerInputComponent->BindAxis(MoveUpAxis, this, &ADefaultPawn::MoveUp_World);
	PlayerInputComponent->BindAxis(TurnAxis, this, &APawn::AddControllerYawInput);
	PlayerInputComponent->BindAxis(LookUpAxis, this, &APawn::AddControllerPitchInput);
}
