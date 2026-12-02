// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GeoSightPlayerController.generated.h"

class AScenarioComparer;
class SWidget;

/**
 * Play-mode what-if tool. Edits scenario B of the level's AScenarioComparer:
 *
 *   Left click      place an observation post on the terrain under the cursor
 *   Right click     remove the post of scenario B nearest to the cursor
 *   Tab             toggle look mode (mouse look, WASD fly) / edit mode (cursor)
 *   C               compare scenarios
 *   1 / 2 / 3       show scenario A / scenario B / difference
 *
 * A Slate panel shows coverage and route exposure of A and B and has
 * sliders for B's detection range and route exposure weight.
 */
UCLASS(NotBlueprintable)
class GEOSIGHT_API AGeoSightPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AGeoSightPlayerController();

	void CompareScenarios();
	void SetDetectionHalfRange(double Meters);
	void SetExposureWeight(double Weight);
	void ShowScenarioA();
	void ShowScenarioB();
	void ShowDifference();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupInputComponent() override;

private:
	void PlaceObserverUnderCursor();
	void RemoveObserverUnderCursor();
	void ToggleLookMode();
	void ApplyInputMode();

	UPROPERTY(Transient)
	TObjectPtr<AScenarioComparer> Comparer;

	/** Posts this controller spawned; destroyed again when removed. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedPosts;

	TSharedPtr<SWidget> Panel;
	bool bLookMode = false;
};
