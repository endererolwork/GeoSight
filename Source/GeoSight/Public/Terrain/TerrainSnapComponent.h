// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "TerrainSnapComponent.generated.h"

/**
 * Keeps its owner standing on the streamed terrain: traces straight down
 * through the owner's position now and then and moves it to the ground.
 * Terrain tiles load after Play starts and are refined as the camera gets
 * closer, so one trace at BeginPlay would leave the actor floating or sunk.
 * In Play the owner stays hidden until the ground below it is known.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight))
class GEOSIGHT_API UTerrainSnapComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTerrainSnapComponent();

	/** Returns false while no terrain is loaded below the owner. */
	bool SnapToTerrain();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Distance between the ground and the owner's origin. */
	UPROPERTY(EditAnywhere, Category = "GeoSight", meta = (Units = "Meters"))
	double HeightAboveGroundMeters = 0.0;

	bool bHiddenUntilSnapped = false;
};
