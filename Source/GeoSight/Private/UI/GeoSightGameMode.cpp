// Copyright (c) 2026 Ender Erol. MIT License.

#include "UI/GeoSightGameMode.h"

#include "GameFramework/DefaultPawn.h"
#include "UI/GeoSightPlayerController.h"

AGeoSightGameMode::AGeoSightGameMode()
{
	DefaultPawnClass = ADefaultPawn::StaticClass();
	PlayerControllerClass = AGeoSightPlayerController::StaticClass();
}
