// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Scenario/VisibilityRowCache.h"
#include "Terrain/MemoizedHeightField.h"
#include "Visibility/VisibilityModelSettings.h"
#include "Visibility/WorldVisibilityModel.h"
#include "ScenarioComparer.generated.h"

class UMaterialInterface;
class UAreaStreamingComponent;
class UProceduralMeshComponent;

UENUM()
enum class EScenarioView : uint8
{
	ScenarioA,
	ScenarioB,
	/** B minus A: red = B sees more, blue = B sees less. */
	Difference,
};

/**
 * One what-if scenario: who watches, with which sensor, and how much a route
 * fears being seen. BlueprintType only so editor Python scripts can set it.
 */
USTRUCT(BlueprintType)
struct GEOSIGHT_API FWhatIfScenario
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Scenario")
	FString Name;

	/** Observers stand on the ground below these actors. Drag them in the viewport. */
	UPROPERTY(EditAnywhere, Category = "Scenario")
	TArray<TObjectPtr<AActor>> Observers;

	UPROPERTY(EditAnywhere, Category = "Scenario", meta = (ShowOnlyInnerProperties))
	FVisibilityModelSettings Model;

	/** Route cost of one metre in full view, in extra metres. */
	UPROPERTY(EditAnywhere, Category = "Scenario", meta = (ClampMin = "0.0", UIMax = "50.0"))
	double ExposureWeight = 10.0;
};

/** Headline numbers of the last comparison, for the Details panel and the Play-mode panel. */
USTRUCT()
struct GEOSIGHT_API FScenarioComparisonSummary
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Summary", meta = (Units = "Percent"))
	double CoverageAPercent = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Summary", meta = (Units = "Percent"))
	double CoverageBPercent = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Summary", meta = (Units = "Meters"))
	double RouteAExposedMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Summary", meta = (Units = "Meters"))
	double RouteBExposedMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Summary", meta = (Units = "Meters"))
	double RouteALengthMeters = 0.0;

	UPROPERTY(VisibleAnywhere, Category = "Summary", meta = (Units = "Meters"))
	double RouteBLengthMeters = 0.0;

	/** Visibility rows (observer positions) estimated in the last run; 0 when nothing changed. */
	UPROPERTY(VisibleAnywhere, Category = "Summary")
	int32 RowsEstimated = 0;

	UPROPERTY(VisibleAnywhere, Category = "Summary", meta = (Units = "Milliseconds"))
	double ComputeMilliseconds = 0.0;

	/** Height traces that found no terrain (tiles not loaded yet). Should be 0. */
	UPROPERTY(VisibleAnywhere, Category = "Summary")
	int32 TerrainMisses = 0;
};

/**
 * What-if comparison of two scenarios over the same area (centred on this
 * actor): coverage of the area and the least-visible route between two
 * geographic points, for scenario A (e.g. today's posts) and B (a proposal).
 *
 * "Compare Scenarios" estimates both and shows A, B or the difference map.
 * Visibility is cached per observer position, so after moving one observer
 * only that observer is re-estimated; with Live Update on, the comparison
 * re-runs by itself while observers are dragged in the viewport.
 * The Play-mode what-if panel (AGeoSightPlayerController) edits scenario B
 * through the public functions below.
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Scenario Comparer"))
class GEOSIGHT_API AScenarioComparer : public AActor
{
	GENERATED_BODY()

public:
	AScenarioComparer();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void CompareScenarios();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void ShowScenarioA();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void ShowScenarioB();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void ShowDifference();

	UFUNCTION(CallInEditor, Category = "GeoSight")
	void ClearComparison();

	/** Writes the last comparison to Saved/Exports/<name>.geojson: observers (Point), routes (LineString) and, optionally, map cells (Polygon). */
	UFUNCTION(CallInEditor, Category = "GeoSight", meta = (DisplayName = "Export GeoJSON"))
	void ExportGeoJson();

	// --- What-if editing (used by the Play-mode panel) -----------------

	void AddObserver(bool bScenarioB, AActor* Observer);

	/** Removes (but does not destroy) the observer of the scenario closest to WorldLocation within RadiusMeters. */
	AActor* RemoveObserverNear(bool bScenarioB, const FVector& WorldLocation, double RadiusMeters);

	/** Gives scenario B the observers of scenario A again. */
	void ResetScenarioBObservers();

	void SetDetectionHalfRange(bool bScenarioB, double Meters);
	void SetExposureWeight(bool bScenarioB, double Weight);
	void SetWeather(bool bScenarioB, EWeatherCondition Weather);
	void SetView(EScenarioView NewView);

	const FWhatIfScenario& GetScenario(bool bScenarioB) const { return bScenarioB ? ScenarioB : ScenarioA; }
	const FScenarioComparisonSummary& GetSummary() const { return Summary; }
	EScenarioView GetView() const { return View; }
	bool IsWaitingForTerrain() const { return bAwaitingTerrain; }

	/** Least-visible route of the last comparison, metres on the terrain; empty before the first one. */
	/** Opaque vertex-colour material of the routes, for other overlays (e.g. the patrol). */
	UMaterialInterface* GetRouteMaterial() const { return RouteMaterial ? RouteMaterial.Get() : OverlayMaterial.Get(); }

	const TArray<FVector>& GetRoutePointsMeters(bool bScenarioB) const { return bScenarioB ? LastRouteB : LastRouteA; }

	// --- AActor ---------------------------------------------------------

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return bLiveUpdate; }
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

private:
	/** Engine adapters + row cache of one scenario; rebuilt when its settings or the area change. */
	struct FScenarioRuntime
	{
		TUniquePtr<GeoSight::Visibility::FWorldVisibilityModel> Model;
		TUniquePtr<GeoSight::Terrain::FMemoizedHeightField> DrapeHeights;  // reads from Model
		TUniquePtr<GeoSight::Scenario::FVisibilityRowCache> Cache;
	};

	void InvalidateCaches();
	GeoSight::Grid::FAreaGrid MakeAreaGrid() const;
	TOptional<TArray<double>> ProbeTerrain() const;
	void TickTerrainWait(float DeltaSeconds);
	void EnsureRuntime(const UWorld& World, const FWhatIfScenario& WhatIf, FScenarioRuntime& Runtime);
	TArray<FVector2D> ObserverPositionsMeters(const FWhatIfScenario& WhatIf) const;
	uint32 ObserverSignature() const;
	void Redraw();

	// --- Area -----------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1", ClampMax = "256"))
	int32 CellsX = 40;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1", ClampMax = "256"))
	int32 CellsY = 40;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Area", meta = (ClampMin = "1.0", Units = "Meters"))
	double CellSizeMeters = 50.0;

	// --- Scenarios ------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Scenarios")
	FWhatIfScenario ScenarioA;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Scenarios")
	FWhatIfScenario ScenarioB;

	// --- Route ----------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Route")
	bool bPlanRoutes = true;

	/** X = longitude, Y = latitude, in degrees (WGS84). Must lie inside the area. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Route", meta = (EditCondition = "bPlanRoutes"))
	FVector2D StartLongitudeLatitude = FVector2D(32.9980, 39.8080);

	UPROPERTY(EditAnywhere, Category = "GeoSight|Route", meta = (EditCondition = "bPlanRoutes"))
	FVector2D GoalLongitudeLatitude = FVector2D(33.0140, 39.8250);

	UPROPERTY(EditAnywhere, Category = "GeoSight|Route", meta = (ClampMin = "0.0", UIMax = "10.0", EditCondition = "bPlanRoutes"))
	double SlopeWeight = 2.0;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Route", meta = (ClampMin = "1.0", ClampMax = "89.0", Units = "Degrees", EditCondition = "bPlanRoutes"))
	double MaxSlopeDegrees = 40.0;

	// --- Display --------------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	EScenarioView View = EScenarioView::ScenarioB;

	/** Translucent vertex-colour material for the map (the heatmap material). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	TObjectPtr<UMaterialInterface> OverlayMaterial;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0.0", Units = "Meters"))
	double HoverMeters = 3.0;

	/** Opaque vertex-colour material for the routes and the area border. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	TObjectPtr<UMaterialInterface> RouteMaterial;

	/** Width of route A; B is narrower and on top, so both show where they coincide. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "1.0", Units = "Meters"))
	double RouteWidthMeters = 26.0;

	/** Re-compare automatically when an observer moves (editor viewport and Play). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	bool bLiveUpdate = false;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0.05", Units = "Seconds", EditCondition = "bLiveUpdate"))
	double LiveUpdateIntervalSeconds = 0.5;

	/**
	 * Compare by itself once the terrain under the area has streamed in and stopped
	 * refining (on Play), and again after a run that hit unloaded tiles, since those rows used fallback heights.
	 */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display")
	bool bCompareWhenTerrainLoads = true;

	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0.1", Units = "Seconds", EditCondition = "bCompareWhenTerrainLoads"))
	double TerrainCheckIntervalSeconds = 1.0;

	/** Gives up re-comparing after this many runs in a row that still hit unloaded tiles. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Display", meta = (ClampMin = "0", EditCondition = "bCompareWhenTerrainLoads"))
	int32 MaxTerrainRetries = 10;

	// --- Export ---------------------------------------------------------

	/** Also export every grid cell as a Polygon with the probability of being seen in A and in B. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Export")
	bool bExportMapCells = true;

	// --- Last run (read-only) -------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Last Run", meta = (ShowOnlyInnerProperties))
	FScenarioComparisonSummary Summary;

	// --- Components -----------------------------------------------------

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> OverlayMesh;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> RouteAMesh;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> RouteBMesh;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UProceduralMeshComponent> AreaFrameMesh;

	/** In Play, keeps the terrain under the area loaded wherever the player looks. */
	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UAreaStreamingComponent> AreaStreaming;

	// --- Transient state ------------------------------------------------

	FScenarioRuntime RuntimeA;
	FScenarioRuntime RuntimeB;
	TArray<double> CellHeightsMeters;
	FVector CachedCenter = FVector(TNumericLimits<double>::Max());

	TArray<double> LastSeenA;
	TArray<double> LastSeenB;
	TArray<FVector> LastRouteA;
	TArray<FVector> LastRouteB;
	TArray<FVector2D> LastObserversA;
	TArray<FVector2D> LastObserversB;
	TOptional<GeoSight::Grid::FAreaGrid> LastGrid;

	uint32 LastObserverSignature = 0;
	double SecondsSinceLiveCheck = 0.0;
	bool bAwaitingTerrain = false;
	double SecondsSinceTerrainCheck = 0.0;
	int32 TerrainRetries = 0;
	TOptional<TArray<double>> LastTerrainProbe;
	TOptional<TArray<double>> CachedTerrainProbe;
};
