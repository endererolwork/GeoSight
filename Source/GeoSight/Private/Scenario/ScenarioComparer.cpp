// Copyright (c) 2026 Ender Erol. MIT License.

#include "Scenario/ScenarioComparer.h"

#include "Engine/World.h"
#include "Export/GeoJsonFile.h"
#include "Export/GeoJsonWriter.h"
#include "Geo/GeoreferenceConverter.h"
#include "GeoSight.h"
#include "HAL/PlatformTime.h"
#include "ProceduralMeshComponent.h"
#include "Routing/GridRouteGraph.h"
#include "Scenario/ScenarioEvaluator.h"
#include "Terrain/AreaStreamingComponent.h"
#include "Terrain/MemoizedHeightField.h"
#include "Terrain/TerrainReadiness.h"
#include "Terrain/WorldHeightField.h"
#include "Visualization/ColorMap.h"
#include "Visualization/AreaOutline.h"
#include "Visualization/HeatmapMeshBuilder.h"
#include "Visualization/HeatmapRenderer.h"
#include "Visualization/OverlayPalette.h"
#include "Visualization/RouteRibbonBuilder.h"

using namespace GeoSight;

namespace
{
	constexpr double AreaFrameWidthMeters = 8.0;
	constexpr double RouteBWidthFactor = 0.45;
	constexpr double TerrainChangeToleranceMeters = 2.0;

	UProceduralMeshComponent* CreateOverlay(AActor& Owner, const TCHAR* Name)
	{
		UProceduralMeshComponent* Mesh = Owner.CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Must never block the traces.
		Mesh->SetCastShadow(false);
		return Mesh;
	}

	TArray<Visibility::FCellVisibility> AsCells(TConstArrayView<double> Values)
	{
		TArray<Visibility::FCellVisibility> Cells;
		Cells.Reserve(Values.Num());
		for (const double Value : Values)
		{
			Cells.Add(Visibility::FCellVisibility{Value, 0.0});
		}
		return Cells;
	}
}

AScenarioComparer::AScenarioComparer()
{
	PrimaryActorTick.bCanEverTick = true;  // Live Update and waiting for terrain
	ScenarioA.Name = TEXT("A: current posts");
	ScenarioB.Name = TEXT("B: proposal");
	ScenarioA.Model.SamplesPerCell = 8;
	ScenarioB.Model.SamplesPerCell = 8;

	OverlayMesh = CreateOverlay(*this, TEXT("OverlayMesh"));
	RootComponent = OverlayMesh;
	RouteAMesh = CreateOverlay(*this, TEXT("RouteAMesh"));
	RouteAMesh->SetupAttachment(RootComponent);
	RouteBMesh = CreateOverlay(*this, TEXT("RouteBMesh"));
	RouteBMesh->SetupAttachment(RootComponent);
	AreaFrameMesh = CreateOverlay(*this, TEXT("AreaFrameMesh"));
	AreaFrameMesh->SetupAttachment(RootComponent);
	AreaStreaming = CreateDefaultSubobject<UAreaStreamingComponent>(TEXT("AreaStreaming"));
}

void AScenarioComparer::CompareScenarios()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double StartSeconds = FPlatformTime::Seconds();

	// Cached rows and heights belong to one area and one state of the terrain: drop them
	// when the actor moved or when finer (or coarser) tiles replaced the ground meanwhile.
	TOptional<TArray<double>> Probe = ProbeTerrain();
	if (!GetActorLocation().Equals(CachedCenter) || !Terrain::FTerrainReadiness::IsSettled(CachedTerrainProbe, Probe, TerrainChangeToleranceMeters))
	{
		InvalidateCaches();
		CachedCenter = GetActorLocation();
		CachedTerrainProbe = MoveTemp(Probe);
	}
	EnsureRuntime(*World, ScenarioA, RuntimeA);
	EnsureRuntime(*World, ScenarioB, RuntimeB);
	const Grid::FAreaGrid& AreaGrid = RuntimeA.Cache->GetGrid();
	if (CellHeightsMeters.Num() != AreaGrid.Num())
	{
		CellHeightsMeters = Routing::FGridRouteGraph::SampleHeights(AreaGrid, RuntimeA.Model->GetHeightField());
	}

	// Optional route between two geographic points, with each scenario's exposure weight.
	TOptional<Scenario::FRouteRequest> RouteA;
	TOptional<Scenario::FRouteRequest> RouteB;
	const TOptional<Geo::FGeoreferenceConverter> Converter = Geo::FGeoreferenceConverter::ForWorldOf(*this);
	if (bPlanRoutes && Converter)
	{
		Scenario::FRouteRequest Request;
		Request.StartMeters = Converter->ToWorldMeters(StartLongitudeLatitude);
		Request.GoalMeters = Converter->ToWorldMeters(GoalLongitudeLatitude);
		Request.Weights.SlopeWeight = SlopeWeight;
		Request.Weights.MaxSlope = FMath::Tan(FMath::DegreesToRadians(MaxSlopeDegrees));
		Request.Weights.ExposureWeight = ScenarioA.ExposureWeight;
		RouteA = Request;
		Request.Weights.ExposureWeight = ScenarioB.ExposureWeight;
		RouteB = Request;
	}

	const int32 RowsBefore = RuntimeA.Cache->GetEstimatedRowCount() + RuntimeB.Cache->GetEstimatedRowCount();
	const Scenario::FScenarioResult ResultA = Scenario::FScenarioEvaluator::Evaluate(
		*RuntimeA.Cache, ObserverPositionsMeters(ScenarioA), CellHeightsMeters, RouteA.GetPtrOrNull());
	const Scenario::FScenarioResult ResultB = Scenario::FScenarioEvaluator::Evaluate(
		*RuntimeB.Cache, ObserverPositionsMeters(ScenarioB), CellHeightsMeters, RouteB.GetPtrOrNull());

	Summary.RowsEstimated = RuntimeA.Cache->GetEstimatedRowCount() + RuntimeB.Cache->GetEstimatedRowCount() - RowsBefore;
	Summary.CoverageAPercent = ResultA.CoverageFraction * 100.0;
	Summary.CoverageBPercent = ResultB.CoverageFraction * 100.0;
	Summary.RouteAExposedMeters = ResultA.Route.Evaluation.ExposedMeters;
	Summary.RouteBExposedMeters = ResultB.Route.Evaluation.ExposedMeters;
	Summary.RouteALengthMeters = ResultA.Route.Evaluation.LengthMeters;
	Summary.RouteBLengthMeters = ResultB.Route.Evaluation.LengthMeters;
	Summary.TerrainMisses = RuntimeA.Model->GetHeightField().GetMissCount() + RuntimeB.Model->GetHeightField().GetMissCount();

	LastGrid = AreaGrid;
	LastSeenA = ResultA.SeenProbability;
	LastSeenB = ResultB.SeenProbability;
	LastRouteA = ResultA.Route.Evaluation.PointsMeters;
	LastRouteB = ResultB.Route.Evaluation.PointsMeters;
	LastObserversA = ObserverPositionsMeters(ScenarioA);
	LastObserversB = ObserverPositionsMeters(ScenarioB);
	LastObserverSignature = ObserverSignature();
	Redraw();

	// Rows estimated over unloaded tiles are wrong: come back once the terrain is there.
	TerrainRetries = Summary.TerrainMisses > 0 ? TerrainRetries + 1 : 0;
	bAwaitingTerrain = bCompareWhenTerrainLoads && Summary.TerrainMisses > 0 && TerrainRetries <= MaxTerrainRetries;

	Summary.ComputeMilliseconds = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;
	UE_LOG(LogGeoSight, Log,
		TEXT("%s: coverage A %.1f %% / B %.1f %%; route in sight A %.0f m / B %.0f m; %d rows estimated in %.0f ms; terrain misses %d"),
		*GetName(), Summary.CoverageAPercent, Summary.CoverageBPercent, Summary.RouteAExposedMeters, Summary.RouteBExposedMeters,
		Summary.RowsEstimated, Summary.ComputeMilliseconds, Summary.TerrainMisses);
}

void AScenarioComparer::Redraw()
{
	if (!LastGrid.IsSet() || !RuntimeA.Model)
	{
		return;
	}

	const Terrain::IHeightField& HeightField = *RuntimeA.DrapeHeights;
	const int32 Subdivisions = Visualization::Palette::SubdivisionsFor(LastGrid->GetCellSizeMeters());
	const Visualization::FViridisColorMap Viridis;
	const Visualization::FDivergingColorMap Diverging;
	const Visualization::FFadedColorMap SeenColors(Viridis, 0.0, Visualization::Palette::UnseenOpacity, Visualization::Palette::FullOpacity);
	const Visualization::FFadedColorMap ChangeColors(Diverging, 0.5, Visualization::Palette::NoChangeOpacity, Visualization::Palette::FullOpacity);

	if (View == EScenarioView::Difference)
	{
		TArray<double> Mapped;
		Mapped.Reserve(LastSeenA.Num());
		for (int32 Cell = 0; Cell < LastSeenA.Num(); ++Cell)
		{
			Mapped.Add(Visualization::FDivergingColorMap::FromDifference(LastSeenB[Cell] - LastSeenA[Cell]));
		}
		Visualization::FHeatmapRenderer::Apply(*OverlayMesh,
			Visualization::FHeatmapMeshBuilder::Build(*LastGrid, HeightField, AsCells(Mapped), ChangeColors, HoverMeters, Subdivisions), OverlayMaterial);
	}
	else
	{
		const TArray<double>& Seen = View == EScenarioView::ScenarioA ? LastSeenA : LastSeenB;
		Visualization::FHeatmapRenderer::Apply(*OverlayMesh,
			Visualization::FHeatmapMeshBuilder::Build(*LastGrid, HeightField, AsCells(Seen), SeenColors, HoverMeters, Subdivisions), OverlayMaterial);
	}

	const auto DrawLine = [&](UProceduralMeshComponent& Mesh, const TArray<FVector>& Points, const FColor& Color, double WidthMeters, double LiftMeters)
	{
		Visualization::FHeatmapRenderer::Apply(Mesh,
			Visualization::FRouteRibbonBuilder::BuildDraped(Points, HeightField, Color, WidthMeters, HoverMeters + LiftMeters),
			RouteMaterial ? RouteMaterial : OverlayMaterial);
	};
	DrawLine(*AreaFrameMesh, Visualization::FAreaOutline::Build(*LastGrid, HeightField), Visualization::Palette::AreaFrame, AreaFrameWidthMeters, 0.0);
	DrawLine(*RouteAMesh, LastRouteA, Visualization::Palette::ScenarioA, RouteWidthMeters, 3.0);
	DrawLine(*RouteBMesh, LastRouteB, Visualization::Palette::ScenarioB, RouteWidthMeters * RouteBWidthFactor, 6.0);
}

void AScenarioComparer::ShowScenarioA()
{
	SetView(EScenarioView::ScenarioA);
}

void AScenarioComparer::ShowScenarioB()
{
	SetView(EScenarioView::ScenarioB);
}

void AScenarioComparer::ShowDifference()
{
	SetView(EScenarioView::Difference);
}

void AScenarioComparer::SetView(EScenarioView NewView)
{
	View = NewView;
	Redraw();
}

void AScenarioComparer::ClearComparison()
{
	OverlayMesh->ClearAllMeshSections();
	RouteAMesh->ClearAllMeshSections();
	RouteBMesh->ClearAllMeshSections();
	AreaFrameMesh->ClearAllMeshSections();
	LastGrid.Reset();
	Summary = FScenarioComparisonSummary();
	InvalidateCaches();
}

void AScenarioComparer::AddObserver(bool bScenarioB, AActor* Observer)
{
	if (IsValid(Observer))
	{
		(bScenarioB ? ScenarioB : ScenarioA).Observers.AddUnique(Observer);
	}
}

AActor* AScenarioComparer::RemoveObserverNear(bool bScenarioB, const FVector& WorldLocation, double RadiusMeters)
{
	TArray<TObjectPtr<AActor>>& Observers = (bScenarioB ? ScenarioB : ScenarioA).Observers;
	int32 Closest = INDEX_NONE;
	double ClosestDistance = RadiusMeters * CentimetersPerMeter;
	for (int32 Index = 0; Index < Observers.Num(); ++Index)
	{
		if (IsValid(Observers[Index]))
		{
			const double Distance = FVector::Dist2D(Observers[Index]->GetActorLocation(), WorldLocation);
			if (Distance <= ClosestDistance)
			{
				ClosestDistance = Distance;
				Closest = Index;
			}
		}
	}
	if (Closest == INDEX_NONE)
	{
		return nullptr;
	}
	AActor* Removed = Observers[Closest];
	Observers.RemoveAt(Closest);
	return Removed;
}

void AScenarioComparer::ResetScenarioBObservers()
{
	ScenarioB.Observers = ScenarioA.Observers;
}

void AScenarioComparer::SetDetectionHalfRange(bool bScenarioB, double Meters)
{
	(bScenarioB ? ScenarioB : ScenarioA).Model.DetectionHalfRangeMeters = FMath::Max(1.0, Meters);
	(bScenarioB ? RuntimeB : RuntimeA) = FScenarioRuntime();  // the sensor changed: every row of this scenario is stale
}

void AScenarioComparer::SetWeather(bool bScenarioB, EWeatherCondition Weather)
{
	(bScenarioB ? ScenarioB : ScenarioA).Model.Weather = Weather;
	(bScenarioB ? RuntimeB : RuntimeA) = FScenarioRuntime();  // every range changed: every row of this scenario is stale
}

void AScenarioComparer::SetExposureWeight(bool bScenarioB, double Weight)
{
	(bScenarioB ? ScenarioB : ScenarioA).ExposureWeight = FMath::Max(0.0, Weight);  // route only: rows stay valid
}

void AScenarioComparer::BeginPlay()
{
	Super::BeginPlay();
	bAwaitingTerrain = bCompareWhenTerrainLoads;  // first compare as soon as the tiles are in
	TerrainRetries = 0;
	LastTerrainProbe.Reset();
	AreaStreaming->Cover(GetActorLocation(), FMath::Max(CellsX, CellsY) * CellSizeMeters * 0.5);
}

void AScenarioComparer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bAwaitingTerrain)
	{
		TickTerrainWait(DeltaSeconds);
		return;
	}
	if (!bLiveUpdate)
	{
		return;
	}

	SecondsSinceLiveCheck += DeltaSeconds;
	if (SecondsSinceLiveCheck < LiveUpdateIntervalSeconds)
	{
		return;
	}
	SecondsSinceLiveCheck = 0.0;

	if (ObserverSignature() != LastObserverSignature)
	{
		CompareScenarios();  // cheap: only moved observers are re-estimated
	}
}

#if WITH_EDITOR
void AScenarioComparer::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);

	const FName Property = Event.GetMemberPropertyName();
	if (Property == GET_MEMBER_NAME_CHECKED(AScenarioComparer, View))
	{
		Redraw();
	}
	else if (Property == GET_MEMBER_NAME_CHECKED(AScenarioComparer, ScenarioA)
		|| Property == GET_MEMBER_NAME_CHECKED(AScenarioComparer, ScenarioB)
		|| Property == GET_MEMBER_NAME_CHECKED(AScenarioComparer, CellsX)
		|| Property == GET_MEMBER_NAME_CHECKED(AScenarioComparer, CellsY)
		|| Property == GET_MEMBER_NAME_CHECKED(AScenarioComparer, CellSizeMeters))
	{
		// Sensor or area changed. (Observer list edits would not need this, but are rare.)
		InvalidateCaches();
	}
}
#endif

void AScenarioComparer::TickTerrainWait(float DeltaSeconds)
{
	SecondsSinceTerrainCheck += DeltaSeconds;
	if (SecondsSinceTerrainCheck < TerrainCheckIntervalSeconds)
	{
		return;
	}
	SecondsSinceTerrainCheck = 0.0;

	// Tiles arrive coarse and are refined: wait until two probes in a row agree.
	TOptional<TArray<double>> Probe = ProbeTerrain();  // 25 traces: cheap to repeat
	const bool bSettled = Terrain::FTerrainReadiness::IsSettled(LastTerrainProbe, Probe);
	LastTerrainProbe = MoveTemp(Probe);
	if (!bSettled)
	{
		return;
	}

	InvalidateCaches();  // drop rows estimated over missing tiles
	CompareScenarios();  // waits again if some tiles were still missing
}

TOptional<TArray<double>> AScenarioComparer::ProbeTerrain() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return {};
	}
	const Terrain::FWorldHeightField HeightField(*World, Terrain::FWorldHeightField::FSettings{}, {this});
	return Terrain::FTerrainReadiness::Probe(HeightField, MakeAreaGrid());
}

Grid::FAreaGrid AScenarioComparer::MakeAreaGrid() const
{
	return Grid::FAreaGrid::Centered(FVector2D(GetActorLocation() / CentimetersPerMeter), CellSizeMeters, CellsX, CellsY);
}

void AScenarioComparer::InvalidateCaches()
{
	RuntimeA = FScenarioRuntime();
	RuntimeB = FScenarioRuntime();
	CellHeightsMeters.Reset();
}

void AScenarioComparer::EnsureRuntime(const UWorld& World, const FWhatIfScenario& WhatIf, FScenarioRuntime& Runtime)
{
	if (Runtime.Cache)
	{
		return;
	}

	TArray<const AActor*> Ignored{this};
	for (const AActor* Observer : ScenarioA.Observers)
	{
		Ignored.Add(Observer);
	}
	for (const AActor* Observer : ScenarioB.Observers)
	{
		Ignored.Add(Observer);
	}

	const Grid::FAreaGrid AreaGrid = MakeAreaGrid();

	Runtime.Model = MakeUnique<Visibility::FWorldVisibilityModel>(World, WhatIf.Model, Ignored);
	Runtime.DrapeHeights = MakeUnique<Terrain::FMemoizedHeightField>(Runtime.Model->GetHeightField());
	Runtime.Cache = MakeUnique<Scenario::FVisibilityRowCache>(Runtime.Model->GetEstimator(), AreaGrid, Runtime.Model->GetSettings());
}

TArray<FVector2D> AScenarioComparer::ObserverPositionsMeters(const FWhatIfScenario& WhatIf) const
{
	TArray<FVector2D> Positions;
	for (const AActor* Observer : WhatIf.Observers)
	{
		if (IsValid(Observer))
		{
			Positions.Add(FVector2D(Observer->GetActorLocation() / CentimetersPerMeter));
		}
	}
	return Positions;
}

uint32 AScenarioComparer::ObserverSignature() const
{
	uint32 Hash = 0;
	for (const FWhatIfScenario* WhatIf : {&ScenarioA, &ScenarioB})
	{
		for (const FVector2D& Position : ObserverPositionsMeters(*WhatIf))
		{
			Hash = HashCombine(Hash, GetTypeHash(Position));
		}
		Hash = HashCombine(Hash, GetTypeHash(WhatIf->Observers.Num()));
	}
	return Hash;
}

void AScenarioComparer::ExportGeoJson()
{
	const TOptional<Geo::FGeoreferenceConverter> Converter = Geo::FGeoreferenceConverter::ForWorldOf(*this);
	if (!Converter || !LastGrid.IsSet() || !RuntimeA.DrapeHeights || !RuntimeB.DrapeHeights)
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: nothing to export. Run Compare Scenarios first (the level needs a CesiumGeoreference)."), *GetName());
		return;
	}

	Export::FGeoJsonFeatureCollection Collection;

	// Observers, with the share of the area each one sees on its own (rows are already cached).
	const auto AddObservers = [&](const TCHAR* Scenario, const FWhatIfScenario& WhatIf, FScenarioRuntime& Runtime,
		const TArray<FVector2D>& Positions, double ScenarioCoveragePercent)
	{
		for (int32 Index = 0; Index < Positions.Num(); ++Index)
		{
			const FVector2D& Position = Positions[Index];
			const TArray<double>& Row = Runtime.Cache->GetRow(Position);
			double Coverage = 0.0;
			for (const double Probability : Row)
			{
				Coverage += Probability / FMath::Max(1, Row.Num());
			}
			const FVector Ground(Position, Runtime.DrapeHeights->HeightAt(Position.X, Position.Y));
			Collection.AddPoint(Converter->ToLongitudeLatitude(Ground), Export::FGeoJsonProperties()
				.Add(TEXT("kind"), TEXT("observer"))
				.Add(TEXT("scenario"), Scenario)
				.Add(TEXT("scenario_name"), WhatIf.Name)
				.Add(TEXT("name"), FString::Printf(TEXT("%s observer %d"), Scenario, Index + 1))
				.Add(TEXT("coverage_percent"), Coverage * 100.0)
				.Add(TEXT("scenario_coverage_percent"), ScenarioCoveragePercent)
				.Add(TEXT("ground_height_m"), Ground.Z));
		}
	};
	AddObservers(TEXT("A"), ScenarioA, RuntimeA, LastObserversA, Summary.CoverageAPercent);
	AddObservers(TEXT("B"), ScenarioB, RuntimeB, LastObserversB, Summary.CoverageBPercent);

	const auto AddRoute = [&](const TCHAR* Scenario, const TArray<FVector>& PointsMeters, double LengthMeters, double ExposedMeters, double ExposureWeight)
	{
		TArray<FVector2D> LongitudeLatitude;
		for (const FVector& Point : PointsMeters)
		{
			LongitudeLatitude.Add(Converter->ToLongitudeLatitude(Point));
		}
		Collection.AddLineString(LongitudeLatitude, Export::FGeoJsonProperties()
			.Add(TEXT("kind"), TEXT("least_visible_route"))
			.Add(TEXT("scenario"), Scenario)
			.Add(TEXT("length_m"), LengthMeters)
			.Add(TEXT("exposed_m"), ExposedMeters)
			.Add(TEXT("exposure_weight"), ExposureWeight));
	};
	AddRoute(TEXT("A"), LastRouteA, Summary.RouteALengthMeters, Summary.RouteAExposedMeters, ScenarioA.ExposureWeight);
	AddRoute(TEXT("B"), LastRouteB, Summary.RouteBLengthMeters, Summary.RouteBExposedMeters, ScenarioB.ExposureWeight);

	if (bExportMapCells)
	{
		Collection.AddGridCells(*LastGrid,
			[&](const FVector2D& Meters)
			{
				return Converter->ToLongitudeLatitude(FVector(Meters, GetActorLocation().Z / CentimetersPerMeter));
			},
			[&](int32 Cell)
			{
				const double A = LastSeenA.IsValidIndex(Cell) ? LastSeenA[Cell] : 0.0;
				const double B = LastSeenB.IsValidIndex(Cell) ? LastSeenB[Cell] : 0.0;
				return Export::FGeoJsonProperties()
					.Add(TEXT("kind"), TEXT("map_cell"))
					.Add(TEXT("cell"), Cell)
					.Add(TEXT("probability_a"), A)
					.Add(TEXT("probability_b"), B)
					.Add(TEXT("difference"), B - A);
			});
	}

	Export::FGeoJsonFile::Save(Collection, GetName());
}
