// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Grid/AreaGrid.h"
#include "Visibility/VisibilityModelSettings.h"
#include "ObserverPlacementPlanner.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UProceduralMeshComponent;

/**
 * Observer placement over a square area centred on this actor.
 *
 * Press "Optimise Observers" in the Details panel:
 *  1. candidate sites are proposed on high ground (FHilltopSiteGenerator),
 *  2. the Monte Carlo visibility of every cell is estimated from every
 *     candidate (coverage matrix),
 *  3. the greedy max-coverage strategy picks ObserverCount sites, optionally
 *     refined by simulated annealing.
 * Chosen sites are shown as tall markers, the other candidates as short
 * ones, and the combined probability of being seen by at least one chosen
 * observer is draped on the terrain.
 *
 * The algorithms live in GeoSightCore and are tested on analytic terrain;
 * this actor only wires them to the Unreal world and draws the result.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Observer Placement Planner"))
class GEOSIGHT_API AObserverPlacementPlanner : public AActor
{
	GENERATED_BODY()

public:
	AObserverPlacementPlanner();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void OptimiseObservers();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void ClearPlan();

	/** Writes the last plan to Saved/Exports/<name>.geojson: chosen sites (Point) and, optionally, coverage cells (Polygon). */
	UFUNCTION(CallInEditor, Category = "GeoSight", meta = (DisplayName = "Export GeoJSON"))
	void ExportGeoJson();

private:
	// --- Area -----------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1", ClampMax = "256"))
	int32 CellsX = 32;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1", ClampMax = "256"))
	int32 CellsY = 32;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1.0", Units = "Meters"))
	double CellSizeMeters = 50.0;

	// --- Visibility model -------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Visibility", meta = (ShowOnlyInnerProperties))
	FVisibilityModelSettings Model;

	// --- Placement ------------------------------------------------------

	/** How many observation posts to place. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Placement", meta = (ClampMin = "1", ClampMax = "32"))
	int32 ObserverCount = 3;

	/** Candidate sites proposed on high ground; cost grows linearly with it. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Placement", meta = (ClampMin = "1", ClampMax = "200"))
	int32 MaxCandidateSites = 30;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Placement", meta = (ClampMin = "0.0", Units = "Meters"))
	double MinSiteSeparationMeters = 250.0;

	/** Refine the greedy answer with simulated annealing (never makes it worse). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Placement")
	bool bRefineWithAnnealing = true;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Placement", meta = (ClampMin = "0", ClampMax = "100000", EditCondition = "bRefineWithAnnealing"))
	int32 AnnealingIterations = 2000;

	// --- Display --------------------------------------------------------

	/** Vertex-colour material for the coverage overlay (created by Tools/Editor scripts). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	TObjectPtr<UMaterialInterface> HeatmapMaterial;

	/** Vertex-colour material of the towers on the chosen sites. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	TObjectPtr<UMaterialInterface> TowerMaterial;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0.0", Units = "Meters"))
	double HoverMeters = 3.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0.1", UIMax = "10.0"))
	double TowerScale = 6.0;

	// --- Export ---------------------------------------------------------

	/** Also export every grid cell as a Polygon with its coverage probability. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Export")
	bool bExportCoverageCells = true;

	// --- Last run (read-only) -------------------------------------------

	/** Share of the area seen by at least one chosen observer (expected value). */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Percent"))
	double LastCoveragePercent = 0.0;

	/** Coverage of the plain greedy answer, before annealing. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Percent"))
	double LastGreedyCoveragePercent = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	int32 LastCandidateCount = 0;

	/** World locations of the chosen sites, in pick order. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	TArray<FVector> LastChosenSites;

	/** Share of the area each chosen site sees on its own, in pick order. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	TArray<double> LastSiteCoveragePercent;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Milliseconds"))
	double LastCoverageMatrixMilliseconds = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Milliseconds"))
	double LastOptimiseMilliseconds = 0.0;

	/** Height traces that found no terrain (tiles not loaded yet). Should be 0. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	int32 LastTerrainMisses = 0;

	// --- Components -----------------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> CoverageMesh;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> ChosenSiteTowers;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UInstancedStaticMeshComponent> CandidateSiteMarkers;

	// --- Transient state ------------------------------------------------

	TOptional<GeoSight::Grid::FAreaGrid> LastGrid;
	TArray<double> LastCombinedProbability;
};
