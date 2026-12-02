// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Geo/GeodeticPosition.h"
#include "GeoAnchoredMarker.generated.h"

class UStaticMeshComponent;
class UCesiumGlobeAnchorComponent;

/**
 * A visible marker pinned to a WGS84 position through a Cesium globe anchor.
 *
 * Single responsibility: turn the editable geodetic properties into an anchored
 * world transform. It knows nothing about visibility, sampling or scoring.
 * Logic lives in C++; the Details panel is only used to edit the data.
 *
 * Defaults point at the Elmadag massif south-east of Ankara (M1 scenario).
 */
UCLASS(NotBlueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Geo Anchored Marker"))
class GEOSIGHT_API AGeoAnchoredMarker : public AActor
{
	GENERATED_BODY()

public:
	AGeoAnchoredMarker();

	/** Moves the marker to a new position and re-anchors it. */
	void SetGeodeticPosition(const GeoSight::Geo::FGeodeticPosition& InPosition);

	GeoSight::Geo::FGeodeticPosition GetGeodeticPosition() const;

	UCesiumGlobeAnchorComponent* GetGlobeAnchor() const { return GlobeAnchor; }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	/** Pushes the current geodetic position into the globe anchor. */
	void ApplyGeodeticPosition();

	/** Scales the unit cube so its edge equals MarkerSizeMeters. */
	void ApplyMarkerSize();

	/** WGS84 latitude in degrees (north positive). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (ClampMin = "-90.0", ClampMax = "90.0", Units = "Degrees"))
	double Latitude;

	/** WGS84 longitude in degrees (east positive). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (ClampMin = "-180.0", ClampMax = "180.0", Units = "Degrees"))
	double Longitude;

	/** Height above the WGS84 ellipsoid in metres (not above sea level). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (Units = "Meters"))
	double HeightMeters;

	/** Edge length of the marker cube in metres. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Appearance", meta = (ClampMin = "1.0", Units = "Meters"))
	float MarkerSizeMeters = 50.0f;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UStaticMeshComponent> MarkerMesh;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UCesiumGlobeAnchorComponent> GlobeAnchor;
};
