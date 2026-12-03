// Copyright (c) 2026 Ender Erol. MIT License.

#include "Terrain/AreaStreamingComponent.h"

#include "CesiumCamera.h"
#include "CesiumCameraManager.h"

namespace
{
	constexpr double CentimetersPerMeter = 100.0;
	constexpr double FieldOfViewDegrees = 60.0;
	constexpr double Margin = 1.1;
}

void UAreaStreamingComponent::Cover(const FVector& Center, double HalfExtentMeters)
{
	ACesiumCameraManager* Cameras = ACesiumCameraManager::GetDefaultCameraManager(this);
	if (!Cameras)
	{
		return;
	}

	const double Altitude = HalfExtentMeters * Margin / FMath::Tan(FMath::DegreesToRadians(FieldOfViewDegrees * 0.5));
	const FCesiumCamera Camera(
		FVector2D(Resolution, Resolution),
		Center + FVector(0.0, 0.0, Altitude * CentimetersPerMeter),
		FRotator(-90.0, 0.0, 0.0),
		FieldOfViewDegrees);
	if (CameraId == INDEX_NONE || !Cameras->UpdateCamera(CameraId, Camera))
	{
		CameraId = Cameras->AddCamera(Camera);
	}
}

void UAreaStreamingComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (CameraId != INDEX_NONE)
	{
		if (ACesiumCameraManager* Cameras = Reason == EEndPlayReason::Destroyed ? ACesiumCameraManager::GetDefaultCameraManager(this) : nullptr)
		{
			Cameras->RemoveCamera(CameraId);  // otherwise the world and its camera manager go away as well
		}
		CameraId = INDEX_NONE;
	}
	Super::EndPlay(Reason);
}
