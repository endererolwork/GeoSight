// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"

namespace GeoSight::Grid { class FAreaGrid; }
namespace GeoSight::Terrain { class IHeightField; }

namespace GeoSight::Placement
{
	/** Proposes candidate observer sites (XY, metres) inside an area. */
	class ICandidateSiteGenerator
	{
	public:
		virtual ~ICandidateSiteGenerator() = default;

		virtual TArray<FVector2D> Generate(const Grid::FAreaGrid& Area, const Terrain::IHeightField& Terrain) const = 0;
	};
}
