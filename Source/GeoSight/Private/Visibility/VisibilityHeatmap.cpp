// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visibility/VisibilityHeatmap.h"

#include "Detection/LogisticDetectionModel.h"
#include "Engine/World.h"
#include "GeoSight.h"
#include "Grid/AreaGrid.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Sampling/StratifiedCellSampler.h"
#include "Terrain/WorldHeightField.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visibility/WorldLineOfSightQuery.h"
#include "Visualization/ColorMap.h"
#include "Visualization/HeatmapMeshBuilder.h"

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

	// Engine adapters (Unreal world -> metre-based core interfaces).
	const TArray<const AActor*> Ignored{this, Observer.Get()};
	const Terrain::FWorldHeightField HeightField(*World, Terrain::FWorldHeightField::FSettings{}, Ignored);
	const Visibility::FWorldLineOfSightQuery LineOfSight(*World, ECC_Visibility, Ignored);

	// Engine-independent strategy objects.
	const Sampling::FStratifiedCellSampler Sampler;
	const Detection::FLogisticDetectionModel DetectionModel(DetectionHalfRangeMeters, DetectionFalloffMeters);
	const Visibility::FMonteCarloVisibilityEstimator Estimator(LineOfSight, HeightField, Sampler, DetectionModel);

	const FVector CenterMeters = GetActorLocation() / CentimetersPerMeter;
	const FVector ObserverMeters = Observer->GetActorLocation() / CentimetersPerMeter;
	const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D(CenterMeters), CellSizeMeters, CellsX, CellsY);

	Visibility::FMonteCarloSettings Settings;
	Settings.SamplesPerCell = SamplesPerCell;
	Settings.Seed = Seed;
	Settings.Heights = Visibility::FSightHeights{ObserverEyeHeightMeters, TargetHeightMeters};
	Settings.Noise = Visibility::FSensorNoise{ObserverPositionSigmaMeters, EyeHeightSigmaMeters};
	Settings.bParallel = bParallelTraces;

	const TArray<Visibility::FCellVisibility> Cells = Estimator.Estimate(AreaGrid, FVector2D(ObserverMeters), Settings);

	const Visualization::FViridisColorMap ColorMap;
	const Visualization::FHeatmapMesh Mesh = Visualization::FHeatmapMeshBuilder::Build(AreaGrid, HeightField, Cells, ColorMap, HoverMeters);

	// Metres in world space -> centimetres in this component's local space.
	const FTransform& ActorTransform = GetActorTransform();
	TArray<FVector> LocalVertices;
	LocalVertices.Reserve(Mesh.VerticesMeters.Num());
	for (const FVector& Vertex : Mesh.VerticesMeters)
	{
		LocalVertices.Add(ActorTransform.InverseTransformPosition(Vertex * CentimetersPerMeter));
	}
	TArray<FVector> LocalNormals;
	LocalNormals.Reserve(Mesh.Normals.Num());
	for (const FVector& Normal : Mesh.Normals)
	{
		LocalNormals.Add(ActorTransform.InverseTransformVectorNoScale(Normal));
	}

	HeatmapMesh->ClearAllMeshSections();
	const TArray<FVector2D> NoUVs;
	const TArray<FProcMeshTangent> NoTangents;
	HeatmapMesh->CreateMeshSection(0, LocalVertices, Mesh.Triangles, LocalNormals, NoUVs, Mesh.Colors, NoTangents, /*bCreateCollision*/ false);
	if (HeatmapMaterial)
	{
		HeatmapMesh->SetMaterial(0, HeatmapMaterial);
	}

	// Summary for the Details panel, the log and the README performance table.
	double ProbabilitySum = 0.0;
	LastMaxStandardError = 0.0;
	for (const Visibility::FCellVisibility& Cell : Cells)
	{
		ProbabilitySum += Cell.Probability;
		LastMaxStandardError = FMath::Max(LastMaxStandardError, Cell.StandardError);
	}
	LastMeanProbability = Cells.Num() > 0 ? ProbabilitySum / Cells.Num() : 0.0;
	LastTerrainMisses = HeightField.GetMissCount();
	LastComputeMilliseconds = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;

	UE_LOG(LogGeoSight, Log,
		TEXT("%s: %d cells x %d samples in %.1f ms (mean P %.3f, max SE %.3f, terrain misses %d)"),
		*GetName(), AreaGrid.Num(), SamplesPerCell, LastComputeMilliseconds, LastMeanProbability, LastMaxStandardError, LastTerrainMisses);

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
