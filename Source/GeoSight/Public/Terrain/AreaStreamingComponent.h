// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "AreaStreamingComponent.generated.h"

/**
 * Keeps the Cesium terrain under an area loaded whatever the player looks at.
 * Cesium streams and keeps only the tiles that some camera sees, and tiles
 * that are not loaded have no collision, so visibility results would depend
 * on the player's view. This registers one extra, fixed camera that looks
 * straight down on the area: it renders nothing, it only selects tiles.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight))
class GEOSIGHT_API UAreaStreamingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Starts (or moves) the coverage. Positions are Unreal world centimetres. */
	void Cover(const FVector& Center, double HalfExtentMeters);

	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** Pixels of the virtual camera over the area; more pixels select finer tiles. */
	UPROPERTY(EditAnywhere, Category = "GeoSight", meta = (ClampMin = "256", ClampMax = "8192"))
	int32 Resolution = 2048;

	int32 CameraId = INDEX_NONE;
};
