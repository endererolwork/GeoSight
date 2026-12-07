// Copyright (c) 2026 Ender Erol. MIT License.

#include "Placement/ObserverPlacementPlanner.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Export/GeoJsonFile.h"
#include "Export/GeoJsonWriter.h"
#include "Geo/GeoreferenceConverter.h"
#include "GeoSight.h"
#include "Grid/AreaGrid.h"
#include "HAL/PlatformTime.h"
#include "Placement/AnnealingPlacementStrategy.h"
#include "Placement/CoverageMatrixBuilder.h"
#include "Placement/CoverageObjective.h"
#include "Placement/GreedyPlacementStrategy.h"
#include "Placement/HilltopSiteGenerator.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Visibility/WorldVisibilityModel.h"
#include "Visualization/ColorMap.h"
#include "Visualization/HeatmapMeshBuilder.h"
#include "Visualization/HeatmapRenderer.h"
#include "Visualization/OverlayPalette.h"
#include "Visualization/TowerMeshBuilder.h"

using namespace GeoSight;

namespace
{
	constexpr double MarkerDiameterMeters = 8.0;
	constexpr double CandidateMarkerHeightMeters = 10.0;

	/** The engine cylinder is 1 m wide and 1 m tall with its pivot at the centre. */
	FTransform MarkerTransform(const FVector& GroundMeters, double HeightMeters)
	{
		const FVector Location = (GroundMeters + FVector(0.0, 0.0, HeightMeters * 0.5)) * CentimetersPerMeter;
		return FTransform(FQuat::Identity, Location, FVector(MarkerDiameterMeters, MarkerDiameterMeters, HeightMeters));
	}

	UInstancedStaticMeshComponent* CreateMarkers(AActor& Owner, const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* Markers = Owner.CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Markers->SetStaticMesh(Mesh);
		Markers->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Must never block the traces.
		Markers->SetCastShadow(false);
		return Markers;
	}

	FVector OnGround(const Terrain::IHeightField& HeightField, const FVector2D& SiteMeters)
	{
		return FVector(SiteMeters.X, SiteMeters.Y, HeightField.HeightAt(SiteMeters.X, SiteMeters.Y));
	}
}

AObserverPlacementPlanner::AObserverPlacementPlanner()
{
	PrimaryActorTick.bCanEverTick = false;
	Model.SamplesPerCell = 8;  // cost is candidates x cells x samples

	CoverageMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CoverageMesh"));
	CoverageMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoverageMesh->SetCastShadow(false);
	RootComponent = CoverageMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	ChosenSiteTowers = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ChosenSiteTowers"));
	ChosenSiteTowers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ChosenSiteTowers->SetupAttachment(RootComponent);
	CandidateSiteMarkers = CreateMarkers(*this, TEXT("CandidateSiteMarkers"), Cylinder.Object);
	CandidateSiteMarkers->SetupAttachment(RootComponent);
}

void AObserverPlacementPlanner::OptimiseObservers()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const Visibility::FWorldVisibilityModel VisibilityModel(*World, Model, {this});
	const Terrain::IHeightField& HeightField = VisibilityModel.GetHeightField();

	const FVector CenterMeters = GetActorLocation() / CentimetersPerMeter;
	const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D(CenterMeters), CellSizeMeters, CellsX, CellsY);

	// 1. Candidates on high ground.
	const Placement::FHilltopSiteGenerator Generator(Placement::FHilltopSiteGenerator::FSettings{MaxCandidateSites, MinSiteSeparationMeters});
	const TArray<FVector2D> Sites = Generator.Generate(AreaGrid, HeightField);

	// 2. Coverage matrix: the expensive part (candidates x cells x samples traces).
	const double MatrixStart = FPlatformTime::Seconds();
	const Placement::FCoverageMatrix Matrix =
		Placement::FCoverageMatrixBuilder::Build(VisibilityModel.GetEstimator(), AreaGrid, Sites, VisibilityModel.GetSettings());
	LastCoverageMatrixMilliseconds = (FPlatformTime::Seconds() - MatrixStart) * 1000.0;

	// 3. Strategy: greedy, optionally refined by annealing (decorator over greedy).
	const double OptimiseStart = FPlatformTime::Seconds();
	const Placement::FCoverageObjective Objective(Matrix);
	const Placement::FGreedyPlacementStrategy Greedy;
	const Placement::FAnnealingPlacementStrategy Annealing(Greedy,
		Placement::FAnnealingPlacementStrategy::FSettings{AnnealingIterations, 0.02, 1e-3, Model.Seed});
	const Placement::IObserverPlacementStrategy& Strategy = bRefineWithAnnealing
		? static_cast<const Placement::IObserverPlacementStrategy&>(Annealing)
		: static_cast<const Placement::IObserverPlacementStrategy&>(Greedy);

	const Placement::FPlacementResult Result = Strategy.Place(Objective, ObserverCount);
	LastSiteCoveragePercent.Reset();
	for (const int32 Site : Result.Sites)
	{
		LastSiteCoveragePercent.Add(Objective.EvaluateFraction({Site}) * 100.0);
	}
	LastOptimiseMilliseconds = (FPlatformTime::Seconds() - OptimiseStart) * 1000.0;
	LastCoveragePercent = Result.CoverageFraction * 100.0;
	LastGreedyCoveragePercent = bRefineWithAnnealing
		? Greedy.Place(Objective, ObserverCount).CoverageFraction * 100.0
		: LastCoveragePercent;
	LastCandidateCount = Sites.Num();

	// Display: combined coverage overlay.
	LastGrid = AreaGrid;
	LastCombinedProbability = Objective.CombinedProbability(Result.Sites);
	TArray<Visibility::FCellVisibility> Combined;
	for (const double Probability : LastCombinedProbability)
	{
		Combined.Add(Visibility::FCellVisibility{Probability, 0.0});
	}
	const Visualization::FViridisColorMap Viridis;
	const Visualization::FFadedColorMap ColorMap(Viridis, 0.0, Visualization::Palette::UnseenOpacity, Visualization::Palette::FullOpacity);
	Visualization::FHeatmapRenderer::Apply(*CoverageMesh,
		Visualization::FHeatmapMeshBuilder::Build(AreaGrid, HeightField, Combined, ColorMap, HoverMeters,
			Visualization::Palette::SubdivisionsFor(CellSizeMeters)),
		HeatmapMaterial);

	// Display: towers on the chosen sites, short posts on the other candidates.
	CandidateSiteMarkers->ClearInstances();
	LastChosenSites.Reset();
	for (int32 Site = 0; Site < Sites.Num(); ++Site)
	{
		if (!Result.Sites.Contains(Site))
		{
			CandidateSiteMarkers->AddInstance(MarkerTransform(OnGround(HeightField, Sites[Site]), CandidateMarkerHeightMeters), /*bWorldSpace*/ true);
		}
	}
	Visualization::FHeatmapMesh Towers;
	for (const int32 Site : Result.Sites)
	{
		const FVector Ground = OnGround(HeightField, Sites[Site]);
		Visualization::FTowerMeshBuilder::Append(Towers, Ground, Visualization::Palette::SuggestedSite, TowerScale);
		LastChosenSites.Add(Ground * CentimetersPerMeter);
	}
	Visualization::FHeatmapRenderer::Apply(*ChosenSiteTowers, Towers, TowerMaterial);

	LastTerrainMisses = VisibilityModel.GetHeightField().GetMissCount();

	UE_LOG(LogGeoSight, Log,
		TEXT("%s: %d of %d candidates -> coverage %.1f %% (greedy %.1f %%); matrix %d cells x %d samples in %.0f ms, optimise %.1f ms, %d evaluations, terrain misses %d"),
		*GetName(), Result.Sites.Num(), Sites.Num(), LastCoveragePercent, LastGreedyCoveragePercent,
		AreaGrid.Num(), Model.SamplesPerCell, LastCoverageMatrixMilliseconds, LastOptimiseMilliseconds, Result.GainEvaluations, LastTerrainMisses);

	if (LastTerrainMisses > 0)
	{
		UE_LOG(LogGeoSight, Warning,
			TEXT("%s: %d height traces found no terrain. Let the Cesium tiles load (move the camera over the area) and optimise again."),
			*GetName(), LastTerrainMisses);
	}
}

void AObserverPlacementPlanner::ClearPlan()
{
	CoverageMesh->ClearAllMeshSections();
	ChosenSiteTowers->ClearAllMeshSections();
	CandidateSiteMarkers->ClearInstances();
	LastChosenSites.Reset();
	LastSiteCoveragePercent.Reset();
	LastGrid.Reset();
	LastCombinedProbability.Reset();
	LastCoveragePercent = 0.0;
	LastGreedyCoveragePercent = 0.0;
	LastCandidateCount = 0;
	LastCoverageMatrixMilliseconds = 0.0;
	LastOptimiseMilliseconds = 0.0;
	LastTerrainMisses = 0;
}

void AObserverPlacementPlanner::ExportGeoJson()
{
	const TOptional<Geo::FGeoreferenceConverter> Converter = Geo::FGeoreferenceConverter::ForWorldOf(*this);
	if (!Converter || !LastGrid.IsSet())
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: nothing to export. Run Optimise Observers first (the level needs a CesiumGeoreference)."), *GetName());
		return;
	}

	Export::FGeoJsonFeatureCollection Collection;
	for (int32 Rank = 0; Rank < LastChosenSites.Num(); ++Rank)
	{
		const FVector GroundMeters = LastChosenSites[Rank] / CentimetersPerMeter;
		Collection.AddPoint(Converter->ToLongitudeLatitude(GroundMeters), Export::FGeoJsonProperties()
			.Add(TEXT("kind"), TEXT("observer"))
			.Add(TEXT("name"), FString::Printf(TEXT("Observer %d"), Rank + 1))
			.Add(TEXT("pick_order"), Rank + 1)
			.Add(TEXT("coverage_percent"), LastSiteCoveragePercent.IsValidIndex(Rank) ? LastSiteCoveragePercent[Rank] : 0.0)
			.Add(TEXT("combined_coverage_percent"), LastCoveragePercent)
			.Add(TEXT("ground_height_m"), GroundMeters.Z));
	}

	if (bExportCoverageCells)
	{
		const double CellZ = GetActorLocation().Z / CentimetersPerMeter;
		Collection.AddGridCells(*LastGrid,
			[&](const FVector2D& Meters) { return Converter->ToLongitudeLatitude(FVector(Meters, CellZ)); },
			[&](int32 Cell)
			{
				return Export::FGeoJsonProperties()
					.Add(TEXT("kind"), TEXT("coverage_cell"))
					.Add(TEXT("cell"), Cell)
					.Add(TEXT("probability"), LastCombinedProbability.IsValidIndex(Cell) ? LastCombinedProbability[Cell] : 0.0);
			});
	}

	Export::FGeoJsonFile::Save(Collection, GetName());
}
