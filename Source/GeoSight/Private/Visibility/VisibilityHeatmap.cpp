// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/VisibilityHeatmap.h"

#include "Engine/World.h"
#include "GeoSight.h"
#include "Grid/AreaGrid.h"
#include "HAL/PlatformTime.h"
#include "ProceduralMeshComponent.h"
#include "Visibility/WorldVisibilityModel.h"
#include "Visualization/ColorMap.h"
#include "Visualization/HeatmapMeshBuilder.h"
#include "Visualization/HeatmapRenderer.h"
#include "Visualization/OverlayPalette.h"

using namespace GeoSight;

namespace
{
	constexpr double CentimetersPerMeter = 100.0;
}

AVisibilityHeatmap::AVisibilityHeatmap()
{
	PrimaryActorTick.bCanEverTick = false;

	HeatmapMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HeatmapMesh"));
	HeatmapMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Must never block the traces it visualises.
	HeatmapMesh->SetCastShadow(false);
	RootComponent = HeatmapMesh;
}

void AVisibilityHeatmap::ComputeHeatmap()
{
	const UWorld* World = GetWorld();
	if (!World || !IsValid(Observer))
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: set an Observer actor before computing."), *GetName());
		return;
	}

	const double StartSeconds = FPlatformTime::Seconds();

	const Visibility::FWorldVisibilityModel VisibilityModel(*World, Model, {this, Observer.Get()});

	const FVector CenterMeters = GetActorLocation() / CentimetersPerMeter;
	const FVector ObserverMeters = Observer->GetActorLocation() / CentimetersPerMeter;
	const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D(CenterMeters), CellSizeMeters, CellsX, CellsY);

	const TArray<Visibility::FCellVisibility> Cells =
		VisibilityModel.GetEstimator().Estimate(AreaGrid, FVector2D(ObserverMeters), VisibilityModel.GetSettings());

	const Visualization::FViridisColorMap Viridis;
	const Visualization::FFadedColorMap ColorMap(Viridis, 0.0, Visualization::Palette::UnseenOpacity, Visualization::Palette::FullOpacity);
	Visualization::FHeatmapRenderer::Apply(*HeatmapMesh,
		Visualization::FHeatmapMeshBuilder::Build(AreaGrid, VisibilityModel.GetHeightField(), Cells, ColorMap, HoverMeters,
			Visualization::Palette::SubdivisionsFor(CellSizeMeters)),
		HeatmapMaterial);

	// Summary for the Details panel and the log.
	double ProbabilitySum = 0.0;
	LastMaxStandardError = 0.0;
	for (const Visibility::FCellVisibility& Cell : Cells)
	{
		ProbabilitySum += Cell.Probability;
		LastMaxStandardError = FMath::Max(LastMaxStandardError, Cell.StandardError);
	}
	LastMeanProbability = Cells.Num() > 0 ? ProbabilitySum / Cells.Num() : 0.0;
	LastTerrainMisses = VisibilityModel.GetHeightField().GetMissCount();
	LastComputeMilliseconds = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;

	UE_LOG(LogGeoSight, Log,
		TEXT("%s: %d cells x %d samples in %.1f ms (mean P %.3f, max SE %.3f, terrain misses %d)"),
		*GetName(), AreaGrid.Num(), Model.SamplesPerCell, LastComputeMilliseconds, LastMeanProbability, LastMaxStandardError, LastTerrainMisses);

	if (LastTerrainMisses > 0)
	{
		UE_LOG(LogGeoSight, Warning,
			TEXT("%s: %d height traces found no terrain. Let the Cesium tiles load (move the camera over the area) and compute again."),
			*GetName(), LastTerrainMisses);
	}
	if (!HeatmapMaterial)
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: no HeatmapMaterial set, so the colours are not shown."), *GetName());
	}
}

void AVisibilityHeatmap::ClearHeatmap()
{
	HeatmapMesh->ClearAllMeshSections();
	LastComputeMilliseconds = 0.0;
	LastMeanProbability = 0.0;
	LastMaxStandardError = 0.0;
	LastTerrainMisses = 0;
}
