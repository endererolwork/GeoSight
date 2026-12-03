// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObserverPost.generated.h"

class UObservationTowerComponent;
class UTerrainSnapComponent;

/**
 * A what-if observation post of scenario B, placed at run time (Play-mode
 * panel): a magenta tower that stands on the terrain below its location.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Observer Post"))
class GEOSIGHT_API AObserverPost : public AActor
{
	GENERATED_BODY()

public:
	AObserverPost();

private:
	UPROPERTY(VisibleAnywhere, Category = "GeoSight")
	TObjectPtr<UObservationTowerComponent> Tower;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight")
	TObjectPtr<UTerrainSnapComponent> TerrainSnap;
};
