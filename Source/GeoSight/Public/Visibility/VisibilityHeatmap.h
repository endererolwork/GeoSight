// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VisibilityHeatmap.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;

/**
 * Monte Carlo visibility heatmap over a square area centred on this actor.
 *
 * Press "Compute Heatmap" in the Details panel: every cell gets the
 * probability that the Observer (standing on the terrain below the Observer
 * actor) sees a target there, under sensor noise and a range-dependent
 * detection model. The result is draped on the Cesium terrain with the
 * Viridis colour map (purple = never seen, yellow = always seen).
 *
 * This actor only wires Unreal objects to the GeoSightCore estimator and
 * renders the result; the algorithm itself is engine-independent and tested.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Visibility Heatmap"))
class GEOSIGHT_API AVisibilityHeatmap : public AActor
{
	GENERATED_BODY()

public:
	AVisibilityHeatmap();

	/** Runs the Monte Carlo estimate and rebuilds the draped mesh. */
	UFUNCTION(CallInEditor, Category = "GeoSight")
	void ComputeHeatmap();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void ClearHeatmap();

private:
	// --- Scenario -------------------------------------------------------

	/** Whose view is analysed. The observer stands on the ground below this actor. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Scenario")
	TObjectPtr<AActor> Observer;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Scenario", meta = (ClampMin = "0.0", Units = "Meters"))
	double ObserverEyeHeightMeters = 1.8;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Scenario", meta = (ClampMin = "0.0", Units = "Meters"))
	double TargetHeightMeters = 1.0;

	// --- Area -----------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1", ClampMax = "512"))
	int32 CellsX = 48;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1", ClampMax = "512"))
	int32 CellsY = 48;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1.0", Units = "Meters"))
	double CellSizeMeters = 25.0;

	// --- Monte Carlo ----------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Monte Carlo", meta = (ClampMin = "1", ClampMax = "1024"))
	int32 SamplesPerCell = 16;

	/** Same seed and settings give exactly the same heatmap. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Monte Carlo")
	int32 Seed = 1;

	/** Horizontal observer position error, 1 sigma per axis (e.g. GPS). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Monte Carlo", meta = (ClampMin = "0.0", Units = "Meters"))
	double ObserverPositionSigmaMeters = 5.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Monte Carlo", meta = (ClampMin = "0.0", Units = "Meters"))
	double EyeHeightSigmaMeters = 0.2;

	/** Range at which a target in clear line of sight is detected with 50 % probability. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Monte Carlo", meta = (ClampMin = "1.0", Units = "Meters"))
	double DetectionHalfRangeMeters = 1500.0;

	/** Width of the detection fall-off around the 50 % range. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Monte Carlo", meta = (ClampMin = "1.0", Units = "Meters"))
	double DetectionFalloffMeters = 250.0;

	/**
	 * Trace on worker threads. Off by default: line traces run on the game
	 * thread, which is always safe in the editor. Chaos scene queries are
	 * read-safe, so this can be enabled for speed; results are identical.
	 */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Monte Carlo", AdvancedDisplay)
	bool bParallelTraces = false;

	// --- Display --------------------------------------------------------

	/** Two-sided material that shows vertex colour (created by Tools/Editor scripts). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	TObjectPtr<UMaterialInterface> HeatmapMaterial;

	/** Lift above the terrain to avoid z-fighting. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0.0", Units = "Meters"))
	double HoverMeters = 3.0;

	// --- Last run (read-only) -------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Milliseconds"))
	double LastComputeMilliseconds = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	double LastMeanProbability = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	double LastMaxStandardError = 0.0;

	/** Height traces that found no terrain (tiles not loaded yet). Should be 0. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	int32 LastTerrainMisses = 0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> HeatmapMesh;
};
