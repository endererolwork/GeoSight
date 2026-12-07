// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

namespace GeoSight::Grid
{
	class FAreaGrid;
}

namespace GeoSight::Export
{
	/** Properties of one feature: numbers and text, written in insertion order. */
	class GEOSIGHTCORE_API FGeoJsonProperties
	{
	public:
		FGeoJsonProperties& Add(const FString& Key, double Value);
		FGeoJsonProperties& Add(const FString& Key, int32 Value);
		FGeoJsonProperties& Add(const FString& Key, const FString& Value);
		FGeoJsonProperties& Add(const FString& Key, const TCHAR* Value) { return Add(Key, FString(Value)); }

		/** The JSON object, e.g. {"name":"Observer 1","coverage_percent":41.2}. */
		FString ToJson() const;

	private:
		TArray<TPair<FString, FString>> Entries;  // key, already-encoded value
	};

	/**
	 * Builds a GeoJSON FeatureCollection (RFC 7946) as text.
	 *
	 * Coordinates are WGS84 in the order GeoJSON requires: longitude first,
	 * then latitude, in degrees. Inputs use the project-wide convention
	 * FVector2D(X = longitude, Y = latitude). Plain C++ with no world or
	 * Cesium, so it is tested on its own; the actors convert world positions
	 * to longitude/latitude and pass them in.
	 */
	class GEOSIGHTCORE_API FGeoJsonFeatureCollection
	{
	public:
		/** World metres (X, Y) -> longitude/latitude in degrees. */
		using FToLongitudeLatitude = TFunctionRef<FVector2D(const FVector2D& WorldMeters)>;

		void AddPoint(const FVector2D& LongitudeLatitude, const FGeoJsonProperties& Properties);

		/** Needs at least two points; shorter lines are skipped. */
		void AddLineString(TConstArrayView<FVector2D> LongitudeLatitude, const FGeoJsonProperties& Properties);

		/** One outer ring. It is closed and turned counter-clockwise here, as RFC 7946 asks. Needs 3+ points. */
		void AddPolygon(TConstArrayView<FVector2D> RingLongitudeLatitude, const FGeoJsonProperties& Properties);

		/** One square Polygon per cell of Grid; PropertiesOf(Cell) gives its properties. */
		void AddGridCells(const Grid::FAreaGrid& Grid, FToLongitudeLatitude ToLongitudeLatitude,
			TFunctionRef<FGeoJsonProperties(int32 Cell)> PropertiesOf);

		int32 Num() const { return Features.Num(); }

		/** The whole collection, one feature per line. */
		FString ToString() const;

	private:
		void AddFeature(const FString& GeometryJson, const FGeoJsonProperties& Properties);

		TArray<FString> Features;
	};
}
