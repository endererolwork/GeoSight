// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GeoSightGameMode.generated.h"

/** Flying camera (AGeoSightPawn, WASD + mouse) and the what-if player controller. */
UCLASS(NotBlueprintable)
class GEOSIGHT_API AGeoSightGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGeoSightGameMode();
};
