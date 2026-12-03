// Copyright (c) 2026 Ender Erol. MIT License.

#include "Grid/AreaGrid.h"
#include "Misc/AutomationTest.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Terrain/MemoizedHeightField.h"
#include "Terrain/TerrainReadiness.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visualization/AreaOutline.h"
#include "Visualization/ColorMap.h"
#include "Visualization/HeatmapMeshBuilder.h"
#include "Visualization/RouteRibbonBuilder.h"
#include "Visualization/TowerMeshBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;

namespace
{
	/** Flat ground at 7 m with an unloaded "tile": x > 0 is unknown, HeightAt falls back to 500 m. */
	class FHalfLoadedTerrain final : public Terrain::IHeightField
	{
	public:
		virtual double HeightAt(double X, double Y) const override { return TryHeightAt(X, Y).Get(500.0); }
		virtual TOptional<double> TryHeightAt(double X, double) const override
		{
			return X > 0.0 ? TOptional<double>() : TOptional<double>(7.0);
		}
	};
}

BEGIN_DEFINE_SPEC(FHeatmapVisualizationSpec, "GeoSight.Core.Visualization.Heatmap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FHeatmapVisualizationSpec)

void FHeatmapVisualizationSpec::Define()
{
	Describe("FViridisColorMap", [this]()
	{
		It("maps 0 to dark purple and 1 to yellow, clamping outside [0, 1]", [this]()
		{
			const Visualization::FViridisColorMap Map;
			TestEqual("0", Map.Map(0.0), FColor(68, 1, 84));
			TestEqual("1", Map.Map(1.0), FColor(253, 231, 37));
			TestEqual("Below 0", Map.Map(-3.0), Map.Map(0.0));
			TestEqual("Above 1", Map.Map(7.0), Map.Map(1.0));
		});

		It("gets brighter as the value grows", [this]()
		{
			const Visualization::FViridisColorMap Map;
			const auto Luma = [](const FColor& C) { return 0.2126 * C.R + 0.7152 * C.G + 0.0722 * C.B; };
			TestTrue("Monotonic luminance", Luma(Map.Map(0.25)) < Luma(Map.Map(0.5)) && Luma(Map.Map(0.5)) < Luma(Map.Map(0.75)));
		});
	});

	Describe("FHeatmapMeshBuilder", [this]()
	{
		It("builds one coloured, upward-facing quad per cell, draped above the terrain", [this]()
		{
			const Terrain::FGaussianHillHeightField Plateau(7.0);
			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 10.0, 3, 2);
			TArray<Visibility::FCellVisibility> Cells;
			Cells.Init(Visibility::FCellVisibility{1.0, 0.0}, AreaGrid.Num());

			const Visualization::FViridisColorMap Map;
			const Visualization::FHeatmapMesh Mesh = Visualization::FHeatmapMeshBuilder::Build(AreaGrid, Plateau, Cells, Map, 3.0);

			TestEqual("Vertices", Mesh.VerticesMeters.Num(), 4 * AreaGrid.Num());
			TestEqual("Normals", Mesh.Normals.Num(), 4 * AreaGrid.Num());
			TestEqual("Colors", Mesh.Colors.Num(), 4 * AreaGrid.Num());
			TestEqual("Triangle indices", Mesh.Triangles.Num(), 6 * AreaGrid.Num());

			for (int32 Index = 0; Index < Mesh.VerticesMeters.Num(); ++Index)
			{
				TestEqual("Height = terrain + hover", Mesh.VerticesMeters[Index].Z, 10.0);
				TestEqual("Normal points up", Mesh.Normals[Index], FVector::UpVector);
				TestEqual("Colour from the map", Mesh.Colors[Index], Map.Map(1.0));
			}
		});

		It("leaves out cells whose terrain is unknown instead of drawing them at a fallback height", [this]()
		{
			// 3 x 2 cells of 10 m centred on the origin: corner columns at x = -15, -5, 5, 15.
			// Only the left column of cells (x in [-15, -5]) has all four corners known.
			const FHalfLoadedTerrain HalfLoaded;
			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 10.0, 3, 2);
			TArray<Visibility::FCellVisibility> Cells;
			Cells.Init(Visibility::FCellVisibility{0.5, 0.0}, AreaGrid.Num());

			const Visualization::FHeatmapMesh Mesh =
				Visualization::FHeatmapMeshBuilder::Build(AreaGrid, HalfLoaded, Cells, Visualization::FViridisColorMap(), 3.0);

			TestEqual("Two cells drawn (4 vertices each)", Mesh.VerticesMeters.Num(), 8);
			TestEqual("Triangle indices", Mesh.Triangles.Num(), 12);
			for (const FVector& Vertex : Mesh.VerticesMeters)
			{
				TestEqual("No vertex at the fallback height", Vertex.Z, 10.0);
			}
		});
	});

	Describe("Draping", [this]()
	{
		It("splits cells into pieces that follow the terrain, in the colour of the cell", [this]()
		{
			const Terrain::FGaussianHillHeightField Plateau(7.0);
			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 40.0, 2, 1);
			const TArray<Visibility::FCellVisibility> Cells{{0.0, 0.0}, {1.0, 0.0}};
			const Visualization::FViridisColorMap Map;
			const Visualization::FHeatmapMesh Mesh = Visualization::FHeatmapMeshBuilder::Build(AreaGrid, Plateau, Cells, Map, 3.0, 4);

			TestEqual("16 pieces per cell", Mesh.VerticesMeters.Num(), 2 * 16 * 4);
			TestEqual("First cell", Mesh.Colors[0], Map.Map(0.0));
			TestEqual("First cell, last piece", Mesh.Colors[16 * 4 - 1], Map.Map(0.0));
			TestEqual("Second cell", Mesh.Colors[16 * 4], Map.Map(1.0));
			TestEqual("First corner", Mesh.VerticesMeters[0], FVector(-40.0, -20.0, 10.0));
			TestEqual("Opposite corner of the first piece", Mesh.VerticesMeters[2], FVector(-30.0, -10.0, 10.0));
		});

		It("lays both edges of a route on the slope and splits long segments", [this]()
		{
			/** A 45 degree slope across the route. */
			class FSlope final : public Terrain::IHeightField
			{
			public:
				virtual double HeightAt(double, double Y) const override { return Y; }
			};
			const TArray<FVector> Points{FVector(0.0, 0.0, 0.0), FVector(25.0, 0.0, 0.0)};
			const Visualization::FHeatmapMesh Mesh = Visualization::FRouteRibbonBuilder::BuildDraped(Points, FSlope(), FColor::Red, 8.0, 2.0, 10.0);

			TestEqual("Three pieces of at most 10 m", Mesh.VerticesMeters.Num(), 3 * 4);
			for (const FVector& Vertex : Mesh.VerticesMeters)
			{
				TestNearlyEqual("On the slope", Vertex.Z, Vertex.Y + 2.0, 1e-9);
				TestNearlyEqual("Half the width from the centre line", FMath::Abs(Vertex.Y), 4.0, 1e-9);
			}
		});

		It("asks the terrain once per known point and again for unknown ones", [this]()
		{
			class FCountingTerrain final : public Terrain::IHeightField
			{
			public:
				virtual double HeightAt(double, double) const override { return 0.0; }
				virtual TOptional<double> TryHeightAt(double X, double) const override
				{
					++Calls;
					return X < 0.0 ? TOptional<double>() : TOptional<double>(X);
				}
				mutable int32 Calls = 0;
			};
			const FCountingTerrain Counting;
			const Terrain::FMemoizedHeightField Memoized(Counting);
			TestEqual("Value", Memoized.HeightAt(3.0, 1.0), 3.0);
			TestEqual("Same value", Memoized.HeightAt(3.0, 1.0), 3.0);
			TestEqual("Asked once", Counting.Calls, 1);
			Memoized.TryHeightAt(-1.0, 0.0);
			TestFalse("Still unknown", Memoized.TryHeightAt(-1.0, 0.0).IsSet());
			TestEqual("Unknown asked again", Counting.Calls, 3);
		});
	});

	Describe("FFadedColorMap", [this]()
	{
		It("keeps the colours and fades them towards the neutral value", [this]()
		{
			const Visualization::FDivergingColorMap Diverging;
			const Visualization::FFadedColorMap Faded(Diverging, 0.5, 0.0, 1.0);
			TestEqual("Neutral is transparent", int32(Faded.Map(0.5).A), 0);
			TestEqual("Both ends are opaque (low)", int32(Faded.Map(0.0).A), 255);
			TestEqual("Both ends are opaque (high)", int32(Faded.Map(1.0).A), 255);
			TestEqual("Same colour", Faded.Map(1.0), Diverging.Map(1.0));
		});
	});

	Describe("FAreaOutline", [this]()
	{
		It("walks the border once, closed, and skips unknown terrain", [this]()
		{
			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 10.0, 3, 2);
			const Terrain::FGaussianHillHeightField Plateau(7.0);
			const TArray<FVector> Closed = Visualization::FAreaOutline::Build(AreaGrid, Plateau);
			TestEqual("One point per border corner plus the closing one", Closed.Num(), 11);
			TestEqual("Closed", Closed.Last(), Closed[0]);
			TestEqual("On the ground", Closed[0], FVector(-15.0, -10.0, 7.0));
			for (int32 Index = 1; Index < Closed.Num(); ++Index)
			{
				TestNearlyEqual("Steps of one cell", FVector::Distance(Closed[Index - 1], Closed[Index]), 10.0, 1e-9);
			}

			// Corner columns x = 5 and 15 are unknown: two corners below, three on the left and above, and the closing one.
			TestEqual("Unknown points left out", Visualization::FAreaOutline::Build(AreaGrid, FHalfLoadedTerrain()).Num(), 6);
		});
	});

	Describe("FTowerMeshBuilder", [this]()
	{
		It("stands on the ground, is scaled around its foot and faces outwards", [this]()
		{
			const FVector Ground(100.0, -50.0, 20.0);
			Visualization::FHeatmapMesh Tower;
			Visualization::FTowerMeshBuilder::Append(Tower, Ground, FColor::Cyan, 2.0);

			double Top = -MAX_dbl;
			double Bottom = MAX_dbl;
			for (const FVector& Vertex : Tower.VerticesMeters)
			{
				Top = FMath::Max(Top, Vertex.Z);
				Bottom = FMath::Min(Bottom, Vertex.Z);
				TestTrue("Centred on the site", FVector::Dist2D(Vertex, Ground) < 2.0 * 4.5);
			}
			TestNearlyEqual("Top", Top, Ground.Z + 2.0 * Visualization::FTowerMeshBuilder::HeightMeters, 1e-9);
			TestTrue("The legs reach into the ground, for slopes", Bottom < Ground.Z);
			TestEqual("One normal per vertex", Tower.Normals.Num(), Tower.VerticesMeters.Num());
			TestEqual("One colour per vertex", Tower.Colors.Num(), Tower.VerticesMeters.Num());
			TestTrue("Accent colour used", Tower.Colors.Contains(FColor::Cyan));

			// Every solid is 6 quads (24 vertices): each normal points away from the solid's centre.
			constexpr int32 VerticesPerSolid = 24;
			TestEqual("Whole solids", Tower.VerticesMeters.Num() % VerticesPerSolid, 0);
			bool bAllOutwards = true;
			for (int32 First = 0; First < Tower.VerticesMeters.Num(); First += VerticesPerSolid)
			{
				FVector Center = FVector::ZeroVector;
				for (int32 Offset = 0; Offset < VerticesPerSolid; ++Offset)
				{
					Center += Tower.VerticesMeters[First + Offset] / VerticesPerSolid;
				}
				for (int32 Offset = 0; Offset < VerticesPerSolid; ++Offset)
				{
					bAllOutwards &= FVector::DotProduct(Tower.Normals[First + Offset], Tower.VerticesMeters[First + Offset] - Center) > 0.0;
				}
			}
			TestTrue("Normals face outwards", bAllOutwards);
		});
	});

	Describe("FTerrainReadiness", [this]()
	{
		It("waits until the whole area is known and two probes agree", [this]()
		{
			const Grid::FAreaGrid AreaGrid = Grid::FAreaGrid::Centered(FVector2D::ZeroVector, 10.0, 4, 4);
			const auto Probe = [&AreaGrid](const Terrain::IHeightField& HeightField)
			{
				return Terrain::FTerrainReadiness::Probe(HeightField, AreaGrid);
			};
			const TOptional<TArray<double>> Missing = Probe(FHalfLoadedTerrain());
			const TOptional<TArray<double>> Coarse = Probe(Terrain::FGaussianHillHeightField(7.0));
			const TOptional<TArray<double>> Fine = Probe(Terrain::FGaussianHillHeightField(9.0));

			TestFalse("A missing tile means unknown", Missing.IsSet());
			TestTrue("Loaded terrain is known", Coarse.IsSet() && Coarse->Num() == 25);
			TestFalse("First probe is never settled", Terrain::FTerrainReadiness::IsSettled({}, Coarse));
			TestFalse("Still refining", Terrain::FTerrainReadiness::IsSettled(Coarse, Fine));
			TestTrue("Settled", Terrain::FTerrainReadiness::IsSettled(Fine, Fine));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
