// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GeoSightPlayerController.generated.h"

class AScenarioComparer;
class SWhatIfPanel;

/**
 * Play-mode what-if tool. Edits scenario B of the level's AScenarioComparer:
 *
 *   Left click      place an observation post on the terrain under the cursor
 *   Right click     remove the post of scenario B nearest to the cursor
 *   Tab             toggle look mode (mouse look, WASD fly) / edit mode (cursor)
 *   C               compare scenarios
 *   1 / 2 / 3       show scenario A / scenario B / difference
 *   R               reset the posts of scenario B to those of A
 *   H / F1          show or hide the guide (keys, colours, terms)
 *
 * Flying is in AGeoSightPawn (WASD, E / Q, Shift).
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
	void ResetScenarioB();
	void ToggleHelp();

	/** Console commands for scripted demos: click at a share of the viewport, (0, 0) top left to (1, 1) bottom right. */
	UFUNCTION(Exec)
	void GeoSightPlaceTower(float X, float Y);
	UFUNCTION(Exec)
	void GeoSightRemoveTower(float X, float Y);

	/** Look mode: the mouse turns the camera. Otherwise it is a cursor that places posts. */
	bool IsLookMode() const { return bLookMode; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void SetupInputComponent() override;

private:
	void PlaceObserverUnderCursor();
	void RemoveObserverUnderCursor();
	void PlaceObserverAt(const FVector2D& ScreenPosition);
	void RemoveObserverAt(const FVector2D& ScreenPosition);
	TOptional<FVector2D> GetCursorPosition() const;
	FVector2D ToScreen(float X, float Y) const;
	void ToggleLookMode();
	void ApplyInputMode();

	UPROPERTY(Transient)
	TObjectPtr<AScenarioComparer> Comparer;

	/** Posts this controller spawned; destroyed again when removed. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedPosts;

	TSharedPtr<SWhatIfPanel> Panel;
	bool bLookMode = false;
};
