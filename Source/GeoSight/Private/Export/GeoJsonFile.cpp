// Copyright (c) 2026 Ender Erol. MIT License.

#include "Export/GeoJsonFile.h"

#include "Export/GeoJsonWriter.h"
#include "GeoSight.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace GeoSight::Export
{
	FString FGeoJsonFile::PathFor(const FString& BaseName)
	{
		return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Exports") / (BaseName + TEXT(".geojson")));
	}

	FString FGeoJsonFile::Save(const FGeoJsonFeatureCollection& Collection, const FString& BaseName)
	{
		const FString Path = PathFor(BaseName);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);
		if (!FFileHelper::SaveStringToFile(Collection.ToString(), *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			UE_LOG(LogGeoSight, Error, TEXT("Could not write %s"), *Path);
			return FString();
		}
		UE_LOG(LogGeoSight, Log, TEXT("GeoJSON: %d features -> %s"), Collection.Num(), *Path);
		return Path;
	}
}
