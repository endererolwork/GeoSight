// Copyright (c) 2026 Ender Erol. MIT License.

#include "Placement/HilltopSiteGenerator.h"

#include "Grid/AreaGrid.h"
#include "Terrain/IHeightField.h"

namespace GeoSight::Placement
{
	namespace
	{
		struct FRankedCell
		{
			int32 Index;
			double Height;
			bool bLocalMaximum;
		};

		bool IsLocalMaximum(const Grid::FAreaGrid& Area, const TArray<double>& Heights, int32 Index)
		{
			const FIntPoint Cell = Area.ToCoordinates(Index);
			for (int32 DY = -1; DY <= 1; ++DY)
			{
				for (int32 DX = -1; DX <= 1; ++DX)
				{
					const FIntPoint Neighbour(Cell.X + DX, Cell.Y + DY);
					if ((DX == 0 && DY == 0) || Neighbour.X < 0 || Neighbour.Y < 0
						|| Neighbour.X >= Area.GetCellsX() || Neighbour.Y >= Area.GetCellsY())
					{
						continue;
					}
					if (Heights[Area.ToIndex(Neighbour)] > Heights[Index])
					{
						return false;
					}
				}
			}
			return true;
		}
	}

	TArray<FVector2D> FHilltopSiteGenerator::Generate(const Grid::FAreaGrid& Area, const Terrain::IHeightField& Terrain) const
	{
		TArray<double> Heights;
		Heights.SetNumUninitialized(Area.Num());
		for (int32 Index = 0; Index < Area.Num(); ++Index)
		{
			const FVector2D Center = Area.GetCellCenterMeters(Index);
			Heights[Index] = Terrain.HeightAt(Center.X, Center.Y);
		}

		TArray<FRankedCell> Ranked;
		Ranked.Reserve(Area.Num());
		for (int32 Index = 0; Index < Area.Num(); ++Index)
		{
			Ranked.Add(FRankedCell{Index, Heights[Index], IsLocalMaximum(Area, Heights, Index)});
		}
		Ranked.Sort([](const FRankedCell& A, const FRankedCell& B)
		{
			if (A.bLocalMaximum != B.bLocalMaximum)
			{
				return A.bLocalMaximum;
			}
			return A.Height != B.Height ? A.Height > B.Height : A.Index < B.Index;
		});

		const double MinSeparationSquared = FMath::Square(Settings.MinSeparationMeters);
		TArray<FVector2D> Sites;
		for (const FRankedCell& Cell : Ranked)
		{
			if (Sites.Num() >= Settings.MaxSites)
			{
				break;
			}
			const FVector2D Center = Area.GetCellCenterMeters(Cell.Index);
			const bool bTooClose = Sites.ContainsByPredicate([&](const FVector2D& Site)
			{
				return FVector2D::DistSquared(Site, Center) < MinSeparationSquared;
			});
			if (!bTooClose)
			{
				Sites.Add(Center);
			}
		}
		return Sites;
	}
}
