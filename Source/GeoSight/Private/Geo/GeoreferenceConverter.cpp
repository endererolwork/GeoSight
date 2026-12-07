// Copyright (c) 2026 Ender Erol. MIT License.

#include "Geo/GeoreferenceConverter.h"

#include "CesiumGeoreference.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace GeoSight::Geo
{
	namespace
	{
		constexpr double CentimetersPerMeter = 100.0;
	}

	TOptional<FGeoreferenceConverter> FGeoreferenceConverter::ForWorldOf(const UObject& WorldContext)
	{
		const ACesiumGeoreference* Georeference = FindLevelGeoreference(WorldContext.GetWorld());
		if (!Georeference)
		{
			return {};
		}
		return FGeoreferenceConverter(*Georeference);
	}

	ACesiumGeoreference* FGeoreferenceConverter::FindLevelGeoreference(const UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}

		// Same name as ACesiumGeoreference::DEFAULT_GEOREFERENCE_TAG, which is private.
		static const FName CesiumDefaultGeoreferenceTag(TEXT("DEFAULT_GEOREFERENCE"));

		ACesiumGeoreference* First = nullptr;
		for (TActorIterator<ACesiumGeoreference> It(World); It; ++It)
		{
			if (It->ActorHasTag(CesiumDefaultGeoreferenceTag))
			{
				return *It;
			}
			First = First ? First : *It;
		}
		return First;
	}

	FVector2D FGeoreferenceConverter::ToWorldMeters(const FVector2D& LongitudeLatitude) const
	{
		const FVector Unreal = Georeference->TransformLongitudeLatitudeHeightPositionToUnreal(FVector(LongitudeLatitude, 0.0));
		return FVector2D(Unreal) / CentimetersPerMeter;
	}

	FVector2D FGeoreferenceConverter::ToLongitudeLatitude(const FVector& WorldMeters) const
	{
		return FVector2D(Georeference->TransformUnrealPositionToLongitudeLatitudeHeight(WorldMeters * CentimetersPerMeter));
	}
}
