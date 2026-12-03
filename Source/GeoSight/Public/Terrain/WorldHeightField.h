// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Terrain/IHeightField.h"
#include <atomic>

class UWorld;
class AActor;

namespace GeoSight::Terrain
{
	/**
	 * IHeightField backed by vertical line traces in an Unreal world: in a
	 * Cesium level it returns the height of the streamed terrain tiles.
	 *
	 * Metres, Unreal world frame / 100. Where no tile is loaded the trace
	 * misses; the fallback height is returned and the miss is counted, so the
	 * caller can tell the user that the terrain was not ready.
	 */
	class GEOSIGHT_API FWorldHeightField final : public IHeightField
	{
	public:
		struct FSettings
		{
			double TopMeters = 10000.0;      // trace start, world Z
			double BottomMeters = -10000.0;  // trace end, world Z
			double FallbackHeightMeters = 0.0;
			ECollisionChannel Channel = ECC_Visibility;
		};

		FWorldHeightField(const UWorld& InWorld, const FSettings& InSettings, TArray<const AActor*> InIgnoredActors = {});

		virtual double HeightAt(double XMeters, double YMeters) const override;
		virtual TOptional<double> TryHeightAt(double XMeters, double YMeters) const override;

		int32 GetMissCount() const { return MissCount.load(); }

	private:
		const UWorld& World;
		FSettings Settings;
		TArray<const AActor*> IgnoredActors;
		mutable std::atomic<int32> MissCount{0};
	};
}
