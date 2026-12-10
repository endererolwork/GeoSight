// Copyright (c) 2026 Ender Erol. MIT License.

#include "Patrol/PatrolVehicle.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Detection/LogisticDetectionModel.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "GeoSight.h"
#include "Patrol/PatrolSimulation.h"
#include "Patrol/PointExposure.h"
#include "ProceduralMeshComponent.h"
#include "Scenario/ScenarioComparer.h"
#include "Terrain/MemoizedHeightField.h"
#include "Terrain/WorldHeightField.h"
#include "Visibility/WorldLineOfSightQuery.h"
#include "Visualization/HeatmapRenderer.h"
#include "Visualization/OverlayPalette.h"
#include "Visualization/PatrolMeshBuilder.h"
#include "Visualization/RouteRibbonBuilder.h"

using namespace GeoSight;

namespace
{
	constexpr double TrailRedrawSeconds = 0.2;
	constexpr double MinPlaybackSpeed = 0.25;
	constexpr double MaxPlaybackSpeed = 16.0;
	constexpr double SightLineHalfWidthMeters = 2.5;

	UProceduralMeshComponent* CreateWorldMesh(AActor& Owner, const TCHAR* Name, USceneComponent* Parent)
	{
		UProceduralMeshComponent* Mesh = Owner.CreateDefaultSubobject<UProceduralMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);  // must never block the traces
		Mesh->SetCastShadow(false);
		Mesh->SetUsingAbsoluteLocation(true);  // stays in the world frame while the actor moves
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
		return Mesh;
	}
}

APatrolVehicle::APatrolVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	SetActorEnableCollision(false);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Body = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Trail = CreateWorldMesh(*this, TEXT("Trail"), Root);
	Beacon = CreateWorldMesh(*this, TEXT("Beacon"), Root);
	SightLines = CreateWorldMesh(*this, TEXT("SightLines"), Root);

	CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
	CameraArm->SetupAttachment(Root);
	CameraArm->TargetArmLength = 18000.0f;  // 180 m behind
	CameraArm->SetRelativeRotation(FRotator(-28.0f, 0.0f, 0.0f));
	CameraArm->bDoCollisionTest = false;
	CameraArm->bEnableCameraLag = true;
	CameraArm->bEnableCameraRotationLag = true;
	CameraArm->CameraRotationLagSpeed = 3.0f;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraArm);
}

void APatrolVehicle::DrivePatrol()
{
	if (!StartPatrol())
	{
		UE_LOG(LogGeoSight, Warning, TEXT("%s: no route to drive yet. Compare the scenarios first."), *GetName());
	}
}

bool APatrolVehicle::StartPatrol()
{
	UWorld* World = GetWorld();
	if (World && !Comparer)
	{
		for (TActorIterator<AScenarioComparer> It(World); It; ++It)
		{
			Comparer = *It;
			break;
		}
	}
	if (!World || !Comparer || Comparer->GetRoutePointsMeters(/*bScenarioB*/ true).Num() < 2)
	{
		return false;
	}

	// The towers see the same sensor as the map of B; the target is the vehicle's roof.
	const FWhatIfScenario& ScenarioB = Comparer->GetScenario(/*bScenarioB*/ true);
	TArray<const AActor*> Ignored{this, Comparer};
	for (const AActor* Observer : ScenarioB.Observers)
	{
		Ignored.Add(Observer);
	}

	Simulation.Reset();  // refers to the adapters below: drop it first
	Evaluator.Reset();
	HeightField = MakeUnique<Terrain::FWorldHeightField>(*World, Terrain::FWorldHeightField::FSettings{}, Ignored);
	DrapeHeights = MakeUnique<Terrain::FMemoizedHeightField>(*HeightField);
	LineOfSight = MakeUnique<Visibility::FWorldLineOfSightQuery>(*World, ECC_Visibility, Ignored);
	DetectionModel = MakeUnique<Detection::FLogisticDetectionModel>(ScenarioB.Model.DetectionHalfRangeMeters, ScenarioB.Model.DetectionFalloffMeters);
	WeatherModel = MakeUnique<Detection::FWeatherDetectionModel>(*DetectionModel, ScenarioB.Model.ToWeather());
	Evaluator = MakeUnique<Patrol::FPointExposureEvaluator>(*LineOfSight, *WeatherModel,
		Visibility::FSightHeights{ScenarioB.Model.ObserverEyeHeightMeters, TargetHeightMeters});

	TArray<FVector> Towers;
	for (const AActor* Observer : ScenarioB.Observers)
	{
		if (IsValid(Observer))
		{
			const FVector Meters = Observer->GetActorLocation() / CentimetersPerMeter;
			Towers.Add(FVector(Meters.X, Meters.Y, HeightField->HeightAt(Meters.X, Meters.Y)));
		}
	}

	Patrol::FPatrolSettings Settings;
	Settings.SpeedMetersPerSecond = SpeedMetersPerSecond;
	Settings.Meter = Patrol::FDetectionMeter::FSettings{SecondsToDetect, DrainPerSecond};
	Simulation = MakeUnique<Patrol::FPatrolSimulation>(
		Patrol::FPolylinePath(Comparer->GetRoutePointsMeters(/*bScenarioB*/ true)), *HeightField, *Evaluator, MoveTemp(Towers), Settings);

	Beacon->ClearAllMeshSections();
	bBeaconDrawn = false;
	SecondsSinceTrail = TrailRedrawSeconds;  // draw at once
	Body->SetVisibility(true);
	UpdateVehicle();
	DrawTrail();
	UpdateStatus();

	UE_LOG(LogGeoSight, Log, TEXT("%s: patrol of %.0f m against %d towers started"),
		*GetName(), Simulation->GetPath().GetLengthMeters(), Simulation->GetObserverGroundMeters().Num());
	return true;
}

void APatrolVehicle::StopPatrol()
{
	Simulation.Reset();
	Trail->ClearAllMeshSections();
	Beacon->ClearAllMeshSections();
	Body->ClearAllMeshSections();
	SightLines->ClearAllMeshSections();
	bBeaconDrawn = false;
	UpdateStatus();
}

void APatrolVehicle::ScalePlaybackSpeed(double Factor)
{
	SetPlaybackSpeed(PlaybackSpeed * Factor);
}

void APatrolVehicle::SetPlaybackSpeed(double Speed)
{
	PlaybackSpeed = FMath::Clamp(Speed, MinPlaybackSpeed, MaxPlaybackSpeed);
	UpdateStatus();
}

void APatrolVehicle::UpdateStatus()
{
	Status = FPatrolStatus();
	Status.PlaybackSpeed = PlaybackSpeed;
	if (!Simulation)
	{
		return;
	}
	Status.bHasRun = true;
	Status.bFinished = Simulation->IsFinished();
	Status.bDetected = Simulation->IsDetected();
	Status.MeterLevel = Simulation->GetMeterLevel();
	Status.SeenProbability = Simulation->GetExposure().SeenProbability;
	Status.TowersInSight = Simulation->GetExposure().NumInSight();
	Status.Towers = Simulation->GetObserverGroundMeters().Num();
	Status.DistanceMeters = Simulation->GetDistanceMeters();
	Status.LengthMeters = Simulation->GetPath().GetLengthMeters();
	Status.ExposedMeters = Simulation->GetExposedMeters();
	if (const TOptional<Patrol::FDetectionEvent>& Detection = Simulation->GetDetection())
	{
		Status.DetectedAtMeters = Detection->DistanceMeters;
		Status.DetectedAfterSeconds = Detection->ElapsedSeconds;
	}
}

void APatrolVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Simulation)
	{
		return;
	}

	if (!Simulation->IsFinished())
	{
		Simulation->Advance(DeltaSeconds * PlaybackSpeed);
		UpdateVehicle();
		UpdateStatus();
		if (Simulation->IsFinished())
		{
			UE_LOG(LogGeoSight, Log, TEXT("%s: patrol finished after %.1f s, %s, %.0f m of %.0f m driven in sight"),
				*GetName(), Simulation->GetElapsedSeconds(), Simulation->IsDetected() ? TEXT("detected") : TEXT("never detected"),
				Simulation->GetExposedMeters(), Simulation->GetPath().GetLengthMeters());
		}
	}

	SecondsSinceTrail += DeltaSeconds;
	if (SecondsSinceTrail >= TrailRedrawSeconds)
	{
		SecondsSinceTrail = 0.0;
		DrawTrail();
	}
	if (Simulation->IsDetected() && !bBeaconDrawn)
	{
		DrawBeacon();
	}
	DrawSightLines();
}

void APatrolVehicle::EndPlay(const EEndPlayReason::Type Reason)
{
	Simulation.Reset();
	Evaluator.Reset();
	Super::EndPlay(Reason);
}

void APatrolVehicle::UpdateVehicle()
{
	const FVector Direction = Simulation->GetDirection();
	SetActorLocationAndRotation(Simulation->GetPositionMeters() * CentimetersPerMeter, FVector(Direction.X, Direction.Y, 0.0).Rotation());

	if (Body->GetNumSections() == 0)
	{
		// Built once facing +X in the actor's frame; moving the actor moves it.
		Visualization::FHeatmapMesh Mesh;
		Visualization::FPatrolMeshBuilder::AppendVehicle(Mesh, FVector::ZeroVector, FVector::ForwardVector,
			Visualization::Palette::PatrolVehicle, VehicleScale);
		Visualization::FHeatmapRenderer::ApplyLocal(*Body, Mesh, GetMaterial());
	}
}

void APatrolVehicle::DrawTrail()
{
	Visualization::FHeatmapMesh Mesh;
	for (const Patrol::FTrailRun& Run : Simulation->GetTrailRuns())
	{
		if (Run.PointsMeters.Num() < 2)
		{
			continue;
		}
		const Visualization::FHeatmapMesh Piece = Visualization::FRouteRibbonBuilder::BuildDraped(Run.PointsMeters, *DrapeHeights,
			Run.bSeen ? Visualization::Palette::TrailSeen : Visualization::Palette::TrailHidden, TrailWidthMeters, HoverMeters);
		const int32 Offset = Mesh.VerticesMeters.Num();
		Mesh.VerticesMeters.Append(Piece.VerticesMeters);
		Mesh.Normals.Append(Piece.Normals);
		Mesh.Colors.Append(Piece.Colors);
		for (const int32 Index : Piece.Triangles)
		{
			Mesh.Triangles.Add(Offset + Index);
		}
	}
	Visualization::FHeatmapRenderer::Apply(*Trail, Mesh, GetMaterial());
}

void APatrolVehicle::DrawSightLines()
{
	// One beam from every tower that sees the vehicle now: yellow when it is unlikely to be spotted, red when it is likely.
	Visualization::FHeatmapMesh Mesh;
	if (!Simulation->IsFinished())
	{
		const Patrol::FPointExposure& Exposure = Simulation->GetExposure();
		const Visibility::FSightHeights& Heights = Simulation->GetEvaluator().GetHeights();
		const FVector Target = Simulation->GetPositionMeters() + FVector(0.0, 0.0, Heights.TargetMeters);
		for (int32 Tower = 0; Tower < Exposure.Observers.Num(); ++Tower)
		{
			const Patrol::FObserverSighting& Sighting = Exposure.Observers[Tower];
			if (Sighting.bInSight)
			{
				const FVector Eye = Simulation->GetObserverGroundMeters()[Tower] + FVector(0.0, 0.0, Heights.ObserverEyeMeters);
				const FColor Color = FLinearColor::LerpUsingHSV(FLinearColor(1.0f, 0.85f, 0.1f), FLinearColor(1.0f, 0.1f, 0.1f),
					static_cast<float>(Sighting.DetectionProbability)).ToFColor(true);
				Visualization::FPatrolMeshBuilder::AppendBeam(Mesh, Eye, Target, Color, SightLineHalfWidthMeters);
			}
		}
	}
	if (Mesh.VerticesMeters.Num() > 0)
	{
		Visualization::FHeatmapRenderer::Apply(*SightLines, Mesh, GetMaterial());
	}
	else
	{
		SightLines->ClearAllMeshSections();
	}
}

void APatrolVehicle::DrawBeacon()
{
	const TOptional<Patrol::FDetectionEvent>& Detection = Simulation->GetDetection();
	if (!Detection)
	{
		return;
	}
	Visualization::FHeatmapMesh Mesh;
	Visualization::FPatrolMeshBuilder::AppendBeacon(Mesh, Detection->PositionMeters, Visualization::Palette::TrailSeen,
		BeaconHeightMeters, 1.5);
	Visualization::FHeatmapRenderer::Apply(*Beacon, Mesh, GetMaterial());
	bBeaconDrawn = true;
	UE_LOG(LogGeoSight, Log, TEXT("%s: detected after %.1f s, %.0f m along the route (%.0f m driven in sight)"),
		*GetName(), Detection->ElapsedSeconds, Detection->DistanceMeters, Simulation->GetExposedMeters());
}

UMaterialInterface* APatrolVehicle::GetMaterial() const
{
	// A vehicle spawned at run time has no material of its own: use the one the routes are drawn with.
	return Material ? Material.Get() : (Comparer ? Comparer->GetRouteMaterial() : nullptr);
}
