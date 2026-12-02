// Copyright (c) 2026 Ender Erol. MIT License.

#include "Scenario/ScenarioComparer.h"

#include "Engine/World.h"
#include "Geo/GeoreferenceConverter.h"
#include "GeoSight.h"
#include "HAL/PlatformTime.h"
#include "ProceduralMeshComponent.h"
#include "Routing/GridRouteGraph.h"
#include "Scenario/ScenarioEvaluator.h"
#include "Visualization/ColorMap.h"
#include "Visualization/HeatmapMeshBuilder.h"
#include "Visualization/HeatmapRenderer.h"
#include "Visualization/RouteRibbonBuilder.h"

using namespace GeoSight;

namespace
{
	constexpr double CentimetersPerMeter = 100.0;
	const FColor RouteAColor(0, 200, 255);   // cyan
	const FColor RouteBColor(255, 40, 200);  // magenta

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
	PrimaryActorTick.bCanEverTick = true;  // only for Live Update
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
}

void AScenarioComparer::CompareScenarios()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const double StartSeconds = FPlatformTime::Seconds();

	// The area follows the actor; moving it invalidates every cached row.
	if (!GetActorLocation().Equals(CachedCenter))
	{
		InvalidateCaches();
		CachedCenter = GetActorLocation();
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
	LastObserverSignature = ObserverSignature();
	Redraw();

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

	const Terrain::IHeightField& HeightField = RuntimeA.Model->GetHeightField();
	const Visualization::FViridisColorMap Viridis;
	const Visualization::FDivergingColorMap Diverging;

	if (View == EScenarioView::Difference)
	{
		TArray<double> Mapped;
		Mapped.Reserve(LastSeenA.Num());
		for (int32 Cell = 0; Cell < LastSeenA.Num(); ++Cell)
		{
			Mapped.Add(Visualization::FDivergingColorMap::FromDifference(LastSeenB[Cell] - LastSeenA[Cell]));
		}
		Visualization::FHeatmapRenderer::Apply(*OverlayMesh,
			Visualization::FHeatmapMeshBuilder::Build(*LastGrid, HeightField, AsCells(Mapped), Diverging, HoverMeters), OverlayMaterial);
	}
	else
	{
		const TArray<double>& Seen = View == EScenarioView::ScenarioA ? LastSeenA : LastSeenB;
		Visualization::FHeatmapRenderer::Apply(*OverlayMesh,
			Visualization::FHeatmapMeshBuilder::Build(*LastGrid, HeightField, AsCells(Seen), Viridis, HoverMeters), OverlayMaterial);
	}

	auto DrawRoute = [&](UProceduralMeshComponent& Mesh, const TArray<FVector>& Points, const FColor& Color, double Lift)
	{
		TArray<double> Zeros;
		Zeros.Init(0.0, Points.Num());
		const Visualization::FConstantColorMap Constant(Color);
		Visualization::FHeatmapRenderer::Apply(Mesh,
			Visualization::FRouteRibbonBuilder::Build(Points, Zeros, Constant, RouteWidthMeters, HoverMeters + Lift), OverlayMaterial);
	};
	DrawRoute(*RouteAMesh, LastRouteA, RouteAColor, 1.0);
	DrawRoute(*RouteBMesh, LastRouteB, RouteBColor, 1.5);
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

void AScenarioComparer::SetDetectionHalfRange(bool bScenarioB, double Meters)
{
	(bScenarioB ? ScenarioB : ScenarioA).Model.DetectionHalfRangeMeters = FMath::Max(1.0, Meters);
	(bScenarioB ? RuntimeB : RuntimeA) = FScenarioRuntime();  // the sensor changed: every row of this scenario is stale
}

void AScenarioComparer::SetExposureWeight(bool bScenarioB, double Weight)
{
	(bScenarioB ? ScenarioB : ScenarioA).ExposureWeight = FMath::Max(0.0, Weight);  // route only: rows stay valid
}

void AScenarioComparer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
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

	const FVector CenterMeters = GetActorLocation() / CentimetersPerMeter;
	const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D(CenterMeters), CellSizeMeters, CellsX, CellsY);

	Runtime.Model = MakeUnique<Visibility::FWorldVisibilityModel>(World, WhatIf.Model, Ignored);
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
