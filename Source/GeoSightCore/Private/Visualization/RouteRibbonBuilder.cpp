// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/RouteRibbonBuilder.h"

#include "Terrain/IHeightField.h"
#include "Visualization/ColorMap.h"

namespace GeoSight::Visualization
{
	FHeatmapMesh FRouteRibbonBuilder::Build(TConstArrayView<FVector> PointsMeters, TConstArrayView<double> Values,
		const IColorMap& ColorMap, double WidthMeters, double HoverMeters)
	{
		check(PointsMeters.Num() == Values.Num());

		FHeatmapMesh Mesh;
		if (PointsMeters.Num() < 2)
		{
			return Mesh;
		}

		// Mitred joints: neighbouring segments share the side vector of their common point.
		TArray<FVector> Sides;
		Sides.Reserve(PointsMeters.Num());
		for (int32 Index = 0; Index < PointsMeters.Num(); ++Index)
		{
			const FVector2D In = Index > 0 ? FVector2D(PointsMeters[Index] - PointsMeters[Index - 1]).GetSafeNormal() : FVector2D::ZeroVector;
			const FVector2D Out = Index + 1 < PointsMeters.Num() ? FVector2D(PointsMeters[Index + 1] - PointsMeters[Index]).GetSafeNormal() : FVector2D::ZeroVector;
			const FVector2D Tangent = (In + Out).GetSafeNormal();
			// 1 / cos(half the turn) keeps the width constant; capped for hairpins.
			const double CosHalfTurn = FVector2D::DotProduct(Tangent, In.IsZero() ? Out : In);
			const double Stretch = 1.0 / FMath::Max(0.5, CosHalfTurn);
			Sides.Add(FVector(-Tangent.Y, Tangent.X, 0.0) * (WidthMeters * 0.5 * Stretch));
		}

		const FVector Lift(0.0, 0.0, HoverMeters);
		for (int32 Index = 1; Index < PointsMeters.Num(); ++Index)
		{
			const FVector& A = PointsMeters[Index - 1];
			const FVector& B = PointsMeters[Index];
			const FVector2D Direction = FVector2D(B - A).GetSafeNormal();
			if (Direction.IsZero())
			{
				continue;
			}
			const FVector& SideA = Sides[Index - 1];
			const FVector& SideB = Sides[Index];

			const int32 First = Mesh.VerticesMeters.Num();
			Mesh.VerticesMeters.Append({A - SideA + Lift, A + SideA + Lift, B + SideB + Lift, B - SideB + Lift});
			const FColor ColorA = ColorMap.Map(Values[Index - 1]);
			const FColor ColorB = ColorMap.Map(Values[Index]);
			Mesh.Colors.Append({ColorA, ColorA, ColorB, ColorB});
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				Mesh.Normals.Add(FVector::UpVector);
			}
			// Same winding as the heatmap quads, so both face up with the same material.
			Mesh.Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
		}
		return Mesh;
	}

	FHeatmapMesh FRouteRibbonBuilder::BuildDraped(TConstArrayView<FVector> PointsMeters, const Terrain::IHeightField& HeightField,
		const FColor& Color, double WidthMeters, double HoverMeters, double MaxStepMeters)
	{
		check(MaxStepMeters > 0.0);

		TArray<FVector> Split;
		for (int32 Index = 0; Index < PointsMeters.Num(); ++Index)
		{
			if (Index > 0)
			{
				const FVector& From = PointsMeters[Index - 1];
				const FVector& To = PointsMeters[Index];
				const int32 Pieces = FMath::Max(1, FMath::CeilToInt32(FVector::Dist2D(From, To) / MaxStepMeters));
				for (int32 Piece = 1; Piece < Pieces; ++Piece)
				{
					Split.Add(FMath::Lerp(From, To, static_cast<double>(Piece) / Pieces));
				}
			}
			Split.Add(PointsMeters[Index]);
		}

		TArray<double> Values;
		Values.Init(0.0, Split.Num());
		FHeatmapMesh Mesh = Build(Split, Values, FConstantColorMap(Color), WidthMeters, HoverMeters);
		for (FVector& Vertex : Mesh.VerticesMeters)
		{
			if (const TOptional<double> Height = HeightField.TryHeightAt(Vertex.X, Vertex.Y))
			{
				Vertex.Z = *Height + HoverMeters;
			}
		}
		return Mesh;
	}
}
