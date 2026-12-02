// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "LineOfSightDebugComponent.generated.h"

/**
 * Visualises line of sight from its owner (the observer) to a set of target
 * actors, in the editor viewport and in Play:
 *   green  = target visible,
 *   red    = eye -> first obstruction, then grey to the hidden target.
 *
 * Only presentation lives here; the visibility answer comes from
 * FLineOfSightService over FWorldLineOfSightQuery (Cesium terrain collision).
 */
UCLASS(ClassGroup = (GeoSight), meta = (BlueprintSpawnableComponent, DisplayName = "Line Of Sight Debug"))
class GEOSIGHT_API ULineOfSightDebugComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULineOfSightDebugComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void DrawSightLines() const;

	/** Actors the owner tries to see. Pick them in the Details panel. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Line Of Sight")
	TArray<TObjectPtr<AActor>> Targets;

	/** Observer eye height above the owner's location, in metres. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Line Of Sight", meta = (ClampMin = "0.0", Units = "Meters"))
	double ObserverEyeHeightMeters = 1.8;

	/** Height above each target's location that must be visible, in metres. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Line Of Sight", meta = (ClampMin = "0.0", Units = "Meters"))
	double TargetHeightMeters = 1.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Line Of Sight")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Debug", meta = (ClampMin = "1.0"))
	float LineThickness = 8.0f;
};
