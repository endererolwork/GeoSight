// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Grid/AreaGrid.h"
#include "Visibility/VisibilityModelSettings.h"
#include "RoutePlanner.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;

/**
 * Least-visible route between two geographic points (longitude, latitude).
 *
 * Press "Plan Route" in the Details panel: the exposure of every cell (the
 * probability that at least one Observer sees it) is estimated with the
 * Monte Carlo model, then A* finds the cheapest path on an 8-neighbour grid
 * where cost = distance * (1 + ExposureWeight * exposure + SlopeWeight * slope).
 * The route is drawn as a ribbon coloured by exposure (Viridis), next to the
 * shortest path for comparison, over an optional exposure overlay.
 *
 * Geographic positions go through the level's ACesiumGeoreference; the
 * algorithms live in GeoSightCore and are tested on analytic terrain.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Route Planner"))
class GEOSIGHT_API ARoutePlanner : public AActor
{
	GENERATED_BODY()

public:
	ARoutePlanner();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void PlanRoute();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void ClearRoute();

	/** Writes the last plan to Saved/Exports/<name>.geojson: routes (LineString), observers (Point) and, optionally, exposure cells (Polygon). */
	UFUNCTION(CallInEditor, Category = "GeoSight", meta = (DisplayName = "Export GeoJSON"))
	void ExportGeoJson();

private:
	// --- Route ----------------------------------------------------------

	/** X = longitude, Y = latitude, in degrees (WGS84). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Route")
	FVector2D StartLongitudeLatitude = FVector2D(32.9930, 39.8105);

	/** X = longitude, Y = latitude, in degrees (WGS84). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Route")
	FVector2D GoalLongitudeLatitude = FVector2D(33.0190, 39.8230);

	/** Who is watching. Each observer stands on the ground below its actor. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Route")
	TArray<TObjectPtr<AActor>> Observers;

	// --- Cost -----------------------------------------------------------

	/** How many extra metres one metre in full view costs. 0 gives the shortest path. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Cost", meta = (ClampMin = "0.0"))
	double ExposureWeight = 10.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Cost", meta = (ClampMin = "0.0"))
	double SlopeWeight = 2.0;

	/** Steeper steps are impassable. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Cost", meta = (ClampMin = "1.0", ClampMax = "89.0", Units = "Degrees"))
	double MaxSlopeDegrees = 40.0;

	// --- Area -----------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "5.0", Units = "Meters"))
	double CellSizeMeters = 30.0;

	/** Grid extends this far beyond the start/goal box, so the route can detour. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "0.0", Units = "Meters"))
	double MarginMeters = 400.0;

	/** Upper bound on cells per axis; the cell size grows to respect it. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "8", ClampMax = "512"))
	int32 MaxCellsPerAxis = 200;

	// --- Visibility model -------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Visibility", meta = (ShowOnlyInnerProperties))
	FVisibilityModelSettings Model;

	// --- Display --------------------------------------------------------

	/** Opaque vertex-colour material for the two lines. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	TObjectPtr<UMaterialInterface> RouteMaterial;

	/** Translucent vertex-colour material for the exposure field (the heatmap material). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	TObjectPtr<UMaterialInterface> ExposureMaterial;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	bool bShowExposureField = true;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "1.0", Units = "Meters"))
	double RouteWidthMeters = 26.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0.0", Units = "Meters"))
	double HoverMeters = 4.0;

	// --- Export ---------------------------------------------------------

	/** Also export every grid cell as a Polygon with its exposure probability. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Export")
	bool bExportExposureCells = true;

	// --- Last run (read-only) -------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	bool bLastRouteFound = false;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Meters"))
	double LastLengthMeters = 0.0;

	/** Expected metres walked in sight of an observer. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Meters"))
	double LastExposedMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Percent"))
	double LastMaxExposurePercent = 0.0;

	/** The shortest path (ExposureWeight 0), for comparison. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Meters"))
	double LastShortestLengthMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Meters"))
	double LastShortestExposedMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	FIntPoint LastGridCells = FIntPoint::ZeroValue;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Milliseconds"))
	double LastExposureMilliseconds = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (Units = "Milliseconds"))
	double LastSearchMilliseconds = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	int32 LastExpandedNodes = 0;

	/** Height traces that found no terrain (tiles not loaded yet). Should be 0. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run")
	int32 LastTerrainMisses = 0;

	// --- Components -----------------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> RouteMesh;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> ShortestRouteMesh;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> ExposureMesh;

	// --- Transient state ------------------------------------------------

	TOptional<GeoSight::Grid::FAreaGrid> LastGrid;
	TArray<double> LastExposure;
	TArray<FVector> LastRoutePoints;     // world metres
	TArray<FVector> LastShortestPoints;  // world metres
	TArray<FVector> LastObserverPoints;  // world metres
};
