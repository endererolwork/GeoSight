// Copyright (c) 2026 Ender Erol. MIT License.

#include "Routing/RoutePlanner.h"

#include "Engine/World.h"
#include "Export/GeoJsonFile.h"
#include "Export/GeoJsonWriter.h"
#include "Geo/GeoreferenceConverter.h"
#include "GeoSight.h"
#include "Grid/AreaGrid.h"
#include "HAL/PlatformTime.h"
#include "ProceduralMeshComponent.h"
#include "Routing/AStarPathfinder.h"
#include "Routing/ExposureField.h"
#include "Routing/ExposureRouteCostModel.h"
#include "Routing/GridRouteGraph.h"
#include "Routing/LeastVisibleRoutePlanner.h"
#include "Visibility/WorldVisibilityModel.h"
#include "Visualization/ColorMap.h"
#include "Visualization/HeatmapMeshBuilder.h"
#include "Visualization/HeatmapRenderer.h"
#include "Visualization/OverlayPalette.h"
#include "Visualization/RouteRibbonBuilder.h"

using namespace GeoSight;

namespace
{

	UProceduralMeshComponent* CreateOverlay(AActor& Owner, const TCHAR* Name)
	{
		UProceduralMeshComponent* Mesh = Owner.CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Must never block the traces.
		Mesh->SetCastShadow(false);
		return Mesh;
	}

	/** Grid over the start/goal box plus a margin, with at most MaxCells cells per axis. */
	Grid::FAreaGrid MakeRouteGrid(const FVector2D& A, const FVector2D& B, double MarginMeters, double CellSizeMeters, int32 MaxCells)
	{
		const FVector2D Min = FVector2D::Min(A, B) - FVector2D(MarginMeters);
		const FVector2D Extent = (FVector2D::Max(A, B) + FVector2D(MarginMeters)) - Min;
		const double CellSize = FMath::Max(CellSizeMeters, Extent.GetMax() / MaxCells);
		return Grid::FAreaGrid(Min, CellSize,
			FMath::Max(1, FMath::CeilToInt32(Extent.X / CellSize)),
			FMath::Max(1, FMath::CeilToInt32(Extent.Y / CellSize)));
	}
}

ARoutePlanner::ARoutePlanner()
{
	PrimaryActorTick.bCanEverTick = false;
	Model.SamplesPerCell = 8;  // exposure cost is observers x cells x samples

	ExposureMesh = CreateOverlay(*this, TEXT("ExposureMesh"));
	RootComponent = ExposureMesh;
	RouteMesh = CreateOverlay(*this, TEXT("RouteMesh"));
	RouteMesh->SetupAttachment(RootComponent);
	ShortestRouteMesh = CreateOverlay(*this, TEXT("ShortestRouteMesh"));
	ShortestRouteMesh->SetupAttachment(RootComponent);
}

void ARoutePlanner::PlanRoute()
{
	const UWorld* World = GetWorld();
	const TOptional<Geo::FGeoreferenceConverter> Converter = Geo::FGeoreferenceConverter::ForWorldOf(*this);
	if (!World || !Converter)
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: the level needs a CesiumGeoreference."), *GetName());
		return;
	}

	const FVector2D StartMeters = Converter->ToWorldMeters(StartLongitudeLatitude);
	const FVector2D GoalMeters = Converter->ToWorldMeters(GoalLongitudeLatitude);
	const Grid::FAreaGrid AreaGrid = MakeRouteGrid(StartMeters, GoalMeters, MarginMeters, CellSizeMeters, MaxCellsPerAxis);
	LastGridCells = FIntPoint(AreaGrid.GetCellsX(), AreaGrid.GetCellsY());

	TArray<const AActor*> Ignored{this};
	TArray<FVector2D> ObserversMeters;
	for (const AActor* Observer : Observers)
	{
		if (IsValid(Observer))
		{
			Ignored.Add(Observer);
			ObserversMeters.Add(FVector2D(Observer->GetActorLocation() / CentimetersPerMeter));
		}
	}
	const Visibility::FWorldVisibilityModel VisibilityModel(*World, Model, Ignored);

	// 1. Exposure field and terrain heights (the expensive part: traces).
	const double ExposureStart = FPlatformTime::Seconds();
	TArray<double> Exposure;
	if (ObserversMeters.Num() > 0)
	{
		Exposure = Routing::FExposureField::FromObservers(VisibilityModel.GetEstimator(), AreaGrid, ObserversMeters, VisibilityModel.GetSettings());
	}
	else
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: no Observers set, so the route is only the shortest path."), *GetName());
		Exposure.Init(0.0, AreaGrid.Num());
	}
	const TArray<double> Heights = Routing::FGridRouteGraph::SampleHeights(AreaGrid, VisibilityModel.GetHeightField());
	LastExposureMilliseconds = (FPlatformTime::Seconds() - ExposureStart) * 1000.0;

	// 2. Least-visible route and, for comparison, the shortest one (same slope rules).
	const double MaxSlope = FMath::Tan(FMath::DegreesToRadians(MaxSlopeDegrees));
	const Routing::FExposureRouteCostModel Covert(Routing::FExposureRouteCostModel::FWeights{ExposureWeight, SlopeWeight, MaxSlope});
	const Routing::FExposureRouteCostModel Shortest(Routing::FExposureRouteCostModel::FWeights{0.0, SlopeWeight, MaxSlope});
	const Routing::FGridRouteGraph CovertGraph(AreaGrid, Heights, Exposure, Covert);
	const Routing::FGridRouteGraph ShortestGraph(AreaGrid, Heights, Exposure, Shortest);
	const Routing::FAStarPathfinder AStar;

	const double SearchStart = FPlatformTime::Seconds();
	const Routing::FRoutePlan Plan = Routing::FLeastVisibleRoutePlanner(CovertGraph, AStar).Plan(StartMeters, GoalMeters);
	LastSearchMilliseconds = (FPlatformTime::Seconds() - SearchStart) * 1000.0;
	const Routing::FRoutePlan Reference = Routing::FLeastVisibleRoutePlanner(ShortestGraph, AStar).Plan(StartMeters, GoalMeters);

	bLastRouteFound = Plan.Path.bFound;
	LastExpandedNodes = Plan.Path.ExpandedNodes;
	LastLengthMeters = Plan.Evaluation.LengthMeters;
	LastExposedMeters = Plan.Evaluation.ExposedMeters;
	LastMaxExposurePercent = Plan.Evaluation.MaxExposure * 100.0;
	LastShortestLengthMeters = Reference.Evaluation.LengthMeters;
	LastShortestExposedMeters = Reference.Evaluation.ExposedMeters;
	LastTerrainMisses = VisibilityModel.GetHeightField().GetMissCount();
	LastGrid = AreaGrid;
	LastExposure = Exposure;
	LastRoutePoints = Plan.Path.bFound ? Plan.Evaluation.PointsMeters : TArray<FVector>();
	LastShortestPoints = Reference.Path.bFound ? Reference.Evaluation.PointsMeters : TArray<FVector>();
	LastObserverPoints.Reset();
	for (const FVector2D& Observer : ObserversMeters)
	{
		LastObserverPoints.Add(FVector(Observer, VisibilityModel.GetHeightField().HeightAt(Observer.X, Observer.Y)));
	}

	// 3. Display: plain, strong line colours; the field below carries the exposure.
	const auto DrawLine = [&](UProceduralMeshComponent& Mesh, const Routing::FRouteEvaluation& Route, const FColor& Color, double WidthMeters, double LiftMeters)
	{
		Visualization::FHeatmapRenderer::Apply(Mesh,
			Visualization::FRouteRibbonBuilder::BuildDraped(Route.PointsMeters, VisibilityModel.GetHeightField(), Color, WidthMeters, HoverMeters + LiftMeters),
			RouteMaterial);
	};
	DrawLine(*RouteMesh, Plan.Evaluation, Visualization::Palette::LeastVisibleRoute, RouteWidthMeters, 6.0);
	DrawLine(*ShortestRouteMesh, Reference.Evaluation, Visualization::Palette::ShortestRoute, RouteWidthMeters * 0.6, 3.0);

	const Visualization::FViridisColorMap Viridis;
	const Visualization::FFadedColorMap ExposureColors(Viridis, 0.0, Visualization::Palette::UnseenOpacity, Visualization::Palette::FullOpacity);
	ExposureMesh->ClearAllMeshSections();
	if (bShowExposureField)
	{
		TArray<Visibility::FCellVisibility> Cells;
		for (const double Value : Exposure)
		{
			Cells.Add(Visibility::FCellVisibility{Value, 0.0});
		}
		Visualization::FHeatmapRenderer::Apply(*ExposureMesh,
			Visualization::FHeatmapMeshBuilder::Build(AreaGrid, VisibilityModel.GetHeightField(), Cells, ExposureColors, HoverMeters,
				Visualization::Palette::SubdivisionsFor(AreaGrid.GetCellSizeMeters())),
			ExposureMaterial);
	}

	if (!bLastRouteFound)
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: no route found (start or goal outside the grid, or blocked by slopes over %.0f deg)."),
			*GetName(), MaxSlopeDegrees);
		return;
	}
	UE_LOG(LogGeoSight, Log,
		TEXT("%s: route %.0f m, %.0f m in sight (max %.0f %%) vs shortest %.0f m, %.0f m in sight; grid %dx%d, exposure %.0f ms, A* %.1f ms (%d nodes), terrain misses %d"),
		*GetName(), LastLengthMeters, LastExposedMeters, LastMaxExposurePercent, LastShortestLengthMeters, LastShortestExposedMeters,
		LastGridCells.X, LastGridCells.Y, LastExposureMilliseconds, LastSearchMilliseconds, LastExpandedNodes, LastTerrainMisses);
	if (LastTerrainMisses > 0)
	{
		UE_LOG(LogGeoSight, Warning,
			TEXT("%s: %d height traces found no terrain. Let the Cesium tiles load (move the camera over the area) and plan again."),
			*GetName(), LastTerrainMisses);
	}
}

void ARoutePlanner::ClearRoute()
{
	RouteMesh->ClearAllMeshSections();
	ShortestRouteMesh->ClearAllMeshSections();
	ExposureMesh->ClearAllMeshSections();
	bLastRouteFound = false;
	LastLengthMeters = 0.0;
	LastExposedMeters = 0.0;
	LastMaxExposurePercent = 0.0;
	LastShortestLengthMeters = 0.0;
	LastShortestExposedMeters = 0.0;
	LastGridCells = FIntPoint::ZeroValue;
	LastExposureMilliseconds = 0.0;
	LastSearchMilliseconds = 0.0;
	LastExpandedNodes = 0;
	LastTerrainMisses = 0;
	LastGrid.Reset();
	LastExposure.Reset();
	LastRoutePoints.Reset();
	LastShortestPoints.Reset();
	LastObserverPoints.Reset();
}

void ARoutePlanner::ExportGeoJson()
{
	const TOptional<Geo::FGeoreferenceConverter> Converter = Geo::FGeoreferenceConverter::ForWorldOf(*this);
	if (!Converter || !LastGrid.IsSet())
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: nothing to export. Run Plan Route first (the level needs a CesiumGeoreference)."), *GetName());
		return;
	}

	const auto ToLongitudeLatitude = [&](TConstArrayView<FVector> PointsMeters)
	{
		TArray<FVector2D> Out;
		for (const FVector& Point : PointsMeters)
		{
			Out.Add(Converter->ToLongitudeLatitude(Point));
		}
		return Out;
	};

	Export::FGeoJsonFeatureCollection Collection;
	Collection.AddLineString(ToLongitudeLatitude(LastRoutePoints), Export::FGeoJsonProperties()
		.Add(TEXT("kind"), TEXT("least_visible_route"))
		.Add(TEXT("length_m"), LastLengthMeters)
		.Add(TEXT("exposed_m"), LastExposedMeters)
		.Add(TEXT("max_exposure_percent"), LastMaxExposurePercent)
		.Add(TEXT("exposure_weight"), ExposureWeight));
	Collection.AddLineString(ToLongitudeLatitude(LastShortestPoints), Export::FGeoJsonProperties()
		.Add(TEXT("kind"), TEXT("shortest_route"))
		.Add(TEXT("length_m"), LastShortestLengthMeters)
		.Add(TEXT("exposed_m"), LastShortestExposedMeters));

	double MeanExposure = 0.0;
	for (const double Value : LastExposure)
	{
		MeanExposure += Value / FMath::Max(1, LastExposure.Num());
	}
	for (int32 Index = 0; Index < LastObserverPoints.Num(); ++Index)
	{
		Collection.AddPoint(Converter->ToLongitudeLatitude(LastObserverPoints[Index]), Export::FGeoJsonProperties()
			.Add(TEXT("kind"), TEXT("observer"))
			.Add(TEXT("name"), FString::Printf(TEXT("Observer %d"), Index + 1))
			.Add(TEXT("combined_coverage_percent"), MeanExposure * 100.0)
			.Add(TEXT("ground_height_m"), LastObserverPoints[Index].Z));
	}

	if (bExportExposureCells)
	{
		const double CellZ = LastObserverPoints.Num() > 0 ? LastObserverPoints[0].Z : 0.0;
		Collection.AddGridCells(*LastGrid,
			[&](const FVector2D& Meters) { return Converter->ToLongitudeLatitude(FVector(Meters, CellZ)); },
			[&](int32 Cell)
			{
				return Export::FGeoJsonProperties()
					.Add(TEXT("kind"), TEXT("exposure_cell"))
					.Add(TEXT("cell"), Cell)
					.Add(TEXT("probability"), LastExposure.IsValidIndex(Cell) ? LastExposure[Cell] : 0.0);
			});
	}

	Export::FGeoJsonFile::Save(Collection, GetName());
}
