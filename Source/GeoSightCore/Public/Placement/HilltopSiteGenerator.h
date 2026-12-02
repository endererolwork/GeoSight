// Copyright (c) 2026 Ender Erol. MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Placement/ICandidateSiteGenerator.h"

namespace GeoSight::Placement
{
	/**
	 * Candidate sites on high ground: observers see furthest from peaks and
	 * ridges. The terrain is sampled at every cell centre; local maxima
	 * (no higher 8-neighbour) come first, then the remaining cells, each group
	 * from highest to lowest. Sites closer than MinSeparationMeters to an
	 * already accepted site are skipped, so candidates spread over the area.
	 * Deterministic: ties are broken by cell index.
	 */
	class GEOSIGHTCORE_API FHilltopSiteGenerator final : public ICandidateSiteGenerator
	{
	public:
		struct FSettings
		{
			int32 MaxSites = 30;
			double MinSeparationMeters = 200.0;
		};

		explicit FHilltopSiteGenerator(const FSettings& InSettings) : Settings(InSettings) {}

		virtual TArray<FVector2D> Generate(const Grid::FAreaGrid& Area, const Terrain::IHeightField& Terrain) const override;

	private:
		FSettings Settings;
	};
}
