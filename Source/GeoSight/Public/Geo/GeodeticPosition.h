// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Geo
{
	/**
	 * Immutable WGS84 position: latitude/longitude in degrees, height in metres
	 * above the ellipsoid. Plain C++ value type (no UObject), so it can be used
	 * and unit-tested anywhere without a world or the Cesium plugin.
	 */
	class GEOSIGHT_API FGeodeticPosition
	{
	public:
		static constexpr double MinLatitude = -90.0;
		static constexpr double MaxLatitude = 90.0;
		static constexpr double MinLongitude = -180.0;
		static constexpr double MaxLongitude = 180.0;

		/** Builds a position, clamping latitude/longitude into their valid ranges. */
		static FGeodeticPosition MakeClamped(double InLatitude, double InLongitude, double InHeightMeters)
		{
			return FGeodeticPosition(
				FMath::Clamp(InLatitude, MinLatitude, MaxLatitude),
				FMath::Clamp(InLongitude, MinLongitude, MaxLongitude),
				InHeightMeters);
		}

		double GetLatitude() const { return Latitude; }
		double GetLongitude() const { return Longitude; }
		double GetHeightMeters() const { return HeightMeters; }

		/** Cesium's axis order: X = longitude, Y = latitude, Z = height (m). */
		FVector ToLongitudeLatitudeHeight() const { return FVector(Longitude, Latitude, HeightMeters); }

		FString ToString() const
		{
			return FString::Printf(TEXT("lat %.5f, lon %.5f, h %.1f m"), Latitude, Longitude, HeightMeters);
		}

	private:
		FGeodeticPosition(double InLatitude, double InLongitude, double InHeightMeters)
			: Latitude(InLatitude), Longitude(InLongitude), HeightMeters(InHeightMeters)
		{
		}

		double Latitude;
		double Longitude;
		double HeightMeters;
	};

	/** Default M1 scenario anchor: Elma Dagi, south-east of Ankara (GeoNames 315713). */
	inline FGeodeticPosition ElmadagDefault()
	{
		return FGeodeticPosition::MakeClamped(39.8167, 33.0061, 1900.0);
	}
}
