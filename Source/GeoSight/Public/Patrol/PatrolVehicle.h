// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Detection/LogisticDetectionModel.h"
#include "Detection/WeatherDetectionModel.h"
#include "Patrol/PatrolSimulation.h"
#include "Patrol/PointExposure.h"
#include "Terrain/MemoizedHeightField.h"
#include "Terrain/WorldHeightField.h"
#include "Visibility/WorldLineOfSightQuery.h"
#include "PatrolVehicle.generated.h"

class AScenarioComparer;
class UCameraComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;
class USpringArmComponent;

/** What the Play-mode panel shows about the patrol; also in the Details panel (Last Run). */
USTRUCT()
struct GEOSIGHT_API FPatrolStatus
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Patrol")
	bool bHasRun = false;

	UPROPERTY(VisibleAnywhere, Category = "Patrol")
	bool bFinished = false;

	UPROPERTY(VisibleAnywhere, Category = "Patrol")
	bool bDetected = false;

	/** 0..1; detected at 1. */
	UPROPERTY(VisibleAnywhere, Category = "Patrol")
	double MeterLevel = 0.0;

	/** Chance of being seen at the current position. */
	UPROPERTY(VisibleAnywhere, Category = "Patrol")
	double SeenProbability = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Patrol")
	int32 TowersInSight = 0;

	UPROPERTY(VisibleAnywhere, Category = "Patrol")
	int32 Towers = 0;

	UPROPERTY(VisibleAnywhere, Category = "Patrol", meta = (Units = "Meters"))
	double DistanceMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Patrol", meta = (Units = "Meters"))
	double LengthMeters = 0.0;

	/** Expected metres driven in sight. */
	UPROPERTY(VisibleAnywhere, Category = "Patrol", meta = (Units = "Meters"))
	double ExposedMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Patrol", meta = (Units = "Meters"))
	double DetectedAtMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Patrol", meta = (Units = "Seconds"))
	double DetectedAfterSeconds = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Patrol")
	double PlaybackSpeed = 1.0;
};

/**
 * A patrol vehicle that drives scenario B's least-visible route in Play
 * against B's towers and shows the moment it is detected: a detection meter,
 * sight lines from the towers that see it, the driven trail in green (unseen)
 * or red (seen), and a red beacon where it was detected.
 *
 * All decisions are in GeoSight::Patrol::FPatrolSimulation (GeoSightCore);
 * this actor builds the engine adapters, ticks the simulation and draws.
 * The player controller spawns one if the level has none.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Patrol Vehicle"))
class GEOSIGHT_API APatrolVehicle : public AActor
{
	GENERATED_BODY()

public:
	APatrolVehicle();

	void SetComparer(AScenarioComparer* InComparer) { Comparer = InComparer; }

	/** Starts (or restarts) the drive. False when there is no route yet (compare first). */
	bool StartPatrol();

	/** Button for Play and Simulate: drive scenario B's route now. */
	UFUNCTION(CallInEditor, Category = "GeoSight")
	void DrivePatrol();
	void StopPatrol();

	/** Multiplies the playback speed (clamped to 1/4 .. 16). The result does not depend on it. */
	void ScalePlaybackSpeed(double Factor);
	void SetPlaybackSpeed(double Speed);

	const FPatrolStatus& GetStatus() const { return Status; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	void UpdateVehicle();
	void DrawTrail();
	void DrawSightLines();
	void DrawBeacon();
	void UpdateStatus();
	UMaterialInterface* GetMaterial() const;

	// --- Patrol ---------------------------------------------------------

	/** Where the route and the towers come from (scenario B). Found in the level when empty. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Patrol")
	TObjectPtr<AScenarioComparer> Comparer;

	/** Ground speed. 12 m/s is about 43 km/h on rough ground. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Patrol", meta = (ClampMin = "0.5", UIMax = "40.0", Units = "MetersPerSecond"))
	double SpeedMetersPerSecond = 12.0;

	/** Seconds in plain view of a sharp sensor until the vehicle counts as detected. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Patrol", meta = (ClampMin = "0.1", UIMax = "20.0", Units = "Seconds"))
	double SecondsToDetect = 4.0;

	/** How fast the detection meter empties out of sight, per second. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Patrol", meta = (ClampMin = "0.0", UIMax = "1.0"))
	double DrainPerSecond = 0.15;

	/** Height of the part the towers have to see (roof of a light truck). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Patrol", meta = (ClampMin = "0.1", UIMax = "5.0", Units = "Meters"))
	double TargetHeightMeters = 2.5;

	/** Plays the drive faster or slower than real time; the result does not depend on it. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Patrol", meta = (ClampMin = "0.25", ClampMax = "16.0"))
	double PlaybackSpeed = 1.0;

	// --- Display --------------------------------------------------------

	/** Opaque vertex-colour material (the route material). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	TObjectPtr<UMaterialInterface> Material;

	/** Drawn this many times larger than life so it can be followed from far away. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "1.0", UIMax = "20.0"))
	double VehicleScale = 5.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "1.0", Units = "Meters"))
	double TrailWidthMeters = 18.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0.0", Units = "Meters"))
	double HoverMeters = 15.0;  // above both route lines of the comparer

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "1.0", Units = "Meters"))
	double BeaconHeightMeters = 120.0;

	// --- Last run (read-only) -------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (ShowOnlyInnerProperties))
	FPatrolStatus Status;

	// --- Components -----------------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> Body;

	/** World-space meshes: they stay where they are while the vehicle moves. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> Trail;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> Beacon;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> SightLines;

	/** Chase camera, used when the player follows the vehicle (F). */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<USpringArmComponent> CameraArm;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UCameraComponent> Camera;

	// --- Transient state ------------------------------------------------

	// Declaration order is construction order: later members refer to earlier ones.
	TUniquePtr<GeoSight::Terrain::FWorldHeightField> HeightField;
	TUniquePtr<GeoSight::Terrain::FMemoizedHeightField> DrapeHeights;
	TUniquePtr<GeoSight::Visibility::FWorldLineOfSightQuery> LineOfSight;
	TUniquePtr<GeoSight::Detection::FLogisticDetectionModel> DetectionModel;
	TUniquePtr<GeoSight::Detection::FWeatherDetectionModel> WeatherModel;
	TUniquePtr<GeoSight::Patrol::FPointExposureEvaluator> Evaluator;
	TUniquePtr<GeoSight::Patrol::FPatrolSimulation> Simulation;

	double SecondsSinceTrail = 0.0;
	bool bBeaconDrawn = false;
};
