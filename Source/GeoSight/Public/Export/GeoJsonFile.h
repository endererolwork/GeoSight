// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Export
{
	class FGeoJsonFeatureCollection;

	/** Saves GeoJSON next to the project, where QGIS or geojson.io can open it. */
	class GEOSIGHT_API FGeoJsonFile
	{
	public:
		/** <Project>/Saved/Exports/<BaseName>.geojson */
		static FString PathFor(const FString& BaseName);

		/** Writes the collection (UTF-8, no BOM) and logs the path. Returns the full path, or empty on failure. */
		static FString Save(const FGeoJsonFeatureCollection& Collection, const FString& BaseName);
	};
}
