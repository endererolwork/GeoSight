// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObserverPost.generated.h"

class UStaticMeshComponent;

/**
 * A what-if observation post placed at run time (Play-mode panel). Only a
 * visible marker: the observer stands on the ground below its location.
 * No collision, so it never blocks the sight lines it stands for.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Observer Post"))
class GEOSIGHT_API AObserverPost : public AActor
{
	GENERATED_BODY()

public:
	AObserverPost();

private:
	UPROPERTY(VisibleAnywhere, Category = "GeoSight")
	TObjectPtr<UStaticMeshComponent> Mesh;
};
