// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Terrain/IHeightField.h"

namespace GeoSight::Terrain
{
	/**
	 * Decorator that remembers every known height, for meshes that are redrawn
	 * over the same points many times while the terrain stays the same. Unknown
	 * points are asked again. Not thread-safe; drop it when the terrain changes.
	 */
	class GEOSIGHTCORE_API FMemoizedHeightField final : public IHeightField
	{
	public:
		/** Inner must outlive this object. */
		explicit FMemoizedHeightField(const IHeightField& InInner) : Inner(InInner) {}

		virtual double HeightAt(double XMeters, double YMeters) const override;
		virtual TOptional<double> TryHeightAt(double XMeters, double YMeters) const override;

	private:
		const IHeightField& Inner;
		mutable TMap<FVector2D, double> Known;
	};
}
