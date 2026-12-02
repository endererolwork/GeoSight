// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Visibility/VisibilityModelSettings.h"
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

	/** Heights, noise, detection and sample count of the Monte Carlo model. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Scenario", meta = (ShowOnlyInnerProperties))
	FVisibilityModelSettings Model;

	// --- Area -----------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1", ClampMax = "512"))
	int32 CellsX = 48;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1", ClampMax = "512"))
	int32 CellsY = 48;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1.0", Units = "Meters"))
	double CellSizeMeters = 25.0;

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
