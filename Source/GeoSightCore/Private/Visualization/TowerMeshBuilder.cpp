// Copyright (c) 2026 Ender Erol. MIT License.

#include "Visualization/TowerMeshBuilder.h"

namespace GeoSight::Visualization
{
	namespace
	{
		const FColor Steel(205, 210, 215);
		const FColor Window(18, 24, 34);

		// Real dimensions in metres, before scaling.
		constexpr double FootingDepth = 3.0;   // legs continue below ground, for slopes
		constexpr double LegBaseOffset = 2.4;
		constexpr double LegTopOffset = 1.7;
		constexpr double LegHalfWidth = 0.22;
		constexpr double BraceHalfWidth = 0.10;
		constexpr double PlatformBottom = 8.0;
		constexpr double PlatformTop = 8.4;
		constexpr double PlatformHalf = 2.7;
		constexpr double RailTop = 9.4;
		constexpr double CabinHalf = 1.8;
		constexpr double CabinTop = 11.2;
		constexpr double RoofHalf = 2.4;
		constexpr double RoofTop = 12.3;

		/** Writes frusta into a mesh, scaled around the foot of the tower. */
		class FFrustumWriter
		{
		public:
			FFrustumWriter(FHeatmapMesh& InMesh, const FVector& InOrigin, double InScale)
				: Mesh(InMesh), Origin(InOrigin), Scale(InScale)
			{
			}

			/** Solid between two horizontal rectangles (half extents); covers boxes, leaning beams and pyramids. */
			void Add(const FVector& Bottom, const FVector2D& BottomHalf, const FVector& Top, const FVector2D& TopHalf, const FColor& Color)
			{
				FVector B[4];
				FVector T[4];
				for (int32 Corner = 0; Corner < 4; ++Corner)
				{
					const FVector Sign(Corner == 1 || Corner == 2 ? 1.0 : -1.0, Corner >= 2 ? 1.0 : -1.0, 0.0);
					B[Corner] = Bottom + Sign * FVector(BottomHalf, 0.0);
					T[Corner] = Top + Sign * FVector(TopHalf, 0.0);
				}
				for (int32 Side = 0; Side < 4; ++Side)
				{
					const int32 Next = (Side + 1) % 4;
					AddQuad(B[Side], B[Next], T[Next], T[Side], Color);
				}
				AddQuad(T[0], T[1], T[2], T[3], Color);
				AddQuad(B[0], B[3], B[2], B[1], Color);
			}

			void AddBox(const FVector2D& Center, const FVector2D& Half, double BottomZ, double TopZ, const FColor& Color)
			{
				Add(FVector(Center, BottomZ), Half, FVector(Center, TopZ), Half, Color);
			}

		private:
			/** Corners ordered so that (P1 - P0) x (P3 - P0) points outwards. */
			void AddQuad(const FVector& P0, const FVector& P1, const FVector& P2, const FVector& P3, const FColor& Color)
			{
				const FVector Normal = FVector::CrossProduct(P1 - P0, P3 - P0).GetSafeNormal();
				const int32 First = Mesh.VerticesMeters.Num();
				for (const FVector& Point : {P0, P1, P2, P3})
				{
					Mesh.VerticesMeters.Add(Origin + Point * Scale);
					Mesh.Normals.Add(Normal);
					Mesh.Colors.Add(Color);
				}
				Mesh.Triangles.Append({First, First + 2, First + 1, First, First + 3, First + 2});
			}

			FHeatmapMesh& Mesh;
			FVector Origin;
			double Scale;
		};

		/** Point on the axis of leg Corner (0..3) at height Z. */
		FVector LegPoint(int32 Corner, double Z)
		{
			const double Offset = FMath::Lerp(LegBaseOffset, LegTopOffset, Z / PlatformBottom);
			return FVector(Corner == 1 || Corner == 2 ? Offset : -Offset, Corner >= 2 ? Offset : -Offset, Z);
		}
	}

	void FTowerMeshBuilder::Append(FHeatmapMesh& Mesh, const FVector& GroundMeters, const FColor& Accent, double Scale)
	{
		check(Scale > 0.0);
		FFrustumWriter Writer(Mesh, GroundMeters, Scale);

		// Legs and two storeys of cross braces on every side.
		const FVector2D Leg(LegHalfWidth);
		const FVector2D Brace(BraceHalfWidth);
		for (int32 Corner = 0; Corner < 4; ++Corner)
		{
			const int32 Next = (Corner + 1) % 4;
			Writer.Add(LegPoint(Corner, -FootingDepth), Leg, LegPoint(Corner, PlatformBottom), Leg, Steel);
			for (int32 Storey = 0; Storey < 2; ++Storey)
			{
				const double Low = Storey * PlatformBottom * 0.5;
				const double High = Low + PlatformBottom * 0.5;
				Writer.Add(LegPoint(Corner, Low), Brace, LegPoint(Next, High), Brace, Steel);
				Writer.Add(LegPoint(Next, Low), Brace, LegPoint(Corner, High), Brace, Steel);
			}
		}

		// Platform and railing.
		Writer.AddBox(FVector2D::ZeroVector, FVector2D(PlatformHalf), PlatformBottom, PlatformTop, Accent);
		for (const double Sign : {-1.0, 1.0})
		{
			const double Edge = Sign * (PlatformHalf - BraceHalfWidth);
			Writer.AddBox(FVector2D(0.0, Edge), FVector2D(PlatformHalf, BraceHalfWidth), RailTop - 0.2, RailTop, Steel);
			Writer.AddBox(FVector2D(Edge, 0.0), FVector2D(BraceHalfWidth, PlatformHalf), RailTop - 0.2, RailTop, Steel);
			Writer.AddBox(FVector2D(Edge, Edge), FVector2D(BraceHalfWidth), PlatformTop, RailTop, Steel);
			Writer.AddBox(FVector2D(Edge, -Edge), FVector2D(BraceHalfWidth), PlatformTop, RailTop, Steel);
		}

		// Cabin with a window band at eye height, roof, antenna.
		Writer.AddBox(FVector2D::ZeroVector, FVector2D(CabinHalf), PlatformTop, CabinTop, Accent);
		Writer.AddBox(FVector2D::ZeroVector, FVector2D(CabinHalf + 0.05), EyeHeightMeters - 0.5, EyeHeightMeters + 0.5, Window);
		Writer.Add(FVector(0.0, 0.0, CabinTop), FVector2D(RoofHalf), FVector(0.0, 0.0, RoofTop), FVector2D(0.3), Accent);
		Writer.AddBox(FVector2D::ZeroVector, FVector2D(0.08), RoofTop, HeightMeters, Steel);
	}
}
