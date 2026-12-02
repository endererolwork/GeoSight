// Copyright (c) 2026 Ender Erol. MIT License.

#include "Grid/AreaGrid.h"
#include "Misc/AutomationTest.h"
#include "Terrain/GaussianHillHeightField.h"
#include "Visibility/MonteCarloVisibilityEstimator.h"
#include "Visualization/ColorMap.h"
#include "Visualization/HeatmapMeshBuilder.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace GeoSight;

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
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
