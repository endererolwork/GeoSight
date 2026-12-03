// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DefaultPawn.h"
#include "GeoSightPawn.generated.h"

/**
 * Flying camera sized for kilometres of terrain: three times the speed of
 * ADefaultPawn, and five times that while Shift is held. Own key bindings,
 * because the engine's defaults also use C (compare) to fly down.
 *
 *   W A S D / arrows   fly        E, Space   up        Q, Ctrl   down
 */
UCLASS(NotBlueprintable)
class GEOSIGHT_API AGeoSightPawn : public ADefaultPawn
{
	GENERATED_BODY()

public:
	AGeoSightPawn(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void ApplySpeed(bool bBoost);

	UPROPERTY(EditAnywhere, Category = "GeoSight", meta = (ClampMin = "1.0", Units = "MetersPerSecond"))
	double SpeedMetersPerSecond = 36.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight", meta = (ClampMin = "1.0"))
	double BoostFactor = 5.0;
};
