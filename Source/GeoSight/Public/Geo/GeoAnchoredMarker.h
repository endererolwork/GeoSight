// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GeoAnchoredMarker.generated.h"

class UStaticMeshComponent;
class UCesiumGlobeAnchorComponent;

/**
 * A visible marker pinned to a geodetic position (WGS84 latitude, longitude,
 * ellipsoidal height) through a Cesium globe anchor.
 *
 * Single responsibility: translate the three editable geodetic properties into
 * an anchored world transform. It knows nothing about visibility, sampling or
 * scoring; later milestones consume its position through the globe anchor.
 *
 * Defaults point at the Elmadag massif south-east of Ankara (M1 scenario).
 */
UCLASS(Blueprintable, ClassGroup = (GeoSight), meta = (DisplayName = "Geo Anchored Marker"))
class GEOSIGHT_API AGeoAnchoredMarker : public AActor
{
	GENERATED_BODY()

public:
	AGeoAnchoredMarker();

	/** Moves the marker to a new geodetic position and re-anchors it. */
	UFUNCTION(BlueprintCallable, Category = "GeoSight|Location")
	void SetGeodeticPosition(double InLatitude, double InLongitude, double InHeightMeters);

	UFUNCTION(BlueprintPure, Category = "GeoSight|Location")
	double GetLatitude() const { return Latitude; }

	UFUNCTION(BlueprintPure, Category = "GeoSight|Location")
	double GetLongitude() const { return Longitude; }

	UFUNCTION(BlueprintPure, Category = "GeoSight|Location")
	double GetHeightMeters() const { return HeightMeters; }

	UCesiumGlobeAnchorComponent* GetGlobeAnchor() const { return GlobeAnchor; }

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	/** Pushes Latitude/Longitude/HeightMeters into the globe anchor. */
	void ApplyGeodeticPosition();

	/** Scales the unit cube so its edge equals MarkerSizeMeters. */
	void ApplyMarkerSize();

	/** WGS84 latitude in degrees (north positive). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (ClampMin = "-90.0", ClampMax = "90.0", Units = "Degrees"))
	double Latitude = 39.8167;

	/** WGS84 longitude in degrees (east positive). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (ClampMin = "-180.0", ClampMax = "180.0", Units = "Degrees"))
	double Longitude = 33.0061;

	/** Height above the WGS84 ellipsoid in metres (not above sea level). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (Units = "Meters"))
	double HeightMeters = 1900.0;

	/** Edge length of the marker cube in metres. */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Appearance", meta = (ClampMin = "1.0", Units = "Meters"))
	float MarkerSizeMeters = 50.0f;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UStaticMeshComponent> MarkerMesh;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UCesiumGlobeAnchorComponent> GlobeAnchor;
};
