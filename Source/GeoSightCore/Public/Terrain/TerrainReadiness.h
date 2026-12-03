// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Grid { class FAreaGrid; }

namespace GeoSight::Terrain
{
	class IHeightField;

	/**
	 * Cheap check that streamed terrain has loaded under an area before an
	 * expensive estimate runs: probes an evenly spaced lattice over the area
	 * with IHeightField::TryHeightAt. Streamed terrain first appears coarse
	 * and is then refined, so "known" is not enough: the caller keeps the
	 * last probe and waits until two in a row agree (IsSettled).
	 */
	class GEOSIGHTCORE_API FTerrainReadiness
	{
	public:
		/** Heights at ProbesPerAxis^2 points (>= 2 per axis), or unset if any of them is unknown. */
		static TOptional<TArray<double>> Probe(const IHeightField& HeightField, const Grid::FAreaGrid& Area, int32 ProbesPerAxis = 5);

		/** True when both probes exist and no height moved by more than ToleranceMeters. */
		static bool IsSettled(const TOptional<TArray<double>>& Previous, const TOptional<TArray<double>>& Current, double ToleranceMeters = 0.5);
	};
}
