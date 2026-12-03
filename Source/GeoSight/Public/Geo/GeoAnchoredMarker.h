// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Geo/GeodeticPosition.h"
#include "GeoAnchoredMarker.generated.h"

class UObservationTowerComponent;
class UTerrainSnapComponent;
class UCesiumGlobeAnchorComponent;

/**
 * The existing observation post: a cyan tower pinned to a WGS84 longitude and
 * latitude through a Cesium globe anchor, standing on the terrain there.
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

	/** WGS84 latitude in degrees (north positive). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (ClampMin = "-90.0", ClampMax = "90.0", Units = "Degrees"))
	double Latitude;

	/** WGS84 longitude in degrees (east positive). */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (ClampMin = "-180.0", ClampMax = "180.0", Units = "Degrees"))
	double Longitude;

	/**
	 * Height above the WGS84 ellipsoid (not above sea level), used only until the
	 * terrain has loaded: then Terrain Snap puts the tower on the ground.
	 */
	UPROPERTY(EditAnywhere, Category = "GeoSight|Location", meta = (Units = "Meters"))
	double HeightMeters;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UObservationTowerComponent> Tower;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UTerrainSnapComponent> TerrainSnap;

	UPROPERTY(VisibleAnywhere, Category = "GeoSight|Components")
	TObjectPtr<UCesiumGlobeAnchorComponent> GlobeAnchor;
};
