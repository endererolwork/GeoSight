// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GeoSightPlayerController.generated.h"

class APatrolVehicle;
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
 *   P               drive the patrol along B's least-visible route (again: restart)
 *   F               follow the patrol with the camera, or fly again
 *   [ / ]           play the patrol slower / faster
 *   V               change B's weather: clear, haze, night, fog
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
	void StartPatrol();
	void ToggleFollowPatrol();
	void SlowerPatrol();
	void FasterPatrol();
	void CycleWeather();
	bool IsFollowingPatrol() const { return bFollowingPatrol; }

	/** Console commands for scripted demos: click at a share of the viewport, (0, 0) top left to (1, 1) bottom right. */
	UFUNCTION(Exec)
	void GeoSightPlaceTower(float X, float Y);
	UFUNCTION(Exec)
	void GeoSightRemoveTower(float X, float Y);

	/** Console commands for recording the patrol: start it, follow it, set the playback speed (1 = real time). */
	UFUNCTION(Exec)
	void GeoSightPatrol();
	UFUNCTION(Exec)
	void GeoSightFollowPatrol();
	UFUNCTION(Exec)
	void GeoSightPatrolSpeed(float Speed);
	/** 0 clear, 1 haze, 2 night, 3 fog. */
	UFUNCTION(Exec)
	void GeoSightWeather(int32 Weather);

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

	/** The level's patrol vehicle, or one spawned at Play. */
	UPROPERTY(Transient)
	TObjectPtr<APatrolVehicle> Patrol;

	/** Posts this controller spawned; destroyed again when removed. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> SpawnedPosts;

	TSharedPtr<SWhatIfPanel> Panel;
	bool bLookMode = false;
	bool bFollowingPatrol = false;
};
