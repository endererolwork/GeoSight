// Copyright (c) 2026 Ender Erol. MIT License.

#include "UI/GeoSightGameMode.h"

#include "UI/GeoSightPawn.h"
#include "UI/GeoSightPlayerController.h"

AGeoSightGameMode::AGeoSightGameMode()
{
	DefaultPawnClass = AGeoSightPawn::StaticClass();
	PlayerControllerClass = AGeoSightPlayerController::StaticClass();
}
