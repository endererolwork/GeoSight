// Copyright (c) 2026 Ender Erol. MIT License.

#include "Routing/RoutePlanner.h"

#include "CesiumGeoreference.h"
#include "Engine/World.h"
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
#include "Visualization/RouteRibbonBuilder.h"

using namespace GeoSight;

namespace
{
	constexpr double CentimetersPerMeter = 100.0;
	const FColor ShortestRouteColor(235, 235, 235);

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
	ACesiumGeoreference* Georeference = ACesiumGeoreference::GetDefaultGeoreference(this);
	if (!World || !Georeference)
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: the level needs a CesiumGeoreference."), *GetName());
		return;
	}

	auto ToMeters = [&](const FVector2D& LongitudeLatitude)
	{
		const FVector Unreal = Georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(LongitudeLatitude, 0.0));
		return FVector2D(Unreal) / CentimetersPerMeter;
	};
	const FVector2D StartMeters = ToMeters(StartLongitudeLatitude);
	const FVector2D GoalMeters = ToMeters(GoalLongitudeLatitude);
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

	// 3. Display.
	const Visualization::FViridisColorMap Viridis;
	const Visualization::FConstantColorMap Plain(ShortestRouteColor);
	Visualization::FHeatmapRenderer::Apply(*RouteMesh,
		Visualization::FRouteRibbonBuilder::Build(Plan.Evaluation.PointsMeters, Plan.Evaluation.Exposure, Viridis, RouteWidthMeters, HoverMeters + 1.0),
		RouteMaterial);
	Visualization::FHeatmapRenderer::Apply(*ShortestRouteMesh,
		Visualization::FRouteRibbonBuilder::Build(Reference.Evaluation.PointsMeters, Reference.Evaluation.Exposure, Plain, RouteWidthMeters * 0.4, HoverMeters + 0.5),
		RouteMaterial);

	ExposureMesh->ClearAllMeshSections();
	if (bShowExposureField)
	{
		TArray<Visibility::FCellVisibility> Cells;
		for (const double Value : Exposure)
		{
			Cells.Add(Visibility::FCellVisibility{Value, 0.0});
		}
		Visualization::FHeatmapRenderer::Apply(*ExposureMesh,
			Visualization::FHeatmapMeshBuilder::Build(AreaGrid, VisibilityModel.GetHeightField(), Cells, Viridis, HoverMeters),
			RouteMaterial);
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
}
